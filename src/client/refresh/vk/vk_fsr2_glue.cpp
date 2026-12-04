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
 * optech2: the C++ side of FSR 2 (vk_fsr2.c is the renderer's side). AMD's
 * FidelityFX FSR 2.2 (fsr2/, MIT) is C++ and its header has no C linkage, so
 * this file holds its context and hands the renderer a few plain C calls.
 * Vulkan calls go through volk, like the rest of the renderer.
 *
 * =======================================================================
 */

#include "fsr2/ffx_linux_compat.h" /* AMD's code is written for Windows */
#include "volk/volk.h"

#include "fsr2/ffx_fsr2.h"
#include "fsr2/vk/ffx_fsr2_vk.h"

#include <stdlib.h>
#include <string.h>

#include "header/fsr2_glue.h"

static FfxFsr2Context fsr2_context;
static void *fsr2_scratch = nullptr;
static bool fsr2_created = false;

extern "C" int
Fsr2Glue_Create(VkPhysicalDevice physicalDevice, VkDevice device, uint32_t displayWidth, uint32_t displayHeight)
{
	FfxFsr2ContextDescription description = {};
	const size_t scratchSize = ffxFsr2GetScratchMemorySizeVK(physicalDevice);

	Fsr2Glue_Destroy();

	fsr2_scratch = calloc(1, scratchSize);

	if (!fsr2_scratch)
	{
		return 0;
	}

	if (ffxFsr2GetInterfaceVK(&description.callbacks, fsr2_scratch, scratchSize, physicalDevice,
			vkGetDeviceProcAddr) != FFX_OK)
	{
		free(fsr2_scratch);
		fsr2_scratch = nullptr;
		return 0;
	}

	/* the world image is 0..1 colour (no HDR range yet), depth runs 0 near to
	   1 far, the motion vectors are at the world's size and without jitter;
	   the render size moves with r_renderscale */
	description.flags = FFX_FSR2_ENABLE_DYNAMIC_RESOLUTION;
	description.maxRenderSize.width = displayWidth;
	description.maxRenderSize.height = displayHeight;
	description.displaySize.width = displayWidth;
	description.displaySize.height = displayHeight;
	description.device = ffxGetDeviceVK(device);

	if (ffxFsr2ContextCreate(&fsr2_context, &description) != FFX_OK)
	{
		free(fsr2_scratch);
		fsr2_scratch = nullptr;
		return 0;
	}

	fsr2_created = true;
	return 1;
}

extern "C" void
Fsr2Glue_Destroy(void)
{
	if (fsr2_created)
	{
		ffxFsr2ContextDestroy(&fsr2_context);
		fsr2_created = false;
	}

	free(fsr2_scratch);
	fsr2_scratch = nullptr;
}

static FfxResource
Fsr2Texture(const fsr2_glue_image_t *image, const wchar_t *name, FfxResourceStates state)
{
	return ffxGetTextureResourceVK(&fsr2_context, image->image, image->view, image->width, image->height,
		image->format, name, state);
}

extern "C" int
Fsr2Glue_Dispatch(VkCommandBuffer commandBuffer, const fsr2_glue_dispatch_t *dispatch)
{
	FfxFsr2DispatchDescription description = {};

	if (!fsr2_created)
	{
		return 0;
	}

	description.commandList = ffxGetCommandListVK(commandBuffer);
	description.color = Fsr2Texture(&dispatch->color, L"FSR2_InputColor", FFX_RESOURCE_STATE_COMPUTE_READ);
	description.depth = Fsr2Texture(&dispatch->depth, L"FSR2_InputDepth", FFX_RESOURCE_STATE_COMPUTE_READ);
	description.motionVectors =
		Fsr2Texture(&dispatch->motion, L"FSR2_InputMotionVectors", FFX_RESOURCE_STATE_COMPUTE_READ);
	description.output = Fsr2Texture(&dispatch->output, L"FSR2_Output", FFX_RESOURCE_STATE_UNORDERED_ACCESS);
	description.exposure = ffxGetTextureResourceVK(&fsr2_context, VK_NULL_HANDLE, VK_NULL_HANDLE, 1, 1,
		VK_FORMAT_UNDEFINED, L"FSR2_EmptyExposure", FFX_RESOURCE_STATE_COMPUTE_READ);
	description.reactive = ffxGetTextureResourceVK(&fsr2_context, VK_NULL_HANDLE, VK_NULL_HANDLE, 1, 1,
		VK_FORMAT_UNDEFINED, L"FSR2_EmptyReactive", FFX_RESOURCE_STATE_COMPUTE_READ);
	description.transparencyAndComposition = ffxGetTextureResourceVK(&fsr2_context, VK_NULL_HANDLE, VK_NULL_HANDLE,
		1, 1, VK_FORMAT_UNDEFINED, L"FSR2_EmptyTransparencyAndComposition", FFX_RESOURCE_STATE_COMPUTE_READ);
	description.jitterOffset.x = dispatch->jitterX;
	description.jitterOffset.y = dispatch->jitterY;
	/* ours are in the world view's texture coordinates: times its size = pixels */
	description.motionVectorScale.x = (float)dispatch->renderWidth;
	description.motionVectorScale.y = (float)dispatch->renderHeight;
	description.renderSize.width = dispatch->renderWidth;
	description.renderSize.height = dispatch->renderHeight;
	description.enableSharpening = false; /* r_sharpen's RCAS runs in the postprocess pass */
	description.sharpness = 0.0f;
	description.frameTimeDelta = dispatch->frameTimeMs;
	description.preExposure = 1.0f;
	description.reset = dispatch->reset ? true : false;
	description.cameraNear = dispatch->cameraNear;
	description.cameraFar = dispatch->cameraFar;
	description.cameraFovAngleVertical = dispatch->fovYRadians;
	description.viewSpaceToMetersFactor = 0.0254f; /* a Quake unit is about an inch */

	return (ffxFsr2ContextDispatch(&fsr2_context, &description) == FFX_OK) ? 1 : 0;
}

extern "C" int
Fsr2Glue_JitterPhaseCount(int renderWidth, int displayWidth)
{
	return ffxFsr2GetJitterPhaseCount(renderWidth, displayWidth);
}

extern "C" void
Fsr2Glue_JitterOffset(float *x, float *y, int index, int phaseCount)
{
	if (ffxFsr2GetJitterOffset(x, y, index, phaseCount) != FFX_OK)
	{
		*x = *y = 0.0f;
	}
}
