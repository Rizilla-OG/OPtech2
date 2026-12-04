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
 * optech2: SMAA (Enhanced Subpixel Morphological Antialiasing, by Jorge
 * Jimenez et al., MIT licence, stuff/shaders/LICENSE-SMAA.txt) on the
 * finished world image (after the warp pass, FSR and the cel outlines, so
 * those get smoothed too), before the postprocess pass puts it on screen:
 *
 *   1. edges:  luma edges of the world image          -> smaa_edges
 *   2. weight: blending weights from the edge shapes  -> smaa_blend
 *              (with SMAA's precomputed area and search textures)
 *   3. blend:  each pixel mixed with its neighbours   -> smaa_output
 *
 * All three draw into swapchain-sized images through the warp pass's
 * render pass (one colour attachment, cleared, left shader readable).
 *
 * =======================================================================
 */

#include "header/local.h"
#include "../files/smaa_areatex.h"
#include "../files/smaa_searchtex.h"

enum
{
	SMAA_PASS_EDGES,
	SMAA_PASS_WEIGHTS,
	SMAA_PASS_BLEND,
	SMAA_PASS_COUNT
};

/* the three passes' targets */
static qvktexture_t smaa_targets[SMAA_PASS_COUNT] = {QVVKTEXTURE_INIT, QVVKTEXTURE_INIT, QVVKTEXTURE_INIT};
static VkFramebuffer smaa_framebuffers[SMAA_PASS_COUNT];

/* SMAA's look-up textures */
static qvktexture_t smaa_areaTexture = QVVKTEXTURE_INIT;
static qvktexture_t smaa_searchTexture = QVVKTEXTURE_INIT;

/* filtered views (SMAA reads between pixels) of the images it reads, and an
   unfiltered one of its result for the postprocess pass */
static VkDescriptorSet smaa_colorSet = VK_NULL_HANDLE; /* vk_colorbuffer */
static VkDescriptorSet smaa_warpSet = VK_NULL_HANDLE; /* vk_colorbufferWarp */
static VkDescriptorSet smaa_edgesSet = VK_NULL_HANDLE;
static VkDescriptorSet smaa_blendSet = VK_NULL_HANDLE;
static VkDescriptorSet smaa_outputSet = VK_NULL_HANDLE;
/* r_smaa 2 and 3 show the edges and the blending weights instead (debugging) */
static VkDescriptorSet smaa_edgesViewSet = VK_NULL_HANDLE;
static VkDescriptorSet smaa_blendViewSet = VK_NULL_HANDLE;

static qboolean smaa_ready = false;

qboolean
QVk_SmaaActive(void)
{
	/* optech2: TAA anti-aliases instead while it's on */
	return smaa_ready && r_smaa && r_smaa->value && !QVk_TaaActive() && !QVk_Fsr3Active(); /* or FSR 3 */
}

static void
SmaaAllocateSet(VkDescriptorSet *set)
{
	VkDescriptorSetAllocateInfo allocateInfo = {
		.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
		.pNext = NULL,
		.descriptorPool = vk_descriptorPool,
		.descriptorSetCount = 1,
		.pSetLayouts = &vk_samplerDescSetLayout};

	VK_VERIFY(vkAllocateDescriptorSets(vk_device.logical, &allocateInfo, set));
}

/* points a descriptor set at an image view through one of the shared samplers */
static void
SmaaWriteSet(VkDescriptorSet set, VkImageView view, qvksampler_t sampler)
{
	qvktexture_t binding = QVVKTEXTURE_INIT;

	binding.imageView = view;
	binding.descriptorSet = set;
	QVk_UpdateTextureSampler(&binding, sampler, sampler != S_NEAREST_UNNORMALIZED);
}

static void
SmaaDestroyTargets(void)
{
	int pass;

	for (pass = 0; pass < SMAA_PASS_COUNT; pass++)
	{
		if (smaa_framebuffers[pass] != VK_NULL_HANDLE)
		{
			vkDestroyFramebuffer(vk_device.logical, smaa_framebuffers[pass], NULL);
			smaa_framebuffers[pass] = VK_NULL_HANDLE;
		}

		if (smaa_targets[pass].imageView != VK_NULL_HANDLE)
		{
			vkDestroyImageView(vk_device.logical, smaa_targets[pass].imageView, NULL);
			smaa_targets[pass].imageView = VK_NULL_HANDLE;
		}

		if (smaa_targets[pass].resource.image != VK_NULL_HANDLE)
		{
			image_destroy(&smaa_targets[pass].resource);
		}
	}
}

static qboolean
SmaaCreateTargets(void)
{
	int pass;

	for (pass = 0; pass < SMAA_PASS_COUNT; pass++)
	{
		VkFramebufferCreateInfo framebufferInfo = {
			.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,
			.pNext = NULL,
			.flags = 0,
			.renderPass = vk_renderpasses[RP_WORLD_WARP].rp,
			.attachmentCount = 1,
			.width = vk_swapchain.extent.width,
			.height = vk_swapchain.extent.height,
			.layers = 1};

		QVk_CreateColorBuffer(VK_SAMPLE_COUNT_1_BIT, &smaa_targets[pass], VK_IMAGE_USAGE_SAMPLED_BIT, vk_swapchain.format);

		if (smaa_targets[pass].imageView == VK_NULL_HANDLE)
		{
			return false;
		}

		framebufferInfo.pAttachments = &smaa_targets[pass].imageView;

		if (vkCreateFramebuffer(vk_device.logical, &framebufferInfo, NULL, &smaa_framebuffers[pass]) != VK_SUCCESS)
		{
			smaa_framebuffers[pass] = VK_NULL_HANDLE;
			return false;
		}
	}

	return true;
}

static void
SmaaUpdateSets(void)
{
	SmaaWriteSet(smaa_colorSet, vk_colorbuffer.imageView, S_LINEAR);
	SmaaWriteSet(smaa_warpSet, vk_colorbufferWarp.imageView, S_LINEAR);
	SmaaWriteSet(smaa_edgesSet, smaa_targets[SMAA_PASS_EDGES].imageView, S_LINEAR);
	SmaaWriteSet(smaa_blendSet, smaa_targets[SMAA_PASS_WEIGHTS].imageView, S_LINEAR);
	SmaaWriteSet(smaa_outputSet, smaa_targets[SMAA_PASS_BLEND].imageView, S_NEAREST_UNNORMALIZED);
	SmaaWriteSet(smaa_edgesViewSet, smaa_targets[SMAA_PASS_EDGES].imageView, S_NEAREST_UNNORMALIZED);
	SmaaWriteSet(smaa_blendViewSet, smaa_targets[SMAA_PASS_WEIGHTS].imageView, S_NEAREST_UNNORMALIZED);
}

/* SMAA's textures are one and two channel; ours are RGBA */
static void
SmaaCreateLookupTextures(void)
{
	byte *rgba;
	int i;

	rgba = malloc(AREATEX_WIDTH * AREATEX_HEIGHT * 4);
	if (!rgba)
	{
		return;
	}

	for (i = 0; i < AREATEX_WIDTH * AREATEX_HEIGHT; i++)
	{
		rgba[i * 4 + 0] = areaTexBytes[i * 2 + 0];
		rgba[i * 4 + 1] = areaTexBytes[i * 2 + 1];
		rgba[i * 4 + 2] = 0;
		rgba[i * 4 + 3] = 255;
	}

	QVk_CreateTexture(&smaa_areaTexture, rgba, AREATEX_WIDTH, AREATEX_HEIGHT, S_LINEAR, true);
	free(rgba);

	rgba = malloc(SEARCHTEX_WIDTH * SEARCHTEX_HEIGHT * 4);
	if (!rgba)
	{
		return;
	}

	for (i = 0; i < SEARCHTEX_WIDTH * SEARCHTEX_HEIGHT; i++)
	{
		rgba[i * 4 + 0] = searchTexBytes[i];
		rgba[i * 4 + 1] = 0;
		rgba[i * 4 + 2] = 0;
		rgba[i * 4 + 3] = 255;
	}

	QVk_CreateTexture(&smaa_searchTexture, rgba, SEARCHTEX_WIDTH, SEARCHTEX_HEIGHT, S_LINEAR, true);
	free(rgba);
}

/* once, after the colour buffers, the descriptor pool and the samplers */
void
QVk_SmaaInit(void)
{
	smaa_ready = false;

	SmaaAllocateSet(&smaa_colorSet);
	SmaaAllocateSet(&smaa_warpSet);
	SmaaAllocateSet(&smaa_edgesSet);
	SmaaAllocateSet(&smaa_blendSet);
	SmaaAllocateSet(&smaa_outputSet);
	SmaaAllocateSet(&smaa_edgesViewSet);
	SmaaAllocateSet(&smaa_blendViewSet);
	SmaaCreateLookupTextures();

	if (!SmaaCreateTargets())
	{
		R_Printf(PRINT_ALL, "SMAA: couldn't make its images, it stays off\n");
		SmaaDestroyTargets();
		return;
	}

	SmaaUpdateSets();
	smaa_ready = (smaa_areaTexture.imageView != VK_NULL_HANDLE) &&
				 (smaa_searchTexture.imageView != VK_NULL_HANDLE);
}

/* the swapchain changed size: the colour buffers are new, so are ours */
void
QVk_SmaaResize(void)
{
	if (smaa_colorSet == VK_NULL_HANDLE)
	{
		return;
	}

	SmaaDestroyTargets();

	if (!SmaaCreateTargets())
	{
		SmaaDestroyTargets();
		smaa_ready = false;
		return;
	}

	SmaaUpdateSets();
}

void
QVk_SmaaDestroy(void)
{
	smaa_ready = false;
	SmaaDestroyTargets();
	QVk_ReleaseTexture(&smaa_areaTexture, false);
	QVk_ReleaseTexture(&smaa_searchTexture, false);

	/* the sets go with the descriptor pool */
	smaa_colorSet = VK_NULL_HANDLE;
	smaa_warpSet = VK_NULL_HANDLE;
	smaa_edgesSet = VK_NULL_HANDLE;
	smaa_blendSet = VK_NULL_HANDLE;
	smaa_outputSet = VK_NULL_HANDLE;
	smaa_edgesViewSet = VK_NULL_HANDLE;
	smaa_blendViewSet = VK_NULL_HANDLE;
}

/* records the three passes on the finished world image (vk_colorbuffer or
   vk_colorbufferWarp, outside any render pass) and gives back the result's
   descriptor set for the postprocess pass */
const VkDescriptorSet *
QVk_SmaaRun(const qvktexture_t *source)
{
	static const VkClearValue clearColor = {.color = {.float32 = {0.f, 0.f, 0.f, 0.f}}};
	const float width = (float)vk_swapchain.extent.width;
	const float height = (float)vk_swapchain.extent.height;
	/* SMAA_RT_METRICS */
	const float metrics[4] = {1.0f / width, 1.0f / height, width, height};
	const VkViewport viewport = {0.f, 0.f, width, height, 0.f, 1.f};
	const VkRect2D scissor = {{0, 0}, vk_swapchain.extent};
	const VkDescriptorSet sourceSet = (source == &vk_colorbufferWarp) ? smaa_warpSet : smaa_colorSet;
	qvkpipeline_t *pipelines[SMAA_PASS_COUNT] = {&vk_smaaEdgePipeline, &vk_smaaWeightPipeline, &vk_smaaBlendPipeline};
	const VkDescriptorSet passSets[SMAA_PASS_COUNT][3] = {
		{sourceSet, VK_NULL_HANDLE, VK_NULL_HANDLE},
		{smaa_edgesSet, smaa_areaTexture.descriptorSet, smaa_searchTexture.descriptorSet},
		{sourceSet, smaa_blendSet, VK_NULL_HANDLE},
	};
	const uint32_t passSetCounts[SMAA_PASS_COUNT] = {1, 3, 2};
	int pass;

	for (pass = 0; pass < SMAA_PASS_COUNT; pass++)
	{
		const VkRenderPassBeginInfo beginInfo = {
			.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
			.renderPass = vk_renderpasses[RP_WORLD_WARP].rp,
			.framebuffer = smaa_framebuffers[pass],
			.renderArea.offset = {0, 0},
			.renderArea.extent = vk_swapchain.extent,
			.clearValueCount = 1,
			.pClearValues = &clearColor};

		vkCmdBeginRenderPass(vk_activeCmdbuffer, &beginInfo, VK_SUBPASS_CONTENTS_INLINE);
		/* the warp pass's render pass: no world push constants on bind */
		vk_state.current_renderpass = RP_WORLD_WARP;
		QVk_BindPipeline(pipelines[pass]);
		vkCmdSetViewport(vk_activeCmdbuffer, 0, 1, &viewport);
		vkCmdSetScissor(vk_activeCmdbuffer, 0, 1, &scissor);
		vkCmdPushConstants(vk_activeCmdbuffer, pipelines[pass]->layout,
			VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(metrics), metrics);
		vkCmdPushConstants(vk_activeCmdbuffer, pipelines[pass]->layout,
			VK_SHADER_STAGE_FRAGMENT_BIT, PUSH_CONSTANT_VERTEX_SIZE * sizeof(float), sizeof(metrics), metrics);
		vkCmdBindDescriptorSets(vk_activeCmdbuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, pipelines[pass]->layout,
			0, passSetCounts[pass], passSets[pass], 0, NULL);
		vkCmdDraw(vk_activeCmdbuffer, 3, 1, 0, 0);
		vkCmdEndRenderPass(vk_activeCmdbuffer);
	}

	if (r_smaa->value == 2.0f)
	{
		return &smaa_edgesViewSet;
	}

	if (r_smaa->value == 3.0f)
	{
		return &smaa_blendViewSet;
	}

	return &smaa_outputSet;
}
