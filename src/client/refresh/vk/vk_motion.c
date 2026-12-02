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
 *   2. moving things (models, doors, lifts) are drawn over it with their own
 *      previous position and pose, depth tested against the world.
 *
 * One RGBA16F image (rg: the motion; r_motionvectors 2 writes colours there
 * instead and the postprocess pass shows it), in a render pass with the world
 * depth as a read-only attachment. It runs after the warp pass and SMAA, so
 * nothing reads the depth after it. Off with MSAA: TAA and FSR 2 take its
 * place, and a multisampled depth can't be read pixel for pixel.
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
static VkDescriptorSet motion_viewSet = VK_NULL_HANDLE; /* the target, for the postprocess pass */
static qboolean motion_ready = false;

/* this frame's world view, and the previous frame's camera */
static float motion_viewproj[16];
static float motion_previousViewproj[16];
static VkViewport motion_viewport;
static qboolean motion_haveView = false;
static qboolean motion_havePrevious = false;
static const model_t *motion_previousWorld = NULL;

qboolean
QVk_MotionActive(void)
{
	return motion_ready && r_motionvectors && (r_motionvectors->value > 0.0f) &&
		   !QVk_WorldIsMultisampled() && QVk_DepthReadable();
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
		/* the world depth, read only (and read by the camera pass's shader too);
		   nothing needs it after this pass, the next frame clears it */
		{.format = QVk_FindDepthFormat(),
			.samples = VK_SAMPLE_COUNT_1_BIT,
			.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD,
			.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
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

	/* a multisampled world depth can't be this pass's attachment */
	if ((motion_pass.rp == VK_NULL_HANDLE) || (vk_depthbuffer.sampleCount != VK_SAMPLE_COUNT_1_BIT))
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
	views[1] = vk_depthbuffer.imageView;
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
	float uniforms[24];
	uint8_t *ubo;

	if (!motion_haveView || !QVk_MotionActive())
	{
		motion_haveView = false;
		motion_havePrevious = false;
		return NULL;
	}

	motion_haveView = false;

	/* no previous frame (the first one, a new map): nothing moved */
	if (!motion_havePrevious || (motion_previousWorld != r_worldmodel))
	{
		memcpy(motion_previousViewproj, motion_viewproj, sizeof(motion_previousViewproj));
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
	ubo = QVk_GetUniformBuffer(sizeof(uniforms), &uboOffset, &uboSet);
	memcpy(ubo, uniforms, sizeof(uniforms));

	vkCmdBindDescriptorSets(vk_activeCmdbuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, motion_cameraPipeline.layout,
		0, 1, &vk_depthDescriptorSet, 0, NULL);
	vkCmdBindDescriptorSets(vk_activeCmdbuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, motion_cameraPipeline.layout,
		1, 1, &uboSet, 1, &uboOffset);
	vkCmdDraw(vk_activeCmdbuffer, 3, 1, 0, 0);
	vkCmdEndRenderPass(vk_activeCmdbuffer);

	memcpy(motion_previousViewproj, motion_viewproj, sizeof(motion_previousViewproj));
	motion_previousWorld = r_worldmodel;
	motion_havePrevious = true;

	return showing ? &motion_viewSet : NULL;
}
