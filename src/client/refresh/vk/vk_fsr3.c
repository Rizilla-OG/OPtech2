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
 * optech2: AMD FidelityFX FSR 3 (M3.5, r_upscaler 2): temporal upscaling.
 * The world is drawn at r_renderscale with a different sub-pixel camera shift
 * each frame (FSR 3's own sequence), and FSR 3 rebuilds it at the full size
 * from this frame and the frames before, found again through the motion
 * vectors (vk_motion.c). At r_renderscale 1 it's a temporal anti-aliasing of
 * its own, stronger than TAA. It takes TAA's and FSR 1's place while it's on.
 *
 * Right after the world pass and the motion vectors: FSR 3's compute passes
 * (fsr3/, through vk_fsr3_glue.cpp) write a full size image, which is copied
 * into the world image; the warp pass and the postprocess pass then take the
 * world as already full size. The FSR 3 context (its pipelines and history) is
 * only made once FSR 3 is asked for, and again after a resize.
 *
 * =======================================================================
 */

#ifdef USE_SDL3
#include <SDL3/SDL.h>
#else
#include <SDL2/SDL.h>
#endif

#include "header/local.h"
#include "header/fsr3_glue.h"

extern cvar_t *r_framegen;

#define FSR3_OUTPUT_FORMAT VK_FORMAT_R16G16B16A16_SFLOAT

extern qvktexture_t vk_colorbuffer; /* vk_common.c */
const qvktexture_t *QVk_MotionTarget(void); /* vk_motion.c */

static qboolean fsr3_created; /* the context and the output image */
static qboolean fsr3_failed; /* creating them failed: don't try every frame */
static qvktexture_t fsr3_output = QVVKTEXTURE_INIT;
static VkImageView fsr3_depthView = VK_NULL_HANDLE; /* the depth aspect alone */
static VkImage fsr3_depthViewImage = VK_NULL_HANDLE; /* the image it was made for */
static unsigned fsr3_jitterIndex;
static int fsr3_lastWidth, fsr3_lastHeight; /* the render size of the frame before */
static Uint64 fsr3_lastTicks;
static qboolean fsr3_ranLastFrame;
static qboolean fsr3_ranThisFrame; /* frame generation has this frame to work from */
static qvktexture_t fsr3_hudless = QVVKTEXTURE_INIT; /* frame generation: the finished view without the HUD */

/* asked for: r_upscaler 2 on a world drawn without vk_pixel_size's big pixels */
qboolean
QVk_Fsr3Wanted(void)
{
	return QVk_Fsr3Chosen() && !fsr3_failed;
}

/* optech2: FSR 3 is the chosen upscaler, whether or not it could start (sizes
   that depend on it must not flip when it fails: a failure is cleared by the
   swapchain rebuild a size change causes, which looped) */
qboolean
QVk_Fsr3Chosen(void)
{
	return r_upscaler && (r_upscaler->value >= 2.0f) && (!vk_pixel_size || (vk_pixel_size->value <= 1.0f));
}

/* on this frame: wanted, with motion vectors and the full screen view */
qboolean
QVk_Fsr3Active(void)
{
	return QVk_Fsr3Wanted() && QVk_MotionActive() && (viewsize->value >= 100.0f);
}

static void
Fsr3DestroyImages(void)
{
	if (fsr3_depthView != VK_NULL_HANDLE)
	{
		vkDestroyImageView(vk_device.logical, fsr3_depthView, NULL);
		fsr3_depthView = VK_NULL_HANDLE;
		fsr3_depthViewImage = VK_NULL_HANDLE;
	}

	if (fsr3_output.imageView != VK_NULL_HANDLE)
	{
		vkDestroyImageView(vk_device.logical, fsr3_output.imageView, NULL);
		fsr3_output.imageView = VK_NULL_HANDLE;
	}

	if (fsr3_output.resource.image != VK_NULL_HANDLE)
	{
		image_destroy(&fsr3_output.resource);
	}

	if (fsr3_hudless.resource.image != VK_NULL_HANDLE)
	{
		image_destroy(&fsr3_hudless.resource);
	}
}

static void
Fsr3Destroy(void)
{
	if (fsr3_created || (fsr3_output.resource.image != VK_NULL_HANDLE))
	{
		QVk_DeviceWaitIdle(); /* frames in flight use them */
	}

	/* how frame generation did: shown images against our own frames */
	if (fsr3_created && vk_swapchain.framegen && (vk_swapchain.sc != VK_NULL_HANDLE))
	{
		R_Printf(PRINT_ALL, "...frame generation: %llu images shown for %llu FSR 3 frames\n",
			(unsigned long long)Fsr3Glue_PresentCount(vk_swapchain.sc), (unsigned long long)Fsr3Glue_FrameCount());
	}
	else if (fsr3_created)
	{
		R_Printf(PRINT_ALL, "...FSR 3 ran %llu frames\n", (unsigned long long)Fsr3Glue_FrameCount());
	}

	Fsr3Glue_Destroy();
	Fsr3DestroyImages();
	fsr3_created = false;
	fsr3_ranLastFrame = false;
}

static qboolean
Fsr3Create(void)
{
	const uint32_t width = vk_swapchain.extent.width, height = vk_swapchain.extent.height;

	Fsr3Destroy();
	QVVKTEXTURE_CLEAR(fsr3_output);

	if ((QVk_CreateImage(width, height, FSR3_OUTPUT_FORMAT, VK_IMAGE_TILING_OPTIMAL,
			 VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
			 &fsr3_output) != VK_SUCCESS) ||
		(QVk_CreateImageView(&fsr3_output.resource.image, VK_IMAGE_ASPECT_COLOR_BIT, &fsr3_output.imageView,
			 FSR3_OUTPUT_FORMAT, 1) != VK_SUCCESS))
	{
		Fsr3DestroyImages();
		return false;
	}

	/* FSR 3 keeps its output in GENERAL (it writes it as a storage image) */
	ChangeColorBufferLayout(fsr3_output.resource.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL);

	/* frame generation: a copy of each finished view before the HUD goes on,
	   so AMD's optical flow and interpolation leave the HUD alone (it needs
	   swapchain images that can be copied from) */
	QVVKTEXTURE_CLEAR(fsr3_hudless);

	if (vk_swapchain.framegen && vk_device.screenshotSupported)
	{
		if (QVk_CreateImage(width, height, vk_swapchain.format, VK_IMAGE_TILING_OPTIMAL,
				VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
				&fsr3_hudless) == VK_SUCCESS)
		{
			ChangeColorBufferLayout(fsr3_hudless.resource.image, VK_IMAGE_LAYOUT_UNDEFINED,
				VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
		}
		else
		{
			QVVKTEXTURE_CLEAR(fsr3_hudless);
		}
	}

	/* optech2: with AMD's swapchain in use, frame generation comes with it */
	if (!Fsr3Glue_Create(vk_device.physical, vk_device.logical, width, height,
			vk_swapchain.framegen ? vk_swapchain.sc : VK_NULL_HANDLE, vk_swapchain.format))
	{
		Fsr3DestroyImages();
		return false;
	}

	fsr3_created = true;
	R_Printf(PRINT_ALL, "...created FSR 3 (%ux%u)\n", width, height);
	return true;
}

void
QVk_Fsr3Resize(void)
{
	Fsr3Destroy(); /* made again at the new size when next used */
	fsr3_failed = false;
}

void
QVk_Fsr3Destroy(void)
{
	Fsr3Destroy();
}

/* the camera's sub-pixel shift this frame, in NDC, for a world view of this
   size (FSR 3's sequence: longer the more it upscales) */
void
QVk_Fsr3Jitter(float viewportWidth, float viewportHeight, float *ndc, float *pixels)
{
	const int phases = Fsr3Glue_JitterPhaseCount((int)viewportWidth, (int)vk_swapchain.extent.width);

	Fsr3Glue_JitterOffset(&pixels[0], &pixels[1], (int)(fsr3_jitterIndex++ % (unsigned)((phases > 0) ? phases : 1)),
		phases);
	/* both NDC and pixels go down the screen here (the Vulkan projection) */
	ndc[0] = 2.0f * pixels[0] / viewportWidth;
	ndc[1] = 2.0f * pixels[1] / viewportHeight;
}

/* a view of the single-sample depth's depth aspect (FSR 3 samples it) */
static VkImageView
Fsr3DepthView(const qvktexture_t *depth)
{
	if ((fsr3_depthView != VK_NULL_HANDLE) && (fsr3_depthViewImage == depth->resource.image))
	{
		return fsr3_depthView;
	}

	if (fsr3_depthView != VK_NULL_HANDLE)
	{
		QVk_DeviceWaitIdle();
		vkDestroyImageView(vk_device.logical, fsr3_depthView, NULL);
		fsr3_depthView = VK_NULL_HANDLE;
	}

	if (QVk_CreateImageView(&depth->resource.image, VK_IMAGE_ASPECT_DEPTH_BIT, &fsr3_depthView, depth->format, 1) !=
		VK_SUCCESS)
	{
		fsr3_depthView = VK_NULL_HANDLE;
		return VK_NULL_HANDLE;
	}

	fsr3_depthViewImage = depth->resource.image;
	return fsr3_depthView;
}

static void
Fsr3Barrier(VkImage image, VkImageAspectFlags aspect, VkImageLayout from, VkImageLayout to,
	VkAccessFlags fromAccess, VkAccessFlags toAccess, VkPipelineStageFlags fromStage, VkPipelineStageFlags toStage)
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
		.subresourceRange = {aspect, 0, 1, 0, 1}};

	vkCmdPipelineBarrier(vk_activeCmdbuffer, fromStage, toStage, 0, 0, NULL, 0, NULL, 1, &barrier);
}

static VkImageAspectFlags
Fsr3DepthAspects(VkFormat format)
{
	switch (format)
	{
		case VK_FORMAT_D16_UNORM_S8_UINT:
		case VK_FORMAT_D24_UNORM_S8_UINT:
		case VK_FORMAT_D32_SFLOAT_S8_UINT:
			return VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT;
		default:
			return VK_IMAGE_ASPECT_DEPTH_BIT;
	}
}

/* right after the motion vectors; true when the world image now holds FSR
   2's full size result (the warp pass then takes it as full size) */
qboolean
QVk_Fsr3Run(float cameraNear, float cameraFar, float fovYDegrees)
{
	const qvktexture_t *depth = QVk_SingleDepth();
	const qvktexture_t *motion = QVk_MotionTarget();
	fsr3_glue_dispatch_t dispatch;
	VkViewport viewport;
	VkImageView depthView;
	Uint64 ticks;

	if (!QVk_Fsr3Active() || !QVk_MotionView(&viewport) || (viewport.x != 0.0f) || (viewport.y != 0.0f) ||
		(viewport.width < 1.0f) || (viewport.height < 1.0f) || !depth || !motion ||
		(motion->resource.image == VK_NULL_HANDLE))
	{
		fsr3_ranLastFrame = false;
		return false;
	}

	if (!fsr3_created && !Fsr3Create())
	{
		R_Printf(PRINT_ALL, "FSR 3 couldn't start; using FSR 1\n");
		fsr3_failed = true;
		return false;
	}

	depthView = Fsr3DepthView(depth);

	if (depthView == VK_NULL_HANDLE)
	{
		return false;
	}

	memset(&dispatch, 0, sizeof(dispatch));
	dispatch.color.image = vk_colorbuffer.resource.image;
	dispatch.color.view = vk_colorbuffer.imageView;
	dispatch.color.format = vk_colorbuffer.format;
	dispatch.depth.image = depth->resource.image;
	dispatch.depth.view = depthView;
	dispatch.depth.format = depth->format;
	dispatch.motion.image = motion->resource.image;
	dispatch.motion.view = motion->imageView;
	dispatch.motion.format = motion->format;
	dispatch.output.image = fsr3_output.resource.image;
	dispatch.output.view = fsr3_output.imageView;
	dispatch.output.format = FSR3_OUTPUT_FORMAT;
	dispatch.color.width = dispatch.depth.width = dispatch.motion.width = dispatch.output.width =
		vk_swapchain.extent.width;
	dispatch.color.height = dispatch.depth.height = dispatch.motion.height = dispatch.output.height =
		vk_swapchain.extent.height;
	dispatch.renderWidth = (uint32_t)viewport.width;
	dispatch.renderHeight = (uint32_t)viewport.height;
	dispatch.jitterX = r_jitterPixels[0];
	dispatch.jitterY = r_jitterPixels[1];

	ticks = SDL_GetTicks();
	dispatch.frameTimeMs = (fsr3_lastTicks && (ticks > fsr3_lastTicks)) ? (float)(ticks - fsr3_lastTicks) : 16.7f;
	dispatch.frameTimeMs = (dispatch.frameTimeMs > 100.0f) ? 100.0f : dispatch.frameTimeMs;
	fsr3_lastTicks = ticks;

	/* start over: no frame before, or one that doesn't follow on */
	dispatch.reset = !fsr3_ranLastFrame || !QVk_MotionContinues() || ((int)dispatch.renderWidth != fsr3_lastWidth) ||
					 ((int)dispatch.renderHeight != fsr3_lastHeight);
	dispatch.cameraNear = cameraNear;
	dispatch.cameraFar = cameraFar;
	dispatch.fovYRadians = fovYDegrees * (float)M_PI / 180.0f;
	dispatch.onlyGenerated = r_framegen && (r_framegen->value >= 2.0f); /* r_framegen 2: a test view */

	if (fsr3_hudless.resource.image != VK_NULL_HANDLE)
	{
		dispatch.hudless.image = fsr3_hudless.resource.image;
		dispatch.hudless.width = vk_swapchain.extent.width;
		dispatch.hudless.height = vk_swapchain.extent.height;
		dispatch.hudless.format = vk_swapchain.format;
	}

	/* FSR 3 samples the depth as a shader read-only image */
	Fsr3Barrier(depth->resource.image, Fsr3DepthAspects(depth->format),
		VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
		VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT,
		VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT);
	/* the world and motion images were last written by render passes */
	{
		const VkMemoryBarrier memoryBarrier = {
			.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER,
			.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
			.dstAccessMask = VK_ACCESS_SHADER_READ_BIT};

		vkCmdPipelineBarrier(vk_activeCmdbuffer, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
			VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 1, &memoryBarrier, 0, NULL, 0, NULL);
	}

	if (!Fsr3Glue_Dispatch(vk_activeCmdbuffer, &dispatch))
	{
		Fsr3Barrier(depth->resource.image, Fsr3DepthAspects(depth->format), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
			VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL, 0, 0, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
			VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
		fsr3_ranLastFrame = false;
		return false;
	}

	Fsr3Barrier(depth->resource.image, Fsr3DepthAspects(depth->format), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
		VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL, VK_ACCESS_SHADER_READ_BIT, VK_ACCESS_SHADER_READ_BIT,
		VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);

	/* the result over the whole world image */
	{
		const VkImageBlit region = {
			.srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
			.srcOffsets = {{0, 0, 0}, {(int32_t)vk_swapchain.extent.width, (int32_t)vk_swapchain.extent.height, 1}},
			.dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
			.dstOffsets = {{0, 0, 0}, {(int32_t)vk_swapchain.extent.width, (int32_t)vk_swapchain.extent.height, 1}}};

		Fsr3Barrier(fsr3_output.resource.image, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_GENERAL,
			VK_IMAGE_LAYOUT_GENERAL, VK_ACCESS_SHADER_WRITE_BIT, VK_ACCESS_TRANSFER_READ_BIT,
			VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT);
		Fsr3Barrier(vk_colorbuffer.resource.image, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
			VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_ACCESS_SHADER_READ_BIT, VK_ACCESS_TRANSFER_WRITE_BIT,
			VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT);
		vkCmdBlitImage(vk_activeCmdbuffer, fsr3_output.resource.image, VK_IMAGE_LAYOUT_GENERAL,
			vk_colorbuffer.resource.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region, VK_FILTER_NEAREST);
		Fsr3Barrier(vk_colorbuffer.resource.image, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
			VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT,
			VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_TRANSFER_BIT);
		/* the next frame's FSR 3 writes the output again */
		Fsr3Barrier(fsr3_output.resource.image, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_GENERAL,
			VK_IMAGE_LAYOUT_GENERAL, VK_ACCESS_TRANSFER_READ_BIT, VK_ACCESS_SHADER_WRITE_BIT,
			VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT);
	}

	fsr3_ranThisFrame = true;
	fsr3_lastWidth = (int)dispatch.renderWidth;
	fsr3_lastHeight = (int)dispatch.renderHeight;
	fsr3_ranLastFrame = true;
	return true;
}

/* before each present: a frame FSR 3 didn't run on (menus, console, a smaller
   view) gets no generated frame in front of it */
void
QVk_Fsr3EndFrame(void)
{
	if (!fsr3_ranThisFrame)
	{
		Fsr3Glue_SkipFramegen();
	}

	fsr3_ranThisFrame = false;
}

/* this frame's view goes to frame generation: copy it before the HUD */
qboolean
QVk_Fsr3HudlessWanted(void)
{
	return fsr3_ranThisFrame && vk_swapchain.framegen && (fsr3_hudless.resource.image != VK_NULL_HANDLE);
}

/* between the world drawn onto the swapchain image and the HUD: the image,
   left in COLOR_ATTACHMENT_OPTIMAL for the UI pass to go on with */
void
QVk_Fsr3HudlessCopy(VkImage swapchainImage)
{
	const VkImageCopy region = {
		.srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
		.dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
		.extent = {vk_swapchain.extent.width, vk_swapchain.extent.height, 1}};

	Fsr3Barrier(swapchainImage, VK_IMAGE_ASPECT_COLOR_BIT, QVk_PresentLayout(), VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
		VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_ACCESS_TRANSFER_READ_BIT, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
		VK_PIPELINE_STAGE_TRANSFER_BIT);
	/* last read by the frame before's frame generation */
	Fsr3Barrier(fsr3_hudless.resource.image, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
		VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_ACCESS_SHADER_READ_BIT, VK_ACCESS_TRANSFER_WRITE_BIT,
		VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT);
	vkCmdCopyImage(vk_activeCmdbuffer, swapchainImage, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
		fsr3_hudless.resource.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
	Fsr3Barrier(fsr3_hudless.resource.image, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
		VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT,
		VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT);
	Fsr3Barrier(swapchainImage, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
		VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_ACCESS_TRANSFER_READ_BIT,
		VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
		VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT);
}
