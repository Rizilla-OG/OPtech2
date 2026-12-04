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
 * optech2: offscreen views (M4 prep: more than one view a frame). A refdef
 * with view_target N (1..VK_VIEW_TARGETS) is drawn into an image of its own
 * at the refdef's width and height, in pixels, instead of the screen: the
 * groundwork for mirrors, security cameras, planar water and, later, each
 * light's shadow view. The image is then a picture named "*viewN" (drawn with
 * the 2D calls now; world surfaces later).
 *
 * The images have the world pass's attachments (colour in the world's format,
 * depth, MSAA colour when it's on), so a view is drawn with the world's own
 * render pass and every one of its pipelines. Offscreen views are drawn before
 * the main view, between the (still empty) world pass and its restart.
 *
 * =======================================================================
 */

#include "header/local.h"

typedef struct
{
	uint32_t width, height; /* 0: not made yet */
	qvktexture_t color; /* single-sample, read as a picture after */
	qvktexture_t depth;
	qvktexture_t msaa; /* with MSAA, drawn into and resolved into color */
	VkFramebuffer framebuffer;
	VkImageView opaque_view; /* the colour read with alpha 1: the world's shaders leave any alpha there */
	image_t picture; /* "*viewN" */
	qboolean drawn; /* holds a view (since the last vid_restart) */
} view_target_t;

static view_target_t view_targets[VK_VIEW_TARGETS];

static void
ViewTargetDestroyImages(view_target_t *target)
{
	qvktexture_t *images[3] = {&target->color, &target->depth, &target->msaa};
	int i;

	if (target->framebuffer != VK_NULL_HANDLE)
	{
		vkDestroyFramebuffer(vk_device.logical, target->framebuffer, NULL);
		target->framebuffer = VK_NULL_HANDLE;
	}

	if (target->opaque_view != VK_NULL_HANDLE)
	{
		vkDestroyImageView(vk_device.logical, target->opaque_view, NULL);
		target->opaque_view = VK_NULL_HANDLE;
	}

	for (i = 0; i < 3; i++)
	{
		if (images[i]->imageView != VK_NULL_HANDLE)
		{
			vkDestroyImageView(vk_device.logical, images[i]->imageView, NULL);
			images[i]->imageView = VK_NULL_HANDLE;
		}

		if (images[i]->resource.image != VK_NULL_HANDLE)
		{
			image_destroy(&images[i]->resource);
		}
	}

	target->width = target->height = 0;
	target->drawn = false;
}

/* the images and framebuffer at this size; false when they can't be made */
static qboolean
ViewTargetMake(view_target_t *target, int number, uint32_t width, uint32_t height)
{
	const VkSampleCountFlagBits samples = vk_renderpasses[RP_WORLD].sampleCount;
	if ((target->width == width) && (target->height == height) && (target->framebuffer != VK_NULL_HANDLE))
	{
		return true;
	}

	if (target->framebuffer != VK_NULL_HANDLE)
	{
		/* a new size: frames in flight may still read the old images */
		vkDeviceWaitIdle(vk_device.logical);
	}

	ViewTargetDestroyImages(target);
	QVVKTEXTURE_CLEAR(target->color); /* a fresh image each: one mip level */
	QVVKTEXTURE_CLEAR(target->depth);
	QVVKTEXTURE_CLEAR(target->msaa);

	QVk_CreateColorBufferSized(width, height, VK_SAMPLE_COUNT_1_BIT, &target->color, VK_IMAGE_USAGE_SAMPLED_BIT,
		QVk_WorldColorFormat());
	QVk_CreateDepthBufferSized(width, height, samples, &target->depth);

	if (samples != VK_SAMPLE_COUNT_1_BIT)
	{
		QVk_CreateColorBufferSized(width, height, samples, &target->msaa, VK_IMAGE_USAGE_INPUT_ATTACHMENT_BIT,
			QVk_WorldColorFormat());
	}

	if ((target->color.imageView == VK_NULL_HANDLE) || (target->depth.imageView == VK_NULL_HANDLE) ||
		((samples != VK_SAMPLE_COUNT_1_BIT) && (target->msaa.imageView == VK_NULL_HANDLE)))
	{
		ViewTargetDestroyImages(target);
		return false;
	}

	{
		/* in the world pass's order: colour, depth, MSAA colour */
		const VkImageView attachments[3] = {target->color.imageView, target->depth.imageView, target->msaa.imageView};
		const VkFramebufferCreateInfo framebufferInfo = {
			.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,
			.renderPass = vk_renderpasses[RP_WORLD].rp,
			.attachmentCount = (samples != VK_SAMPLE_COUNT_1_BIT) ? 3 : 2,
			.pAttachments = attachments,
			.width = width,
			.height = height,
			.layers = 1};

		if (vkCreateFramebuffer(vk_device.logical, &framebufferInfo, NULL, &target->framebuffer) != VK_SUCCESS)
		{
			target->framebuffer = VK_NULL_HANDLE;
			ViewTargetDestroyImages(target);
			return false;
		}
	}

	/* 2D pictures blend by alpha, so the picture reads alpha as 1 */
	{
		const VkImageViewCreateInfo viewInfo = {
			.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
			.image = target->color.resource.image,
			.viewType = VK_IMAGE_VIEW_TYPE_2D,
			.format = target->color.format,
			.components = {VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY,
				VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_ONE},
			.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}};

		if (vkCreateImageView(vk_device.logical, &viewInfo, NULL, &target->opaque_view) != VK_SUCCESS)
		{
			target->opaque_view = VK_NULL_HANDLE;
			ViewTargetDestroyImages(target);
			return false;
		}
	}

	/* the picture: its descriptor set is made once and pointed at each new image */
	if (target->picture.vk_texture.descriptorSet == VK_NULL_HANDLE)
	{
		const VkDescriptorSetAllocateInfo allocateInfo = {
			.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
			.descriptorPool = vk_descriptorPool,
			.descriptorSetCount = 1,
			.pSetLayouts = &vk_samplerDescSetLayout};

		VK_VERIFY(vkAllocateDescriptorSets(vk_device.logical, &allocateInfo, &target->picture.vk_texture.descriptorSet));
	}

	{
		VkDescriptorSet set = target->picture.vk_texture.descriptorSet;

		target->picture.vk_texture = target->color;
		target->picture.vk_texture.imageView = target->opaque_view;
		target->picture.vk_texture.descriptorSet = set;
	}

	QVk_UpdateTextureSampler(&target->picture.vk_texture, S_LINEAR, true);
	snprintf(target->picture.name, sizeof(target->picture.name), "*view%d", number);
	target->picture.type = it_pic;
	target->picture.width = target->picture.upload_width = width;
	target->picture.height = target->picture.upload_height = height;
	target->picture.sl = target->picture.tl = 0.0f;
	target->picture.sh = target->picture.th = 1.0f;
	target->picture.scrap = false;
	target->width = width;
	target->height = height;
	return true;
}

/* begins the world pass on view target number's images (the world pass and
   no other must have just ended); false when there's no such target */
qboolean
QVk_ViewTargetBegin(int number, int width, int height)
{
	const VkClearValue clearValues[3] = {
		{.color = {.float32 = {0.f, 0.f, 0.f, 1.f}}},
		{.depthStencil = {1.f, 0}},
		{.color = {.float32 = {0.f, 0.f, 0.f, 1.f}}}};
	view_target_t *target;

	if ((number < 1) || (number > VK_VIEW_TARGETS) || (width < 1) || (height < 1) ||
		(width > (int)vk_device.properties.limits.maxFramebufferWidth) ||
		(height > (int)vk_device.properties.limits.maxFramebufferHeight))
	{
		return false;
	}

	target = &view_targets[number - 1];

	if (!ViewTargetMake(target, number, (uint32_t)width, (uint32_t)height))
	{
		return false;
	}

	{
		const VkRenderPassBeginInfo beginInfo = {
			.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
			.renderPass = vk_renderpasses[RP_WORLD].rp,
			.framebuffer = target->framebuffer,
			.renderArea.offset = {0, 0},
			.renderArea.extent = {target->width, target->height},
			.clearValueCount = (vk_renderpasses[RP_WORLD].sampleCount != VK_SAMPLE_COUNT_1_BIT) ? 3 : 2,
			.pClearValues = clearValues};

		vkCmdBeginRenderPass(vk_activeCmdbuffer, &beginInfo, VK_SUBPASS_CONTENTS_INLINE);
	}

	vk_state.current_renderpass = RP_WORLD;
	target->drawn = true;
	return true;
}

/* the picture "*viewN", once a view was drawn into it; else NULL */
image_t *
QVk_ViewTargetPicture(const char *name)
{
	int number;

	if (!name || (strncmp(name, "*view", 5) != 0))
	{
		return NULL;
	}

	number = atoi(name + 5);

	if ((number < 1) || (number > VK_VIEW_TARGETS) || !view_targets[number - 1].drawn)
	{
		return NULL;
	}

	return &view_targets[number - 1].picture;
}

/* before the render passes go (vid_restart): they're made again on use */
void
QVk_ViewTargetsDestroy(void)
{
	int i;

	for (i = 0; i < VK_VIEW_TARGETS; i++)
	{
		ViewTargetDestroyImages(&view_targets[i]);
		/* the descriptor pool goes with the rest */
		view_targets[i].picture.vk_texture.descriptorSet = VK_NULL_HANDLE;
	}
}
