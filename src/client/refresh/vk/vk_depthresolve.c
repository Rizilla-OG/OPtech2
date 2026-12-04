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
 * optech2: the world depth, one sample per pixel. With MSAA the world's depth
 * buffer holds several samples per pixel, which the passes that read depth
 * pixel for pixel (motion vectors, TAA, later ambient occlusion) can't use.
 * Right after the world pass, a full screen pass copies each pixel's first
 * sample (the one the cel outlines read too) into a single-sample depth image.
 * Without MSAA nothing runs: the world's own depth buffer is handed out.
 *
 * =======================================================================
 */

#include "header/local.h"
#include "header/shaders.h"

extern qvktexture_t vk_depthbuffer; /* vk_common.c; vk_depthDescriptorSet (qvk.h) samples it */

static qvkrenderpass_t resolve_pass = {VK_NULL_HANDLE, VK_ATTACHMENT_LOAD_OP_CLEAR, VK_SAMPLE_COUNT_1_BIT};
static qvkpipeline_t resolve_pipeline = QVKPIPELINE_INIT;
static qvktexture_t resolve_depth = QVVKTEXTURE_INIT; /* the single-sample copy */
static VkImageView resolve_sampleView = VK_NULL_HANDLE; /* its depth aspect, for shaders */
static VkFramebuffer resolve_framebuffer = VK_NULL_HANDLE;
static VkDescriptorSet resolve_set = VK_NULL_HANDLE; /* resolve_sampleView, for shaders */
static qboolean resolve_ready = false;

static void
ResolveCreateRenderPass(void)
{
	const VkAttachmentDescription attachment = {
		.format = QVk_FindDepthFormat(),
		.samples = VK_SAMPLE_COUNT_1_BIT,
		.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
		.storeOp = VK_ATTACHMENT_STORE_OP_STORE,
		.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
		.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
		.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
		/* as the world's depth leaves its pass: the motion pass loads it so */
		.finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL};
	const VkAttachmentReference depthRef = {0, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};
	const VkSubpassDescription subpass = {
		.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS,
		.pDepthStencilAttachment = &depthRef};
	const VkPipelineStageFlags everyFragmentStage = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT |
													VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT |
													VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
	const VkSubpassDependency dependencies[] = {
		/* after the world's depth writes, and after last frame's reads of the copy */
		{.srcSubpass = VK_SUBPASS_EXTERNAL,
			.dstSubpass = 0,
			.srcStageMask = everyFragmentStage,
			.dstStageMask = everyFragmentStage,
			.srcAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
			.dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT |
							 VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
			.dependencyFlags = VK_DEPENDENCY_BY_REGION_BIT},
		/* before the motion vectors, TAA and the rest read it */
		{.srcSubpass = 0,
			.dstSubpass = VK_SUBPASS_EXTERNAL,
			.srcStageMask = everyFragmentStage,
			.dstStageMask = everyFragmentStage,
			.srcAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
			.dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT,
			.dependencyFlags = VK_DEPENDENCY_BY_REGION_BIT}};
	const VkRenderPassCreateInfo info = {
		.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO,
		.attachmentCount = 1,
		.pAttachments = &attachment,
		.subpassCount = 1,
		.pSubpasses = &subpass,
		.dependencyCount = 2,
		.pDependencies = dependencies};

	if (vkCreateRenderPass(vk_device.logical, &info, NULL, &resolve_pass.rp) != VK_SUCCESS)
	{
		resolve_pass.rp = VK_NULL_HANDLE;
	}
}

static void
ResolveCreatePipeline(void)
{
	const VkPipelineVertexInputStateCreateInfo noVertices = {
		.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
	qvkshader_t shaders[2];

	shaders[0] = QVk_CreateShader(world_warp_vert_spv, world_warp_vert_size, VK_SHADER_STAGE_VERTEX_BIT);
	shaders[1] = QVk_CreateShader(depth_resolve_frag_spv, depth_resolve_frag_size, VK_SHADER_STAGE_FRAGMENT_BIT);
	/* the clear is 1.0 and the test "less": sky (1.0) keeps the clear */
	resolve_pipeline.depthTestEnable = VK_TRUE;
	resolve_pipeline.depthWriteEnable = VK_TRUE;
	resolve_pipeline.cullMode = VK_CULL_MODE_NONE;
	QVk_CreatePipeline(&vk_samplerDescSetLayout, 1, &noVertices, &resolve_pipeline, &resolve_pass, shaders, 2);
	QVk_DebugSetObjectName((uint64_t)resolve_pipeline.pl, VK_OBJECT_TYPE_PIPELINE, "Pipeline: depth resolve");
	vkDestroyShaderModule(vk_device.logical, shaders[0].module, NULL);
	vkDestroyShaderModule(vk_device.logical, shaders[1].module, NULL);
}

static void
ResolveDestroyTarget(void)
{
	if (resolve_framebuffer != VK_NULL_HANDLE)
	{
		vkDestroyFramebuffer(vk_device.logical, resolve_framebuffer, NULL);
		resolve_framebuffer = VK_NULL_HANDLE;
	}

	if (resolve_sampleView != VK_NULL_HANDLE)
	{
		vkDestroyImageView(vk_device.logical, resolve_sampleView, NULL);
		resolve_sampleView = VK_NULL_HANDLE;
	}

	if (resolve_depth.imageView != VK_NULL_HANDLE)
	{
		vkDestroyImageView(vk_device.logical, resolve_depth.imageView, NULL);
		resolve_depth.imageView = VK_NULL_HANDLE;
	}

	if (resolve_depth.resource.image != VK_NULL_HANDLE)
	{
		image_destroy(&resolve_depth.resource);
	}
}

/* the copy at the swapchain's size, only with a multisampled world */
static qboolean
ResolveCreateTarget(void)
{
	VkFramebufferCreateInfo framebufferInfo = {
		.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,
		.renderPass = resolve_pass.rp,
		.attachmentCount = 1,
		.width = vk_swapchain.extent.width,
		.height = vk_swapchain.extent.height,
		.layers = 1};

	if ((resolve_pass.rp == VK_NULL_HANDLE) || !QVk_WorldIsMultisampled())
	{
		return false;
	}

	QVk_CreateDepthBuffer(VK_SAMPLE_COUNT_1_BIT, &resolve_depth);

	if (resolve_depth.imageView == VK_NULL_HANDLE)
	{
		return false;
	}

	QVk_DebugSetObjectName((uint64_t)resolve_depth.resource.image, VK_OBJECT_TYPE_IMAGE, "Depth Buffer: World, resolved");

	{
		const VkImageViewCreateInfo viewInfo = {
			.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
			.image = resolve_depth.resource.image,
			.viewType = VK_IMAGE_VIEW_TYPE_2D,
			.format = resolve_depth.format,
			.subresourceRange = {VK_IMAGE_ASPECT_DEPTH_BIT, 0, 1, 0, 1}};

		if (vkCreateImageView(vk_device.logical, &viewInfo, NULL, &resolve_sampleView) != VK_SUCCESS)
		{
			resolve_sampleView = VK_NULL_HANDLE;
			return false;
		}
	}

	framebufferInfo.pAttachments = &resolve_depth.imageView;

	if (vkCreateFramebuffer(vk_device.logical, &framebufferInfo, NULL, &resolve_framebuffer) != VK_SUCCESS)
	{
		resolve_framebuffer = VK_NULL_HANDLE;
		return false;
	}

	/* read like the world depth without MSAA: unfiltered, pixel for pixel */
	{
		const VkDescriptorImageInfo imageInfo = {
			.sampler = QVk_Sampler(S_NEAREST_UNNORMALIZED),
			.imageView = resolve_sampleView,
			.imageLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL};
		const VkWriteDescriptorSet write = {
			.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
			.dstSet = resolve_set,
			.dstBinding = 0,
			.descriptorCount = 1,
			.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
			.pImageInfo = &imageInfo};

		vkUpdateDescriptorSets(vk_device.logical, 1, &write, 0, NULL);
	}

	return true;
}

void
QVk_DepthResolveInit(void)
{
	const VkDescriptorSetAllocateInfo allocateInfo = {
		.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
		.descriptorPool = vk_descriptorPool,
		.descriptorSetCount = 1,
		.pSetLayouts = &vk_samplerDescSetLayout};

	resolve_ready = false;

	/* nothing to resolve without MSAA (a vid_restart changes it) */
	if (!QVk_WorldIsMultisampled())
	{
		return;
	}

	ResolveCreateRenderPass();

	if (resolve_pass.rp == VK_NULL_HANDLE)
	{
		return;
	}

	ResolveCreatePipeline();
	VK_VERIFY(vkAllocateDescriptorSets(vk_device.logical, &allocateInfo, &resolve_set));
	resolve_ready = ResolveCreateTarget();
}

void
QVk_DepthResolveResize(void)
{
	if (resolve_pass.rp == VK_NULL_HANDLE)
	{
		return;
	}

	ResolveDestroyTarget();
	resolve_ready = ResolveCreateTarget();
}

void
QVk_DepthResolveDestroy(void)
{
	ResolveDestroyTarget();
	QVk_DestroyPipeline(&resolve_pipeline);

	if (resolve_pass.rp != VK_NULL_HANDLE)
	{
		vkDestroyRenderPass(vk_device.logical, resolve_pass.rp, NULL);
		resolve_pass.rp = VK_NULL_HANDLE;
	}

	/* the descriptor pool goes with the rest */
	resolve_set = VK_NULL_HANDLE;
	resolve_ready = false;
}

/* a single-sample world depth exists: the world's own, or the copy */
qboolean
QVk_SingleDepthReadable(void)
{
	return QVk_WorldIsMultisampled() ? resolve_ready : QVk_DepthReadable();
}

/* the single-sample world depth as an attachment (load it read only) */
const qvktexture_t *
QVk_SingleDepth(void)
{
	return QVk_WorldIsMultisampled() ? &resolve_depth : &vk_depthbuffer;
}

/* and for shaders: a sampler2D, unnormalized, depth aspect */
const VkDescriptorSet *
QVk_SingleDepthSet(void)
{
	return QVk_WorldIsMultisampled() ? &resolve_set : &vk_depthDescriptorSet;
}

/* after the world pass, outside any render pass: makes the copy (with MSAA) */
void
QVk_DepthResolveRun(void)
{
	static const VkClearValue clearValue = {.depthStencil = {1.f, 0}};
	const VkRect2D scissor = {{0, 0}, vk_swapchain.extent};
	const VkViewport viewport = {0.f, 0.f, (float)vk_swapchain.extent.width, (float)vk_swapchain.extent.height, 0.f, 1.f};

	if (!resolve_ready || !QVk_DepthReadable())
	{
		return;
	}

	{
		const VkRenderPassBeginInfo beginInfo = {
			.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
			.renderPass = resolve_pass.rp,
			.framebuffer = resolve_framebuffer,
			.renderArea.offset = {0, 0},
			.renderArea.extent = vk_swapchain.extent,
			.clearValueCount = 1,
			.pClearValues = &clearValue};

		vkCmdBeginRenderPass(vk_activeCmdbuffer, &beginInfo, VK_SUBPASS_CONTENTS_INLINE);
	}

	/* like SMAA and the motion vectors: no world push constants on bind */
	vk_state.current_renderpass = RP_WORLD_WARP;
	QVk_BindPipeline(&resolve_pipeline);
	vkCmdSetViewport(vk_activeCmdbuffer, 0, 1, &viewport);
	vkCmdSetScissor(vk_activeCmdbuffer, 0, 1, &scissor);
	vkCmdBindDescriptorSets(vk_activeCmdbuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, resolve_pipeline.layout,
		0, 1, &vk_depthDescriptorSet, 0, NULL);
	vkCmdDraw(vk_activeCmdbuffer, 3, 1, 0, 0);
	vkCmdEndRenderPass(vk_activeCmdbuffer);
}
