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
 * optech2: the C++ side of FSR 3 (vk_fsr3.c is the renderer's side). AMD's
 * FidelityFX SDK 1.1 (fsr3/, MIT) is C++ and its headers have no C linkage,
 * so this file holds its context and hands the renderer a few plain C calls.
 * The FSR 3 context runs the 3.1 upscaler; frame generation joins it later.
 * Vulkan calls go through volk, like the rest of the renderer.
 *
 * =======================================================================
 */

#include "fsr3/ffx_linux_compat.h" /* AMD's code is written for Windows */
#include "volk/volk.h"

#include <FidelityFX/host/ffx_fsr3.h>
#include <FidelityFX/host/backends/vk/ffx_vk.h>

#include <stdlib.h>
#include <stdint.h>
#include <string.h>

#include "header/fsr3_glue.h"

/* the backend interfaces FSR 3 wants: shared resources, upscaling, frame
   interpolation; each gets its own part of one scratch block */
#define FSR3_BACKENDS 3
/* AMD's backend keeps alignas(32) structures in its scratch block */
#define FSR3_SCRATCH_ALIGN 32

static FfxFsr3Context fsr3_context;
static VkDeviceContext fsr3_device;
static void *fsr3_scratchAllocation = nullptr; /* what calloc gave */
static char *fsr3_scratch = nullptr; /* the same, aligned */
static bool fsr3_created = false;
static uint64_t fsr3_frameId = 0;
static VkSwapchainKHR fsr3_framegenSwapchain = VK_NULL_HANDLE; /* AMD's, while frame generation is on */
static bool fsr3_framegenEnabled = false; /* what the swapchain was last told */

/* the swapchain calls this on the game queue's command buffer as it presents */
static FfxErrorCode
Fsr3FramegenCallback(const FfxFrameGenerationDispatchDescription *description, void *context)
{
	(void)context;
	return ffxFsr3DispatchFrameGeneration(description);
}

/* tell AMD's swapchain whether to put a generated frame before this one */
static FfxResource Fsr3Texture(const fsr3_glue_image_t *image, VkImageUsageFlags usage, const wchar_t *name,
	FfxResourceStates state);

static void
Fsr3ConfigureFramegen(bool enabled, uint64_t frameId, bool onlyGenerated, const fsr3_glue_image_t *hudless = nullptr)
{
	FfxFrameGenerationConfig config = {};

	if (fsr3_framegenSwapchain == VK_NULL_HANDLE)
	{
		return;
	}

	config.swapChain = reinterpret_cast<FfxSwapchain>(fsr3_framegenSwapchain);
	config.frameGenerationEnabled = enabled;
	config.frameGenerationCallback = Fsr3FramegenCallback;
	config.frameID = frameId;
	config.onlyPresentInterpolated = onlyGenerated;

	if (hudless && hudless->image)
	{
		config.HUDLessColor = Fsr3Texture(hudless,
			VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
			L"FSR3_HUDLessColor", FFX_RESOURCE_STATE_PIXEL_COMPUTE_READ);
	}

	ffxFsr3ConfigureFrameGeneration(&fsr3_context, &config);
	fsr3_framegenEnabled = enabled;
}

extern "C" int
Fsr3Glue_Create(VkPhysicalDevice physicalDevice, VkDevice device, uint32_t displayWidth, uint32_t displayHeight,
	VkSwapchainKHR framegenSwapchain, VkFormat backBufferFormat)
{
	FfxFsr3ContextDescription description = {};
	FfxInterface *backends[FSR3_BACKENDS] = {&description.backendInterfaceSharedResources,
		&description.backendInterfaceUpscaling, &description.backendInterfaceFrameInterpolation};
	const size_t scratchSize =
		(ffxGetScratchMemorySizeVK(physicalDevice, 1) + FSR3_SCRATCH_ALIGN - 1) & ~(size_t)(FSR3_SCRATCH_ALIGN - 1);
	FfxDevice ffxDevice;
	int i;

	Fsr3Glue_Destroy();

	fsr3_scratchAllocation = calloc(1, FSR3_BACKENDS * scratchSize + FSR3_SCRATCH_ALIGN);

	if (!fsr3_scratchAllocation)
	{
		return 0;
	}

	fsr3_scratch = reinterpret_cast<char *>(
		(reinterpret_cast<uintptr_t>(fsr3_scratchAllocation) + FSR3_SCRATCH_ALIGN - 1) &
		~static_cast<uintptr_t>(FSR3_SCRATCH_ALIGN - 1));

	fsr3_device.vkDevice = device;
	fsr3_device.vkPhysicalDevice = physicalDevice;
	fsr3_device.vkDeviceProcAddr = vkGetDeviceProcAddr;
	ffxDevice = ffxGetDeviceVK(&fsr3_device);

	for (i = 0; i < FSR3_BACKENDS; i++)
	{
		if (ffxGetInterfaceVK(backends[i], ffxDevice, fsr3_scratch + i * scratchSize, scratchSize, 1) !=
			FFX_OK)
		{
			Fsr3Glue_Destroy();
			return 0;
		}
	}

	/* the world image is 0..1 colour (no HDR range yet), depth runs 0 near to
	   1 far, the motion vectors are at the world's size and without jitter;
	   the render size moves with r_renderscale */
	description.flags = FFX_FSR3_ENABLE_DYNAMIC_RESOLUTION;

	/* frame generation rides along when AMD's swapchain is in use */
	if (framegenSwapchain == VK_NULL_HANDLE)
	{
		description.flags |= FFX_FSR3_ENABLE_UPSCALING_ONLY;
	}

	description.maxRenderSize.width = displayWidth;
	description.maxRenderSize.height = displayHeight;
	description.maxUpscaleSize.width = displayWidth;
	description.maxUpscaleSize.height = displayHeight;
	description.displaySize.width = displayWidth;
	description.displaySize.height = displayHeight;
	description.backBufferFormat = ffxGetSurfaceFormatVK(backBufferFormat);

	if (ffxFsr3ContextCreate(&fsr3_context, &description) != FFX_OK)
	{
		Fsr3Glue_Destroy();
		return 0;
	}

	fsr3_created = true;
	fsr3_frameId = 0;
	fsr3_framegenSwapchain = framegenSwapchain;
	fsr3_framegenEnabled = false;
	return 1;
}

extern "C" void
Fsr3Glue_Destroy(void)
{
	if (fsr3_created)
	{
		/* the swapchain mustn't call back into a context that's gone */
		if (fsr3_framegenEnabled)
		{
			Fsr3ConfigureFramegen(false, fsr3_frameId, false);
		}

		fsr3_framegenSwapchain = VK_NULL_HANDLE;
		ffxFsr3ContextDestroy(&fsr3_context);
		fsr3_created = false;
	}

	free(fsr3_scratchAllocation);
	fsr3_scratchAllocation = nullptr;
	fsr3_scratch = nullptr;
}

/* AMD's backend makes its own views; it needs the image as it was created */
static FfxResource
Fsr3Texture(const fsr3_glue_image_t *image, VkImageUsageFlags usage, const wchar_t *name, FfxResourceStates state)
{
	VkImageCreateInfo createInfo = {};

	createInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
	createInfo.imageType = VK_IMAGE_TYPE_2D;
	createInfo.format = image->format;
	createInfo.extent.width = image->width;
	createInfo.extent.height = image->height;
	createInfo.extent.depth = 1;
	createInfo.mipLevels = 1;
	createInfo.arrayLayers = 1;
	createInfo.samples = VK_SAMPLE_COUNT_1_BIT;
	createInfo.usage = usage;

	return ffxGetResourceVK(reinterpret_cast<void *>(image->image), ffxGetImageResourceDescriptionVK(image->image, createInfo), name,
		state);
}

extern "C" int
Fsr3Glue_Dispatch(VkCommandBuffer commandBuffer, const fsr3_glue_dispatch_t *dispatch)
{
	FfxFsr3DispatchUpscaleDescription description = {};

	if (!fsr3_created)
	{
		return 0;
	}

	description.commandList = ffxGetCommandListVK(commandBuffer);
	description.color =
		Fsr3Texture(&dispatch->color, VK_IMAGE_USAGE_SAMPLED_BIT, L"FSR3_InputColor", FFX_RESOURCE_STATE_COMPUTE_READ);
	description.depth =
		Fsr3Texture(&dispatch->depth, VK_IMAGE_USAGE_SAMPLED_BIT, L"FSR3_InputDepth", FFX_RESOURCE_STATE_COMPUTE_READ);
	description.motionVectors = Fsr3Texture(&dispatch->motion, VK_IMAGE_USAGE_SAMPLED_BIT,
		L"FSR3_InputMotionVectors", FFX_RESOURCE_STATE_COMPUTE_READ);
	description.upscaleOutput = Fsr3Texture(&dispatch->output, VK_IMAGE_USAGE_STORAGE_BIT, L"FSR3_Output",
		FFX_RESOURCE_STATE_UNORDERED_ACCESS);
	/* no exposure, reactive or transparency masks (empty resources) */
	description.jitterOffset.x = dispatch->jitterX;
	description.jitterOffset.y = dispatch->jitterY;
	/* ours are in the world view's texture coordinates: times its size = pixels */
	description.motionVectorScale.x = (float)dispatch->renderWidth;
	description.motionVectorScale.y = (float)dispatch->renderHeight;
	description.renderSize.width = dispatch->renderWidth;
	description.renderSize.height = dispatch->renderHeight;
	description.upscaleSize.width = dispatch->output.width;
	description.upscaleSize.height = dispatch->output.height;
	description.enableSharpening = false; /* r_sharpen's RCAS runs in the postprocess pass */
	description.sharpness = 0.0f;
	description.frameTimeDelta = dispatch->frameTimeMs;
	description.preExposure = 1.0f;
	description.reset = dispatch->reset ? true : false;
	description.cameraNear = dispatch->cameraNear;
	description.cameraFar = dispatch->cameraFar;
	description.cameraFovAngleVertical = dispatch->fovYRadians;
	description.viewSpaceToMetersFactor = 0.0254f; /* a Quake unit is about an inch */
	description.frameID = fsr3_frameId;

	if (ffxFsr3ContextDispatchUpscale(&fsr3_context, &description) != FFX_OK)
	{
		return 0;
	}

	/* frame generation reuses what the upscaler worked out (dilated depth and
	   motion); this only stores the frame's camera for its dispatch */
	if (fsr3_framegenSwapchain != VK_NULL_HANDLE)
	{
		FfxFsr3DispatchFrameGenerationPrepareDescription prepare = {};

		prepare.commandList = description.commandList;
		prepare.depth = description.depth;
		prepare.motionVectors = description.motionVectors;
		prepare.jitterOffset = description.jitterOffset;
		prepare.motionVectorScale = description.motionVectorScale;
		prepare.renderSize = description.renderSize;
		prepare.frameTimeDelta = description.frameTimeDelta;
		prepare.cameraNear = description.cameraNear;
		prepare.cameraFar = description.cameraFar;
		prepare.viewSpaceToMetersFactor = description.viewSpaceToMetersFactor;
		prepare.cameraFovAngleVertical = description.cameraFovAngleVertical;
		prepare.frameID = description.frameID;
		ffxFsr3ContextDispatchFrameGenerationPrepare(&fsr3_context, &prepare);
		Fsr3ConfigureFramegen(true, description.frameID, dispatch->onlyGenerated != 0, &dispatch->hudless);
	}

	fsr3_frameId++;
	return 1;
}

/* a frame without FSR 3 (menus, a smaller view): nothing to generate from */
extern "C" void
Fsr3Glue_SkipFramegen(void)
{
	if (fsr3_created && fsr3_framegenEnabled)
	{
		Fsr3ConfigureFramegen(false, fsr3_frameId, false);
	}
}

extern "C" int
Fsr3Glue_JitterPhaseCount(int renderWidth, int displayWidth)
{
	return ffxFsr3GetJitterPhaseCount(renderWidth, displayWidth);
}

extern "C" void
Fsr3Glue_JitterOffset(float *x, float *y, int index, int phaseCount)
{
	if (ffxFsr3GetJitterOffset(x, y, index, phaseCount) != FFX_OK)
	{
		*x = *y = 0.0f;
	}
}

/* AMD's frame generation swapchain: it presents on its own queue and thread,
   and puts the generated frames between ours */
static FfxSwapchainReplacementFunctions fsr3_swapchainFunctions;
static bool fsr3_haveSwapchainFunctions = false;

extern "C" VkResult
Fsr3Glue_CreateSwapchain(VkPhysicalDevice physicalDevice, VkDevice device, const VkSwapchainCreateInfoKHR *createInfo,
	const fsr3_glue_queues_t *queues, VkSwapchainKHR *swapchain)
{
	VkFrameInterpolationInfoFFX info = {};

	if (!fsr3_haveSwapchainFunctions)
	{
		if (ffxGetSwapchainReplacementFunctionsVK(reinterpret_cast<FfxDevice>(device), &fsr3_swapchainFunctions) !=
			FFX_OK)
		{
			return VK_ERROR_INITIALIZATION_FAILED;
		}

		fsr3_haveSwapchainFunctions = true;
	}

	info.physicalDevice = physicalDevice;
	info.device = device;
	info.gameQueue.queue = queues->gameQueue;
	info.gameQueue.familyIndex = queues->gameFamily;
	info.gameQueue.submitFunc = queues->submit;
	/* no async compute: interpolation runs on the game queue */
	info.presentQueue.queue = queues->presentQueue;
	info.presentQueue.familyIndex = queues->spareFamily;
	info.imageAcquireQueue.queue = queues->acquireQueue;
	info.imageAcquireQueue.familyIndex = queues->spareFamily;
	info.compositionMode = VK_COMPOSITION_MODE_NOT_FORCED_FFX;

	return fsr3_swapchainFunctions.createSwapchainFFX(device, createInfo, nullptr, swapchain, &info);
}

extern "C" void
Fsr3Glue_DestroySwapchain(VkDevice device, VkSwapchainKHR swapchain)
{
	if (fsr3_haveSwapchainFunctions)
	{
		fsr3_swapchainFunctions.destroySwapchainKHR(device, swapchain, nullptr);
	}
}

extern "C" VkResult
Fsr3Glue_GetSwapchainImages(VkDevice device, VkSwapchainKHR swapchain, uint32_t *count, VkImage *images)
{
	return fsr3_swapchainFunctions.getSwapchainImagesKHR(device, swapchain, count, images);
}

extern "C" VkResult
Fsr3Glue_AcquireNextImage(VkDevice device, VkSwapchainKHR swapchain, uint64_t timeout, VkSemaphore semaphore,
	uint32_t *imageIndex)
{
	return fsr3_swapchainFunctions.acquireNextImageKHR(device, swapchain, timeout, semaphore, VK_NULL_HANDLE,
		imageIndex);
}

extern "C" VkResult
Fsr3Glue_QueuePresent(VkQueue queue, const VkPresentInfoKHR *presentInfo)
{
	return fsr3_swapchainFunctions.queuePresentKHR(queue, presentInfo);
}

extern "C" void
Fsr3Glue_WaitForPresents(VkSwapchainKHR swapchain)
{
	ffxWaitForPresents(reinterpret_cast<FfxSwapchain>(swapchain));
}

/* how many images AMD's swapchain has shown, generated ones too */
extern "C" uint64_t
Fsr3Glue_PresentCount(VkSwapchainKHR swapchain)
{
	if (!fsr3_haveSwapchainFunctions || !fsr3_swapchainFunctions.getLastPresentCountFFX)
	{
		return 0;
	}

	return fsr3_swapchainFunctions.getLastPresentCountFFX(swapchain);
}

/* how many frames FSR 3 has worked on since it was made */
extern "C" uint64_t
Fsr3Glue_FrameCount(void)
{
	return fsr3_created ? fsr3_frameId : 0;
}
