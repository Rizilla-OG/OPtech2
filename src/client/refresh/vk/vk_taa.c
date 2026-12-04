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
 * optech2: TAA, temporal anti-aliasing (M3.5, r_taa 1). The camera is shifted
 * by a different sub-pixel amount every frame (vk_main.c, Mat_Perspective),
 * and taa.frag blends each new frame into the frames before, found again
 * through the motion vectors (vk_motion.c).
 *
 * Right after the world pass and the motion vectors: the result goes into one
 * of two RGBA16F history images (this frame's; the other one is the frame
 * before's) and is then copied back into the world image, so the warp pass,
 * FSR 1, the cel outlines and the postprocess pass take it as they took the
 * world. With MSAA it reads the single-sample depth copy (vk_depthresolve.c);
 * SMAA is left out while it's on.
 *
 * =======================================================================
 */

#include "header/local.h"
#include "header/shaders.h"

#define TAA_FORMAT VK_FORMAT_R16G16B16A16_SFLOAT

extern qvktexture_t vk_colorbuffer; /* vk_common.c */

static qvkrenderpass_t taa_pass = {VK_NULL_HANDLE, VK_ATTACHMENT_LOAD_OP_DONT_CARE, VK_SAMPLE_COUNT_1_BIT};
static qvktexture_t taa_history[2] = {QVVKTEXTURE_INIT, QVVKTEXTURE_INIT};
static VkFramebuffer taa_framebuffers[2];
static VkDescriptorSet taa_historySets[2]; /* each, filtered, for the frame after */
static qvkpipeline_t taa_pipeline = QVKPIPELINE_INIT;
static int taa_current; /* the history image written this frame */
static qboolean taa_ready = false;
static qboolean taa_haveHistory = false;
static VkViewport taa_lastViewport; /* the world view the history holds */

qboolean
QVk_TaaActive(void)
{
	return taa_ready && r_taa && (r_taa->value > 0.0f) && QVk_MotionActive() && !QVk_Fsr3Active(); /* optech2: FSR 3 does it instead */
}

static void
TaaCreateRenderPass(void)
{
	const VkAttachmentDescription attachment = {
		.format = TAA_FORMAT,
		.samples = VK_SAMPLE_COUNT_1_BIT,
		.loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
		.storeOp = VK_ATTACHMENT_STORE_OP_STORE,
		.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
		.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
		.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
		.finalLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
	const VkAttachmentReference colorRef = {0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
	const VkSubpassDescription subpass = {
		.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS,
		.colorAttachmentCount = 1,
		.pColorAttachments = &colorRef};
	const VkSubpassDependency dependencies[] = {
		/* after the world and the motion vectors are written, and after the
		   reads (and the copy) of this image two frames ago */
		{.srcSubpass = VK_SUBPASS_EXTERNAL,
			.dstSubpass = 0,
			.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT |
							VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_TRANSFER_BIT,
			.dstStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
			.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
			.dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT},
		/* before the copy back into the world image */
		{.srcSubpass = 0,
			.dstSubpass = VK_SUBPASS_EXTERNAL,
			.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
			.dstStageMask = VK_PIPELINE_STAGE_TRANSFER_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
			.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
			.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT | VK_ACCESS_SHADER_READ_BIT}};
	const VkRenderPassCreateInfo info = {
		.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO,
		.attachmentCount = 1,
		.pAttachments = &attachment,
		.subpassCount = 1,
		.pSubpasses = &subpass,
		.dependencyCount = 2,
		.pDependencies = dependencies};

	if (vkCreateRenderPass(vk_device.logical, &info, NULL, &taa_pass.rp) != VK_SUCCESS)
	{
		taa_pass.rp = VK_NULL_HANDLE;
	}
}

static void
TaaCreatePipeline(void)
{
	const VkDescriptorSetLayout layouts[] = {vk_samplerDescSetLayout, vk_samplerDescSetLayout,
		vk_samplerDescSetLayout, vk_samplerDescSetLayout, vk_uboDescSetLayout};
	const VkPipelineVertexInputStateCreateInfo noVertices = {
		.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
	qvkshader_t shaders[2];

	shaders[0] = QVk_CreateShader(world_warp_vert_spv, world_warp_vert_size, VK_SHADER_STAGE_VERTEX_BIT);
	shaders[1] = QVk_CreateShader(taa_frag_spv, taa_frag_size, VK_SHADER_STAGE_FRAGMENT_BIT);
	taa_pipeline.depthTestEnable = VK_FALSE;
	taa_pipeline.depthWriteEnable = VK_FALSE;
	taa_pipeline.cullMode = VK_CULL_MODE_NONE;
	QVk_CreatePipeline(layouts, 5, &noVertices, &taa_pipeline, &taa_pass, shaders, 2);
	QVk_DebugSetObjectName((uint64_t)taa_pipeline.pl, VK_OBJECT_TYPE_PIPELINE, "Pipeline: TAA");
	vkDestroyShaderModule(vk_device.logical, shaders[0].module, NULL);
	vkDestroyShaderModule(vk_device.logical, shaders[1].module, NULL);
}

static void
TaaDestroyTargets(void)
{
	int i;

	for (i = 0; i < 2; i++)
	{
		if (taa_framebuffers[i] != VK_NULL_HANDLE)
		{
			vkDestroyFramebuffer(vk_device.logical, taa_framebuffers[i], NULL);
			taa_framebuffers[i] = VK_NULL_HANDLE;
		}

		if (taa_history[i].imageView != VK_NULL_HANDLE)
		{
			vkDestroyImageView(vk_device.logical, taa_history[i].imageView, NULL);
			taa_history[i].imageView = VK_NULL_HANDLE;
		}

		if (taa_history[i].resource.image != VK_NULL_HANDLE)
		{
			image_destroy(&taa_history[i].resource);
		}
	}
}

/* the two history images at the swapchain's size; false when the GPU can't
   copy from them into the world image */
static qboolean
TaaCreateTargets(void)
{
	VkFormatProperties historyFormat, worldFormat;
	int i;

	vkGetPhysicalDeviceFormatProperties(vk_device.physical, TAA_FORMAT, &historyFormat);
	vkGetPhysicalDeviceFormatProperties(vk_device.physical, vk_colorbuffer.format, &worldFormat);

	if ((taa_pass.rp == VK_NULL_HANDLE) || !(historyFormat.optimalTilingFeatures & VK_FORMAT_FEATURE_BLIT_SRC_BIT) ||
		!(worldFormat.optimalTilingFeatures & VK_FORMAT_FEATURE_BLIT_DST_BIT))
	{
		return false;
	}

	for (i = 0; i < 2; i++)
	{
		VkFramebufferCreateInfo framebufferInfo = {
			.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,
			.renderPass = taa_pass.rp,
			.attachmentCount = 1,
			.width = vk_swapchain.extent.width,
			.height = vk_swapchain.extent.height,
			.layers = 1};

		taa_history[i].format = TAA_FORMAT;

		if ((QVk_CreateImage(vk_swapchain.extent.width, vk_swapchain.extent.height, TAA_FORMAT,
				 VK_IMAGE_TILING_OPTIMAL,
				 VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
				 &taa_history[i]) != VK_SUCCESS) ||
			(QVk_CreateImageView(&taa_history[i].resource.image, VK_IMAGE_ASPECT_COLOR_BIT,
				 &taa_history[i].imageView, TAA_FORMAT, 1) != VK_SUCCESS))
		{
			taa_history[i].imageView = VK_NULL_HANDLE;
			return false;
		}

		framebufferInfo.pAttachments = &taa_history[i].imageView;

		if (vkCreateFramebuffer(vk_device.logical, &framebufferInfo, NULL, &taa_framebuffers[i]) != VK_SUCCESS)
		{
			taa_framebuffers[i] = VK_NULL_HANDLE;
			return false;
		}

		/* readable from the start: the first frame binds the other one
		   before anything was drawn into it (the shader doesn't read it then) */
		ChangeColorBufferLayout(taa_history[i].resource.image, VK_IMAGE_LAYOUT_UNDEFINED,
			VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);

		/* read between pixels (the Catmull-Rom filter), edges clamped */
		taa_history[i].descriptorSet = taa_historySets[i];
		QVk_UpdateTextureSampler(&taa_history[i], S_LINEAR, true);
	}

	return true;
}

/* for the video menu: whether this GPU can run it (r_taa_available; MSAA
   aside, which the menu knows) */
static void
TaaReportAvailable(void)
{
	ri.Cvar_Set("r_taa_available", (taa_ready && QVk_DepthReadable()) ? "1" : "0");
}

void
QVk_TaaInit(void)
{
	const VkDescriptorSetAllocateInfo allocateInfo = {
		.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
		.descriptorPool = vk_descriptorPool,
		.descriptorSetCount = 1,
		.pSetLayouts = &vk_samplerDescSetLayout};

	taa_ready = false;
	taa_haveHistory = false;
	TaaCreateRenderPass();

	if (taa_pass.rp == VK_NULL_HANDLE)
	{
		return;
	}

	TaaCreatePipeline();
	VK_VERIFY(vkAllocateDescriptorSets(vk_device.logical, &allocateInfo, &taa_historySets[0]));
	VK_VERIFY(vkAllocateDescriptorSets(vk_device.logical, &allocateInfo, &taa_historySets[1]));
	taa_ready = TaaCreateTargets();
	TaaReportAvailable();
}

void
QVk_TaaResize(void)
{
	if (taa_pass.rp == VK_NULL_HANDLE)
	{
		return;
	}

	TaaDestroyTargets();
	taa_haveHistory = false;
	taa_ready = TaaCreateTargets();
	TaaReportAvailable();
}

void
QVk_TaaDestroy(void)
{
	TaaDestroyTargets();
	QVk_DestroyPipeline(&taa_pipeline);

	if (taa_pass.rp != VK_NULL_HANDLE)
	{
		vkDestroyRenderPass(vk_device.logical, taa_pass.rp, NULL);
		taa_pass.rp = VK_NULL_HANDLE;
	}

	/* the descriptor pool goes with the rest */
	taa_historySets[0] = taa_historySets[1] = VK_NULL_HANDLE;
	taa_ready = false;
	ri.Cvar_Set("r_taa_available", "0");
	taa_haveHistory = false;
}

static void
TaaBarrier(VkImage image, VkImageLayout from, VkImageLayout to, VkAccessFlags fromAccess, VkAccessFlags toAccess,
	VkPipelineStageFlags fromStage, VkPipelineStageFlags toStage)
{
	const VkImageMemoryBarrier barrier = {
		.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
		.srcAccessMask = fromAccess,
		.dstAccessMask = toAccess,
		.oldLayout = from,
		.newLayout = to,
		.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
		.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
		.image = image,
		.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}};

	vkCmdPipelineBarrier(vk_activeCmdbuffer, fromStage, toStage, 0, 0, NULL, 0, NULL, 1, &barrier);
}

/* after the motion vectors: the world image anti-aliased in place */
void
QVk_TaaRun(void)
{
	const VkRect2D scissor = {{0, 0}, vk_swapchain.extent};
	const VkDescriptorSet *motionSet = QVk_MotionSet();
	VkViewport viewport;
	float uniforms[12];
	uint32_t uboOffset;
	VkDescriptorSet sets[5];
	int previous;

	if (!QVk_TaaActive() || !motionSet || !QVk_MotionView(&viewport) || (viewport.width < 1) ||
		(viewport.height < 1))
	{
		taa_haveHistory = false;
		return;
	}

	previous = taa_current;
	taa_current ^= 1;

	uniforms[0] = viewport.x;
	uniforms[1] = viewport.y;
	uniforms[2] = viewport.width;
	uniforms[3] = viewport.height;
	uniforms[4] = (float)vk_swapchain.extent.width;
	uniforms[5] = (float)vk_swapchain.extent.height;
	uniforms[6] = 1.0f / vk_swapchain.extent.width;
	uniforms[7] = 1.0f / vk_swapchain.extent.height;
	/* start over without a frame before (the first one, a new size, motion
	   vectors that lost theirs: a new map) */
	/* or a world view that changed size or place (view size, render scale):
	   the history holds the old one */
	uniforms[8] = (taa_haveHistory && QVk_MotionContinues() && (viewport.x == taa_lastViewport.x) &&
					  (viewport.y == taa_lastViewport.y) && (viewport.width == taa_lastViewport.width) &&
					  (viewport.height == taa_lastViewport.height))
					  ? 0.0f
					  : 1.0f;
	uniforms[9] = 0.1f; /* a tenth of the new frame: about the last 10 blended */
	uniforms[10] = uniforms[11] = 0.0f;

	{
		const VkRenderPassBeginInfo beginInfo = {
			.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
			.renderPass = taa_pass.rp,
			.framebuffer = taa_framebuffers[taa_current],
			.renderArea.offset = {0, 0},
			.renderArea.extent = vk_swapchain.extent};

		vkCmdBeginRenderPass(vk_activeCmdbuffer, &beginInfo, VK_SUBPASS_CONTENTS_INLINE);
	}

	/* like SMAA: no world push constants on bind */
	vk_state.current_renderpass = RP_WORLD_WARP;
	QVk_BindPipeline(&taa_pipeline);
	vkCmdSetViewport(vk_activeCmdbuffer, 0, 1, &viewport);
	vkCmdSetScissor(vk_activeCmdbuffer, 0, 1, &scissor);
	memcpy(QVk_GetUniformBuffer(sizeof(uniforms), &uboOffset, &sets[4]), uniforms, sizeof(uniforms));
	sets[0] = vk_colorbuffer.descriptorSet;
	sets[1] = taa_historySets[previous];
	sets[2] = *motionSet;
	sets[3] = *QVk_SingleDepthSet(); /* optech2: with MSAA, the single-sample copy */
	vkCmdBindDescriptorSets(vk_activeCmdbuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, taa_pipeline.layout, 0, 5, sets, 1,
		&uboOffset);
	vkCmdDraw(vk_activeCmdbuffer, 3, 1, 0, 0);
	vkCmdEndRenderPass(vk_activeCmdbuffer);

	/* the result back into the world image (the world view's part) */
	{
		const int32_t x0 = (int32_t)viewport.x, y0 = (int32_t)viewport.y;
		const int32_t x1 = (int32_t)(viewport.x + viewport.width), y1 = (int32_t)(viewport.y + viewport.height);
		const VkImageBlit region = {
			.srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
			.srcOffsets = {{x0, y0, 0}, {x1, y1, 1}},
			.dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
			.dstOffsets = {{x0, y0, 0}, {x1, y1, 1}}};

		/* the render pass's dependency already made its writes visible to
		   the copy; this only changes the layout after it */
		TaaBarrier(taa_history[taa_current].resource.image, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
			VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, 0, VK_ACCESS_TRANSFER_READ_BIT,
			VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT);
		TaaBarrier(vk_colorbuffer.resource.image, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
			VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_ACCESS_SHADER_READ_BIT, VK_ACCESS_TRANSFER_WRITE_BIT,
			VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT);
		vkCmdBlitImage(vk_activeCmdbuffer, taa_history[taa_current].resource.image,
			VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, vk_colorbuffer.resource.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
			1, &region, VK_FILTER_NEAREST);
		TaaBarrier(taa_history[taa_current].resource.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
			VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_ACCESS_TRANSFER_READ_BIT, VK_ACCESS_SHADER_READ_BIT,
			VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
		TaaBarrier(vk_colorbuffer.resource.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
			VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT,
			VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_TRANSFER_BIT);
	}

	taa_haveHistory = true;
	taa_lastViewport = viewport;
}
