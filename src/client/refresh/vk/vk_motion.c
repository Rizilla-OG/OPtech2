/*
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or (at
 * your option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 *
 * See the GNU General Public License for more details.
 *
 * =======================================================================
 *
 * optech2: motion vectors (M3.5), what TAA and FSR 2 need: for every pixel
 * of the world view, how far the thing drawn there moved on screen since the
 * previous frame, as (previous - current) in texture coordinates.
 *
 *   1. camera: a full screen pass turns each pixel's depth back into a point
 *      and projects it with the previous frame's camera (motion_camera.frag).
 *      That's right for everything that holds still in the world.
 *   2. models are drawn over it, depth tested against the world, placed with
 *      this frame's pose and place and with the frame before's: the client
 *      gives each drawn model an id that stays the same from frame to frame
 *      (entity_t.motion_id), and this file remembers what each id looked like
 *      the frame before. The view weapon goes with its own squeezed depth.
 *   3. brush models (doors, lifts, rotating fans) whose matrix changed since
 *      the frame before, from the static world buffer; still ones are right
 *      from the camera pass already.
 *
 * One RGBA16F image (rg: the motion; r_motionvectors 2 writes colours there
 * instead and the postprocess pass shows it), in a render pass with the world
 * depth as a read-only attachment. It runs right after the world pass, before
 * TAA and the warp pass. Off with MSAA: TAA and FSR 2 take its place, and a
 * multisampled depth can't be read pixel for pixel.
 *
 * =======================================================================
 */

#include "header/local.h"
#include "header/shaders.h"

#define MOTION_FORMAT VK_FORMAT_R16G16B16A16_SFLOAT

extern qvktexture_t vk_depthbuffer; /* vk_common.c */

static qvkrenderpass_t motion_pass = {VK_NULL_HANDLE, VK_ATTACHMENT_LOAD_OP_CLEAR, VK_SAMPLE_COUNT_1_BIT};
static qvktexture_t motion_target = QVVKTEXTURE_INIT;
static VkFramebuffer motion_framebuffer = VK_NULL_HANDLE;
static qvkpipeline_t motion_cameraPipeline = QVKPIPELINE_INIT;
static qvkpipeline_t motion_modelPipeline = QVKPIPELINE_INIT;
static qvkpipeline_t motion_brushPipeline = QVKPIPELINE_INIT;
static VkDescriptorSet motion_viewSet = VK_NULL_HANDLE; /* the target, for the postprocess pass */
static qboolean motion_ready = false;

/* this frame's world view, and the previous frame's camera */
static float motion_viewproj[16];
static float motion_previousViewproj[16];
static VkViewport motion_viewport;
static qboolean motion_haveView = false;
static qboolean motion_havePrevious = false;
static const model_t *motion_previousWorld = NULL;
/* the last run: whether it made the motion vectors, and from a frame before */
static qboolean motion_ran = false;
static qboolean motion_continued = false;

/* the world view's drawn solid entities (the frontend's list) */
static entity_t *motion_entities[MAX_ENTITIES];
static int motion_numEntities;

/* what each motion_id looked like when last drawn; made the first time
   motion vectors are on (about 10 MB) */
typedef struct
{
	int frame; /* motion_frame it was drawn in */
	const model_t *model;
	float modelMatrix[16];
	float viewproj[16];
	entity_t entity; /* its pose and place */
} motion_history_t;

static motion_history_t *motion_history;
static int motion_frame = 1; /* 0 marks history never drawn */

qboolean
QVk_MotionActive(void)
{
	/* on for TAA and FSR 2 too */
	return motion_ready &&
		   ((r_motionvectors && (r_motionvectors->value > 0.0f)) || (r_taa && (r_taa->value > 0.0f)) || QVk_Fsr2Wanted()) &&
		   QVk_SingleDepthReadable(); /* with MSAA, the single-sample copy (vk_depthresolve.c) */
}

/* the motion vectors image (FSR 2 reads it) */
const qvktexture_t *
QVk_MotionTarget(void)
{
	return &motion_target;
}

qboolean
QVk_MotionShowing(void)
{
	return QVk_MotionActive() && (r_motionvectors->value >= 2.0f);
}

/* a 4x4 matrix's inverse (Gauss-Jordan), false when it has none */
static qboolean
MotionInvert(const float *matrix, float *inverse)
{
	float work[4][8];
	int row, column, pivot;

	for (row = 0; row < 4; row++)
	{
		for (column = 0; column < 4; column++)
		{
			work[row][column] = matrix[row * 4 + column];
			work[row][column + 4] = (row == column) ? 1.0f : 0.0f;
		}
	}

	for (column = 0; column < 4; column++)
	{
		int best = column;
		float scale;

		for (row = column + 1; row < 4; row++)
		{
			if (fabsf(work[row][column]) > fabsf(work[best][column]))
			{
				best = row;
			}
		}

		if (fabsf(work[best][column]) < 1e-12f)
		{
			return false;
		}

		if (best != column)
		{
			float swap[8];

			memcpy(swap, work[best], sizeof(swap));
			memcpy(work[best], work[column], sizeof(swap));
			memcpy(work[column], swap, sizeof(swap));
		}

		scale = 1.0f / work[column][column];

		for (pivot = 0; pivot < 8; pivot++)
		{
			work[column][pivot] *= scale;
		}

		for (row = 0; row < 4; row++)
		{
			const float factor = work[row][column];

			if ((row == column) || (factor == 0.0f))
			{
				continue;
			}

			for (pivot = 0; pivot < 8; pivot++)
			{
				work[row][pivot] -= factor * work[column][pivot];
			}
		}
	}

	for (row = 0; row < 4; row++)
	{
		for (column = 0; column < 4; column++)
		{
			inverse[row * 4 + column] = work[row][column + 4];
		}
	}

	return true;
}

static void
MotionCreateRenderPass(void)
{
	const VkAttachmentDescription attachments[] = {
		/* the motion vectors */
		{.format = MOTION_FORMAT,
			.samples = VK_SAMPLE_COUNT_1_BIT,
			.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
			.storeOp = VK_ATTACHMENT_STORE_OP_STORE,
			.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
			.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
			.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
			.finalLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
		/* the world depth, read only (and read by the camera pass's shader
		   too); kept for what reads it after (TAA, the cel outlines) */
		{.format = QVk_FindDepthFormat(),
			.samples = VK_SAMPLE_COUNT_1_BIT,
			.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD,
			.storeOp = VK_ATTACHMENT_STORE_OP_STORE,
			.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
			.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
			.initialLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL,
			.finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL}};
	const VkAttachmentReference colorRef = {0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
	const VkAttachmentReference depthRef = {1, VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL};
	const VkSubpassDescription subpass = {
		.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS,
		.colorAttachmentCount = 1,
		.pColorAttachments = &colorRef,
		.pDepthStencilAttachment = &depthRef};
	const VkPipelineStageFlags everyFragmentStage = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT |
													VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT |
													VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT |
													VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
	const VkSubpassDependency dependencies[] = {
		/* after the world's depth writes, and after last frame's postprocess
		   read of the target */
		{.srcSubpass = VK_SUBPASS_EXTERNAL,
			.dstSubpass = 0,
			.srcStageMask = everyFragmentStage,
			.dstStageMask = everyFragmentStage,
			.srcAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
			.dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT |
							 VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
			.dependencyFlags = VK_DEPENDENCY_BY_REGION_BIT},
		/* before whatever reads the motion, and the next frame's depth clear */
		{.srcSubpass = 0,
			.dstSubpass = VK_SUBPASS_EXTERNAL,
			.srcStageMask = everyFragmentStage,
			.dstStageMask = everyFragmentStage,
			.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
			.dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT |
							 VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
			.dependencyFlags = VK_DEPENDENCY_BY_REGION_BIT}};
	const VkRenderPassCreateInfo info = {
		.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO,
		.attachmentCount = 2,
		.pAttachments = attachments,
		.subpassCount = 1,
		.pSubpasses = &subpass,
		.dependencyCount = 2,
		.pDependencies = dependencies};

	if (vkCreateRenderPass(vk_device.logical, &info, NULL, &motion_pass.rp) != VK_SUCCESS)
	{
		motion_pass.rp = VK_NULL_HANDLE;
	}
}

static void
MotionCreatePipelines(void)
{
	const VkDescriptorSetLayout layouts[] = {vk_samplerDescSetLayout, vk_uboDescSetLayout};
	const VkPipelineVertexInputStateCreateInfo noVertices = {
		.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
	qvkshader_t shaders[2];

	shaders[0] = QVk_CreateShader(world_warp_vert_spv, world_warp_vert_size, VK_SHADER_STAGE_VERTEX_BIT);
	shaders[1] = QVk_CreateShader(motion_camera_frag_spv, motion_camera_frag_size, VK_SHADER_STAGE_FRAGMENT_BIT);
	motion_cameraPipeline.depthTestEnable = VK_FALSE;
	motion_cameraPipeline.depthWriteEnable = VK_FALSE;
	motion_cameraPipeline.cullMode = VK_CULL_MODE_NONE;
	QVk_CreatePipeline(layouts, 2, &noVertices, &motion_cameraPipeline, &motion_pass, shaders, 2);
	QVk_DebugSetObjectName((uint64_t)motion_cameraPipeline.pl, VK_OBJECT_TYPE_PIPELINE, "Pipeline: motion vectors: camera");
	vkDestroyShaderModule(vk_device.logical, shaders[0].module, NULL);
	vkDestroyShaderModule(vk_device.logical, shaders[1].module, NULL);

	/* models: the GPU model data's vertices (texcoord, index; vk_gpumodel.c),
	   depth tested (not written) against the world, pulled a touch towards the
	   camera so the model's own depth doesn't hide it */
	{
		const VkDescriptorSetLayout modelLayouts[] = {vk_uboDescSetLayout, vk_gpuModelDescSetLayout,
			vk_uboDescSetLayout, vk_uboDescSetLayout};
		const VkVertexInputBindingDescription binding = {0, sizeof(float) * 3, VK_VERTEX_INPUT_RATE_VERTEX};
		const VkVertexInputAttributeDescription attributes[] = {
			{.location = 0, .binding = 0, .format = VK_FORMAT_R32G32_SFLOAT, .offset = 0},
			{.location = 1, .binding = 0, .format = VK_FORMAT_R32_UINT, .offset = sizeof(float) * 2}};
		const VkPipelineVertexInputStateCreateInfo modelVertices = {
			.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
			.vertexBindingDescriptionCount = 1,
			.pVertexBindingDescriptions = &binding,
			.vertexAttributeDescriptionCount = 2,
			.pVertexAttributeDescriptions = attributes};

		shaders[0] = QVk_CreateShader(model_motion_vert_spv, model_motion_vert_size, VK_SHADER_STAGE_VERTEX_BIT);
		shaders[1] = QVk_CreateShader(model_motion_frag_spv, model_motion_frag_size, VK_SHADER_STAGE_FRAGMENT_BIT);
		motion_modelPipeline.depthTestEnable = VK_TRUE;
		motion_modelPipeline.depthWriteEnable = VK_FALSE;
		motion_modelPipeline.depthBiasEnable = VK_TRUE;
		motion_modelPipeline.cullMode = VK_CULL_MODE_NONE;
		QVk_CreatePipeline(modelLayouts, 4, &modelVertices, &motion_modelPipeline, &motion_pass, shaders, 2);
		QVk_DebugSetObjectName((uint64_t)motion_modelPipeline.pl, VK_OBJECT_TYPE_PIPELINE, "Pipeline: motion vectors: models");
		vkDestroyShaderModule(vk_device.logical, shaders[0].module, NULL);
		vkDestroyShaderModule(vk_device.logical, shaders[1].module, NULL);
	}

	/* brush models: the static world buffer's vertices (their position) */
	{
		const VkVertexInputBindingDescription binding = {0, sizeof(mvtx_t), VK_VERTEX_INPUT_RATE_VERTEX};
		const VkVertexInputAttributeDescription attribute = {
			.location = 0, .binding = 0, .format = VK_FORMAT_R32G32B32_SFLOAT, .offset = offsetof(mvtx_t, pos)};
		const VkPipelineVertexInputStateCreateInfo brushVertices = {
			.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
			.vertexBindingDescriptionCount = 1,
			.pVertexBindingDescriptions = &binding,
			.vertexAttributeDescriptionCount = 1,
			.pVertexAttributeDescriptions = &attribute};

		shaders[0] = QVk_CreateShader(brush_motion_vert_spv, brush_motion_vert_size, VK_SHADER_STAGE_VERTEX_BIT);
		shaders[1] = QVk_CreateShader(model_motion_frag_spv, model_motion_frag_size, VK_SHADER_STAGE_FRAGMENT_BIT);
		motion_brushPipeline.depthTestEnable = VK_TRUE;
		motion_brushPipeline.depthWriteEnable = VK_FALSE;
		motion_brushPipeline.depthBiasEnable = VK_TRUE;
		motion_brushPipeline.cullMode = VK_CULL_MODE_NONE;
		QVk_CreatePipeline(&vk_uboDescSetLayout, 1, &brushVertices, &motion_brushPipeline, &motion_pass, shaders, 2);
		QVk_DebugSetObjectName((uint64_t)motion_brushPipeline.pl, VK_OBJECT_TYPE_PIPELINE, "Pipeline: motion vectors: brush models");
		vkDestroyShaderModule(vk_device.logical, shaders[0].module, NULL);
		vkDestroyShaderModule(vk_device.logical, shaders[1].module, NULL);
	}
}

static void
MotionDestroyTarget(void)
{
	if (motion_framebuffer != VK_NULL_HANDLE)
	{
		vkDestroyFramebuffer(vk_device.logical, motion_framebuffer, NULL);
		motion_framebuffer = VK_NULL_HANDLE;
	}

	if (motion_target.imageView != VK_NULL_HANDLE)
	{
		vkDestroyImageView(vk_device.logical, motion_target.imageView, NULL);
		motion_target.imageView = VK_NULL_HANDLE;
	}

	if (motion_target.resource.image != VK_NULL_HANDLE)
	{
		image_destroy(&motion_target.resource);
	}
}

/* the image at the swapchain's size and its framebuffer with the world depth */
static qboolean
MotionCreateTarget(void)
{
	VkImageView views[2];
	VkFramebufferCreateInfo framebufferInfo = {
		.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,
		.renderPass = motion_pass.rp,
		.attachmentCount = 2,
		.width = vk_swapchain.extent.width,
		.height = vk_swapchain.extent.height,
		.layers = 1};

	/* with MSAA, the single-sample copy of the world depth */
	if ((motion_pass.rp == VK_NULL_HANDLE) || (QVk_SingleDepth()->imageView == VK_NULL_HANDLE))
	{
		return false;
	}

	motion_target.format = MOTION_FORMAT;

	if ((QVk_CreateImage(vk_swapchain.extent.width, vk_swapchain.extent.height, MOTION_FORMAT,
			 VK_IMAGE_TILING_OPTIMAL, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
			 &motion_target) != VK_SUCCESS) ||
		(QVk_CreateImageView(&motion_target.resource.image, VK_IMAGE_ASPECT_COLOR_BIT, &motion_target.imageView,
			 MOTION_FORMAT, 1) != VK_SUCCESS))
	{
		motion_target.imageView = VK_NULL_HANDLE;
		return false;
	}

	views[0] = motion_target.imageView;
	views[1] = QVk_SingleDepth()->imageView;
	framebufferInfo.pAttachments = views;

	if (vkCreateFramebuffer(vk_device.logical, &framebufferInfo, NULL, &motion_framebuffer) != VK_SUCCESS)
	{
		motion_framebuffer = VK_NULL_HANDLE;
		return false;
	}

	/* the postprocess pass reads the world image unfiltered, pixel for pixel */
	motion_target.descriptorSet = motion_viewSet;
	QVk_UpdateTextureSampler(&motion_target, S_NEAREST_UNNORMALIZED, false);
	return true;
}

void
QVk_MotionInit(void)
{
	const VkDescriptorSetAllocateInfo allocateInfo = {
		.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
		.descriptorPool = vk_descriptorPool,
		.descriptorSetCount = 1,
		.pSetLayouts = &vk_samplerDescSetLayout};

	motion_ready = false;
	motion_havePrevious = false;
	MotionCreateRenderPass();

	if (motion_pass.rp == VK_NULL_HANDLE)
	{
		return;
	}

	MotionCreatePipelines();
	VK_VERIFY(vkAllocateDescriptorSets(vk_device.logical, &allocateInfo, &motion_viewSet));
	motion_ready = MotionCreateTarget();
}

void
QVk_MotionResize(void)
{
	if (motion_pass.rp == VK_NULL_HANDLE)
	{
		return;
	}

	MotionDestroyTarget();
	motion_havePrevious = false;
	motion_ready = MotionCreateTarget();
}

void
QVk_MotionDestroy(void)
{
	MotionDestroyTarget();
	QVk_DestroyPipeline(&motion_cameraPipeline);
	QVk_DestroyPipeline(&motion_modelPipeline);
	QVk_DestroyPipeline(&motion_brushPipeline);
	free(motion_history);
	motion_history = NULL;

	if (motion_pass.rp != VK_NULL_HANDLE)
	{
		vkDestroyRenderPass(vk_device.logical, motion_pass.rp, NULL);
		motion_pass.rp = VK_NULL_HANDLE;
	}

	/* the descriptor pool goes with the rest */
	motion_viewSet = VK_NULL_HANDLE;
	motion_ready = false;
	motion_havePrevious = false;
}

/* the world view drawn this frame (R_SetupVulkan): its camera and where it is */
void
QVk_MotionSetView(const float *viewproj, const VkViewport *viewport)
{
	memcpy(motion_viewproj, viewproj, sizeof(motion_viewproj));
	motion_viewport = *viewport;
	motion_haveView = true;
	motion_numEntities = 0;
}

/* the world view's solid entities, once the frontend picked them */
void
QVk_MotionSetEntities(entity_t *const *entities, int count)
{
	if (!motion_haveView)
	{
		return;
	}

	motion_numEntities = Q_min(count, MAX_ENTITIES);
	memcpy(motion_entities, entities, motion_numEntities * sizeof(entities[0]));
}

/* a brush model that moved since the frame before (its matrix changed) */
static void
MotionDrawBrushModel(const entity_t *entity, const float *params)
{
	motion_history_t *history = &motion_history[entity->motion_id];
	float modelMatrix[16];
	uint32_t uboOffset;
	VkDescriptorSet uboSet;
	qboolean moved;

	if (!entity->model->nummodelsurfaces)
	{
		return;
	}

	R_BrushMotionTransform(entity, modelMatrix);
	moved = (history->frame == motion_frame - 1) && (history->model == entity->model) &&
			memcmp(history->modelMatrix, modelMatrix, sizeof(modelMatrix));

	if (moved)
	{
		/* model_motion.vert's block: the four matrices, then (unused here)
		   the pose, then the params at float 108 and the jitter at 112 */
		float uniforms[116] = {0};

		memcpy(uniforms, modelMatrix, sizeof(modelMatrix));
		memcpy(uniforms + 16, history->modelMatrix, sizeof(modelMatrix));
		memcpy(uniforms + 32, motion_viewproj, sizeof(motion_viewproj));
		memcpy(uniforms + 48, motion_previousViewproj, sizeof(motion_previousViewproj));
		memcpy(uniforms + 108, params, 8 * sizeof(float)); /* params, then jitter */
		memcpy(QVk_GetUniformBuffer(sizeof(uniforms), &uboOffset, &uboSet), uniforms, sizeof(uniforms));
		QVk_BindPipeline(&motion_brushPipeline);
		vkCmdBindDescriptorSets(vk_activeCmdbuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, motion_brushPipeline.layout,
			0, 1, &uboSet, 1, &uboOffset);
		R_DrawBrushModelMotion(entity->model);
	}

	history->frame = motion_frame;
	history->model = entity->model;
	memcpy(history->modelMatrix, modelMatrix, sizeof(history->modelMatrix));
}

/* every solid model with an id, over the camera's motion */
static void
MotionDrawModels(const float *params)
{
	const int shellFlags = RF_SHELL_RED | RF_SHELL_GREEN | RF_SHELL_BLUE | RF_SHELL_DOUBLE | RF_SHELL_HALF_DAM;
	int i;

	if (!motion_history)
	{
		motion_history = calloc(MOTION_ID_COUNT, sizeof(*motion_history));

		if (!motion_history)
		{
			return;
		}
	}

	/* towards the camera by a few depth steps and with the slope: the
	   model's depth in the world pass came from the same vertices */
	vkCmdSetDepthBias(vk_activeCmdbuffer, -4.0f, 0.0f, -1.5f);

	for (i = 0; i < motion_numEntities; i++)
	{
		entity_t *entity = motion_entities[i];
		float modelMatrix[16], viewproj[16];
		/* the block's params, then the jitter (this frame's xy, the frame before's zw) */
		float entityParams[8];
		const float *prevModel, *prevViewproj;
		qboolean mirrored;
		entity_t previous;
		motion_history_t *history;

		if ((entity->motion_id <= 0) || (entity->motion_id >= MOTION_ID_COUNT) || !entity->model ||
			(entity->flags & (RF_TRANSLUCENT | RF_BEAM | shellFlags)))
		{
			continue;
		}

		if (entity->model->type == mod_brush)
		{
			MotionDrawBrushModel(entity, params);
			continue;
		}

		if ((entity->model->type != mod_alias) ||
			!R_AliasMotionTransform(entity, modelMatrix, viewproj, &mirrored))
		{
			continue;
		}

		history = &motion_history[entity->motion_id];
		memcpy(entityParams, params, sizeof(entityParams));

		/* a left-handed gun is mirrored after the camera shift: so is its shift */
		if (mirrored)
		{
			entityParams[4] = -entityParams[4];
			entityParams[6] = -entityParams[6];
		}

		if ((history->frame == motion_frame - 1) && (history->model == entity->model))
		{
			previous = history->entity;
			/* the joint name is the current one's (the old string may be gone) */
			previous.layer_joint = entity->layer_joint;
			prevModel = history->modelMatrix;
			prevViewproj = history->viewproj;
		}
		else
		{
			/* new this frame: it moves only with the camera (the view
			   weapon's camera is the current one) */
			previous = *entity;
			prevModel = modelMatrix;
			prevViewproj = motion_previousViewproj;

			if (entity->flags & RF_DEPTHHACK)
			{
				/* this frame's camera, shift included: no motion at all */
				prevViewproj = viewproj;
				entityParams[6] = entityParams[4];
				entityParams[7] = entityParams[5];
			}
		}

		/* a model the GPU path can't take (more joints than it holds) keeps
		   the camera's motion; for a view weapon that is off (its squeezed
		   depth), a known limit */
		Vk_GpuModel_DrawMotion(entity, &previous, entity->model, modelMatrix, prevModel, viewproj, prevViewproj,
			entityParams, &motion_modelPipeline);

		history->frame = motion_frame;
		history->model = entity->model;
		memcpy(history->modelMatrix, modelMatrix, sizeof(history->modelMatrix));
		memcpy(history->viewproj, viewproj, sizeof(history->viewproj));
		history->entity = *entity;
	}
}

/* after the world (and its warp and SMAA): fills the motion image. Returns
   the image to show instead of the world (r_motionvectors 2), or NULL */
const VkDescriptorSet *
QVk_MotionRun(void)
{
	static const VkClearValue clearValues[2] = {{.color = {.float32 = {0.f, 0.f, 0.f, 0.f}}}, {.depthStencil = {1.f, 0}}};
	const VkRect2D scissor = {{0, 0}, vk_swapchain.extent};
	const qboolean showing = QVk_MotionShowing();
	float inverse[16], reproject[16];
	uint32_t uboOffset;
	VkDescriptorSet uboSet;
	float uniforms[28];
	uint8_t *ubo;

	motion_ran = false;
	motion_continued = false;

	if (!motion_haveView || !QVk_MotionActive())
	{
		motion_haveView = false;
		motion_havePrevious = false;
		return NULL;
	}

	motion_haveView = false;

	/* no previous frame (the first one, a new map): nothing moved */
	motion_continued = motion_havePrevious && (motion_previousWorld == r_worldmodel);

	if (!motion_continued)
	{
		memcpy(motion_previousViewproj, motion_viewproj, sizeof(motion_previousViewproj));
		/* and every model's history is from before the gap: skip a frame
		   number, so none of it counts as the frame before */
		motion_frame += 2;
	}

	/* a row vector goes clip -> world (inverse) -> previous clip */
	if (!MotionInvert(motion_viewproj, inverse))
	{
		motion_havePrevious = false;
		return NULL;
	}

	Mat_Mul(inverse, motion_previousViewproj, reproject);

	{
		const VkRenderPassBeginInfo beginInfo = {
			.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
			.renderPass = motion_pass.rp,
			.framebuffer = motion_framebuffer,
			.renderArea.offset = {0, 0},
			.renderArea.extent = vk_swapchain.extent,
			.clearValueCount = 2,
			.pClearValues = clearValues};

		vkCmdBeginRenderPass(vk_activeCmdbuffer, &beginInfo, VK_SUBPASS_CONTENTS_INLINE);
	}

	/* like SMAA: no world push constants on bind */
	vk_state.current_renderpass = RP_WORLD_WARP;
	QVk_BindPipeline(&motion_cameraPipeline);
	vkCmdSetViewport(vk_activeCmdbuffer, 0, 1, &motion_viewport);
	vkCmdSetScissor(vk_activeCmdbuffer, 0, 1, &scissor);

	memcpy(uniforms, reproject, sizeof(reproject));
	uniforms[16] = motion_viewport.x;
	uniforms[17] = motion_viewport.y;
	uniforms[18] = motion_viewport.width;
	uniforms[19] = motion_viewport.height;
	uniforms[20] = showing ? 1.0f : 0.0f;
	uniforms[21] = 40.0f; /* a 1/80 of the view's width in a frame reads as full red */
	uniforms[22] = 0.0f;
	uniforms[23] = 0.0f;
	/* TAA's camera shift, taken out of the motion: this frame's, the one before's */
	uniforms[24] = r_jitterNdc[0];
	uniforms[25] = r_jitterNdc[1];
	/* starting over: the "frame before" is this frame, shift included */
	uniforms[26] = motion_continued ? r_previousJitterNdc[0] : r_jitterNdc[0];
	uniforms[27] = motion_continued ? r_previousJitterNdc[1] : r_jitterNdc[1];
	ubo = QVk_GetUniformBuffer(sizeof(uniforms), &uboOffset, &uboSet);
	memcpy(ubo, uniforms, sizeof(uniforms));

	vkCmdBindDescriptorSets(vk_activeCmdbuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, motion_cameraPipeline.layout,
		0, 1, QVk_SingleDepthSet(), 0, NULL);
	vkCmdBindDescriptorSets(vk_activeCmdbuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, motion_cameraPipeline.layout,
		1, 1, &uboSet, 1, &uboOffset);
	vkCmdDraw(vk_activeCmdbuffer, 3, 1, 0, 0);

	motion_frame++;

	if (r_drawentities->value)
	{
		MotionDrawModels(uniforms + 20);
	}

	vkCmdEndRenderPass(vk_activeCmdbuffer);
	motion_numEntities = 0;

	memcpy(motion_previousViewproj, motion_viewproj, sizeof(motion_previousViewproj));
	motion_previousWorld = r_worldmodel;
	motion_havePrevious = true;
	motion_ran = true;

	return showing ? &motion_viewSet : NULL;
}

/* for TAA, after QVk_MotionRun: the motion image (texel by texel), NULL when
   it wasn't made this frame */
const VkDescriptorSet *
QVk_MotionSet(void)
{
	return motion_ran ? &motion_viewSet : NULL;
}

/* the world view it covered */
qboolean
QVk_MotionView(VkViewport *viewport)
{
	*viewport = motion_viewport;
	return motion_ran;
}

/* whether it followed on from a frame before (not a new map, not the first) */
qboolean
QVk_MotionContinues(void)
{
	return motion_ran && motion_continued;
}
