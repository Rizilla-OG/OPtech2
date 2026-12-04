/*
 * Copyright (C) 2018-2019 Krzysztof Kondrak
 *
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
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA
 * 02111-1307, USA.
 *
 */

#include "header/local.h"
#include "header/fsr3_glue.h" /* optech2: AMD's frame generation swapchain */

/* internal helper */
static const char *
presentModeString(VkPresentModeKHR presentMode)
{
#define PMSTR(r) \
	case VK_##r: \
		return "VK_" #r
	switch (presentMode)
	{
		PMSTR(PRESENT_MODE_IMMEDIATE_KHR);
		PMSTR(PRESENT_MODE_MAILBOX_KHR);
		PMSTR(PRESENT_MODE_FIFO_KHR);
		PMSTR(PRESENT_MODE_FIFO_RELAXED_KHR);
		default:
			return "<unknown>";
	}
#undef PMSTR
}

/* internal helper */
static VkSurfaceFormatKHR
getSwapSurfaceFormat(const VkSurfaceFormatKHR *surfaceFormats, uint32_t formatCount)
{
	VkSurfaceFormatKHR swapSurfaceFormat;
	memset(&swapSurfaceFormat, 0, sizeof(swapSurfaceFormat));
	if (!surfaceFormats || !formatCount)
	{
		return swapSurfaceFormat;
	}

	for (size_t i = 0; i < formatCount; ++i)
	{
		if (surfaceFormats[i].colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR &&
			surfaceFormats[i].format == VK_FORMAT_B8G8R8A8_UNORM)
		{
			swapSurfaceFormat.colorSpace = surfaceFormats[i].colorSpace;
			swapSurfaceFormat.format = surfaceFormats[i].format;
			return swapSurfaceFormat;
		}
	}
	// no preferred format, so get the first one from list
	swapSurfaceFormat.colorSpace = surfaceFormats[0].colorSpace;
	swapSurfaceFormat.format = surfaceFormats[0].format;

	return swapSurfaceFormat;
}

/* optech2: the present mode picked waits for the display (FIFO kinds): what
   RE_IsVsyncActive reports, rather than what r_vsync asked for */
qboolean vk_present_waits = true;

static VkPresentModeKHR
PickedPresentMode(VkPresentModeKHR mode)
{
	vk_present_waits = (mode == VK_PRESENT_MODE_FIFO_KHR) || (mode == VK_PRESENT_MODE_FIFO_RELAXED_KHR);
	return mode;
}

/* internal helper */
// look to https://www.khronos.org/registry/vulkan/specs/1.2-extensions/man/html/VkPresentModeKHR.html for more information
static VkPresentModeKHR
getSwapPresentMode(const VkPresentModeKHR *presentModes, uint32_t presentModesCount, VkPresentModeKHR desiredMode)
{
	// PRESENT_MODE_FIFO_KHR is guaranteed to exist due to spec requirements
	VkPresentModeKHR usedPresentMode = VK_PRESENT_MODE_FIFO_KHR;

	if (!presentModes)
	{
		return PickedPresentMode(usedPresentMode);
	}

	// check if the desired present mode is supported
	for (uint32_t i = 0; i < presentModesCount; ++i)
	{
		// mode supported, nothing to do here
		if (presentModes[i] == desiredMode)
		{
			vk_config.present_mode = presentModeString(desiredMode);
			Com_Printf("...using present mode: %s\n", vk_config.present_mode);
			return PickedPresentMode(desiredMode);
		}
	}

	/* optech2: a waiting mode, and mailbox (promised no tearing), fall back to
	   FIFO (always there), so they never tear */
	if ((desiredMode == VK_PRESENT_MODE_FIFO_RELAXED_KHR) || (desiredMode == VK_PRESENT_MODE_FIFO_KHR) ||
		(desiredMode == VK_PRESENT_MODE_MAILBOX_KHR))
	{
		vk_config.present_mode = presentModeString(VK_PRESENT_MODE_FIFO_KHR);
		Com_Printf("...present mode %s not supported, using present mode: %s\n", presentModeString(desiredMode), vk_config.present_mode);
		return PickedPresentMode(VK_PRESENT_MODE_FIFO_KHR);
	}

	// preferred present mode not found - choose the next best thing
	for (uint32_t i = 0; i < presentModesCount; ++i)
	{
		// always prefer mailbox for triple buffering with whole image replace
		if (presentModes[i] == VK_PRESENT_MODE_MAILBOX_KHR)
		{
			usedPresentMode = presentModes[i];
			break;
		}
		// prefer immediate update with tearing
		else if (presentModes[i] == VK_PRESENT_MODE_IMMEDIATE_KHR)
		{
			usedPresentMode = presentModes[i];
		}
	}

	vk_config.present_mode = presentModeString(usedPresentMode);
	Com_Printf("...present mode %s not supported, using present mode: %s\n", presentModeString(desiredMode), vk_config.present_mode);
	return PickedPresentMode(usedPresentMode);
}

static const VkCompositeAlphaFlagBitsKHR compositeAlphaFlags[] = {
	VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
	VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR,
	VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR,
	VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR};

/* internal helper */
static VkCompositeAlphaFlagBitsKHR
getSupportedCompositeAlpha(VkCompositeAlphaFlagsKHR supportedFlags)
{
	for (int i = 0; i < 4; ++i)
	{
		if (supportedFlags & compositeAlphaFlags[i])
			return compositeAlphaFlags[i];
	}

	return VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR;
}

qboolean
QVk_CheckExtent(void)
{
	VkSurfaceCapabilitiesKHR surfaceCaps;
	VK_VERIFY(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(vk_device.physical, vk_surface, &surfaceCaps));

	if (surfaceCaps.currentExtent.width == 0 || surfaceCaps.currentExtent.height == 0)
	{
		return false;
	}

	return true;
}

/* optech2: frame generation (M3.5) puts AMD's FSR 3 swapchain in place of the
   Vulkan one: it presents on two spare queues from its own threads and shows a
   generated frame between each two of ours. Chosen when the renderer starts
   (r_framegen, vid_restart), as the render passes end in its image layout. */
extern cvar_t *r_framegen;

/* AMD's swapchain submits to our graphics queue through this, under our lock */
static VkResult
FramegenGameQueueSubmit(uint32_t submitCount, const VkSubmitInfo *submits, VkFence fence)
{
	return QVk_QueueSubmit(vk_device.gfxQueue, submitCount, submits, fence);
}

void
QVk_DestroySwapchain(VkSwapchainKHR swapchain, qboolean framegen)
{
	if (framegen)
	{
		Fsr3Glue_DestroySwapchain(vk_device.logical, swapchain);
	}
	else
	{
		vkDestroySwapchainKHR(vk_device.logical, swapchain, NULL);
	}
}

static VkResult
GetSwapchainImages(uint32_t *count, VkImage *images)
{
	if (vk_swapchain.framegen)
	{
		return Fsr3Glue_GetSwapchainImages(vk_device.logical, vk_swapchain.sc, count, images);
	}

	return vkGetSwapchainImagesKHR(vk_device.logical, vk_swapchain.sc, count, images);
}

VkResult
QVk_AcquireNextImage(VkSemaphore semaphore, uint32_t *imageIndex)
{
	if (vk_swapchain.framegen)
	{
		return Fsr3Glue_AcquireNextImage(vk_device.logical, vk_swapchain.sc, 500000000 /* 0.5 sec */, semaphore,
			imageIndex);
	}

	return vkAcquireNextImageKHR(vk_device.logical, vk_swapchain.sc, 500000000 /* 0.5 sec */, semaphore,
		VK_NULL_HANDLE, imageIndex);
}

VkResult
QVk_QueuePresent(const VkPresentInfoKHR *presentInfo)
{
	VkResult result;

	if (vk_swapchain.framegen)
	{
		/* not under our lock: AMD's present waits for its own threads,
		   which take the lock for their submits */
		return Fsr3Glue_QueuePresent(vk_device.gfxQueue, presentInfo);
	}

	QVk_LockQueue();
	result = vkQueuePresentKHR(vk_device.presentQueue, presentInfo);
	QVk_UnlockQueue();
	return result;
}

/* AMD's swapchain takes the image to show as a shader read-only one */
VkImageLayout
QVk_PresentLayout(void)
{
	return vk_swapchain.framegen ? VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL : VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
}

static VkResult
CreateSwapchain(VkSwapchainCreateInfoKHR *createInfo, qboolean framegen)
{
	if (framegen)
	{
		const fsr3_glue_queues_t queues = {
			.gameQueue = vk_device.gfxQueue,
			.gameFamily = (uint32_t)vk_device.gfxFamilyIndex,
			.submit = FramegenGameQueueSubmit,
			.presentQueue = vk_device.framegenPresentQueue,
			.acquireQueue = vk_device.framegenAcquireQueue,
			.spareFamily = (uint32_t)vk_device.framegenFamilyIndex};

		return Fsr3Glue_CreateSwapchain(vk_device.physical, vk_device.logical, createInfo, &queues,
			&vk_swapchain.sc);
	}

	return vkCreateSwapchainKHR(vk_device.logical, createInfo, NULL, &vk_swapchain.sc);
}

VkResult
QVk_CreateSwapchain()
{
	VkSurfaceCapabilitiesKHR surfaceCaps;
	VkSurfaceFormatKHR *surfaceFormats = NULL;
	VkPresentModeKHR *presentModes = NULL;
	uint32_t formatCount, presentModesCount;
	VkResult res;
	VkImage *tmp;

	VK_VERIFY(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(vk_device.physical, vk_surface, &surfaceCaps));
	VK_VERIFY(vkGetPhysicalDeviceSurfaceFormatsKHR(vk_device.physical, vk_surface, &formatCount, NULL));
	VK_VERIFY(vkGetPhysicalDeviceSurfacePresentModesKHR(vk_device.physical, vk_surface, &presentModesCount, NULL));

	if (formatCount > 0)
	{
		surfaceFormats = (VkSurfaceFormatKHR *)malloc(formatCount * sizeof(VkSurfaceFormatKHR));

		if (!surfaceFormats)
		{
			return VK_ERROR_OUT_OF_DEVICE_MEMORY;
		}

		res = vkGetPhysicalDeviceSurfaceFormatsKHR(vk_device.physical, vk_surface, &formatCount, surfaceFormats);

		if (res != VK_SUCCESS)
		{
			free(surfaceFormats);
			return res;
		}
	}

	if (presentModesCount > 0)
	{
		presentModes = (VkPresentModeKHR *)malloc(presentModesCount * sizeof(VkPresentModeKHR));

		if (!presentModes)
		{
			free(surfaceFormats);
			return VK_ERROR_OUT_OF_DEVICE_MEMORY;
		}

		res = vkGetPhysicalDeviceSurfacePresentModesKHR(vk_device.physical, vk_surface, &presentModesCount, presentModes);

		if (res != VK_SUCCESS)
		{
			free(surfaceFormats);
			free(presentModes);
			return res;
		}

		Com_Printf("Supported present modes: ");
		for (int i = 0; i < presentModesCount; i++)
		{
			Com_Printf("%s ", presentModeString(presentModes[i]));
			vk_config.supported_present_modes[i] = presentModeString(presentModes[i]);
		}
		Com_Printf("\n");
	}

	VkSurfaceFormatKHR swapSurfaceFormat = getSwapSurfaceFormat(surfaceFormats, formatCount);
	/* optech2: r_vsync 0 off (immediate), 1 on (FIFO), 2 adaptive (relaxed FIFO),
	   3 mailbox; it used to pick mailbox for "off" */
	static const VkPresentModeKHR vsync_modes[] = {
		VK_PRESENT_MODE_IMMEDIATE_KHR, VK_PRESENT_MODE_FIFO_KHR,
		VK_PRESENT_MODE_FIFO_RELAXED_KHR, VK_PRESENT_MODE_MAILBOX_KHR};
	const int vsync_index = ((r_vsync->value >= 0) && (r_vsync->value <= 3)) ? (int)r_vsync->value : 1;
	VkPresentModeKHR swapPresentMode = getSwapPresentMode(presentModes, presentModesCount, vsync_modes[vsync_index]);
	free(surfaceFormats);
	free(presentModes);

	VkExtent2D extent = surfaceCaps.currentExtent;
	if (extent.width == UINT32_MAX || extent.height == UINT32_MAX)
	{
		extent.width = Q_max(surfaceCaps.minImageExtent.width,
			Q_min(surfaceCaps.maxImageExtent.width, vid.width));
		extent.height = Q_max(surfaceCaps.minImageExtent.height,
			Q_min(surfaceCaps.maxImageExtent.height, vid.height));
	}

	// request at least 2 images - this fixes fullscreen crashes on AMD when launching the game in fullscreen
	uint32_t imageCount = Q_max(2, surfaceCaps.minImageCount);
	if (swapPresentMode != VK_PRESENT_MODE_FIFO_KHR)
		imageCount = Q_max(3, surfaceCaps.minImageCount);

	if (surfaceCaps.maxImageCount > 0)
	{
		imageCount = Q_min(imageCount, surfaceCaps.maxImageCount);
	}

	VkImageUsageFlags imgUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;

	// TRANSFER_SRC_BIT is required for taking screenshots
	if (surfaceCaps.supportedUsageFlags & VK_IMAGE_USAGE_TRANSFER_SRC_BIT)
	{
		imgUsage |= VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
		vk_device.screenshotSupported = true;
	}

	VkSwapchainKHR oldSwapchain = vk_swapchain.sc;
	VkSwapchainCreateInfoKHR scCreateInfo = {
		.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
		.pNext = NULL,
		.flags = 0,
		.surface = vk_surface,
		.minImageCount = imageCount,
		.imageFormat = swapSurfaceFormat.format,
		.imageColorSpace = swapSurfaceFormat.colorSpace,
		.imageExtent = extent,
		.imageArrayLayers = 1,
		.imageUsage = imgUsage,
		.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE,
		.queueFamilyIndexCount = 0,
		.pQueueFamilyIndices = NULL,
		.preTransform = (surfaceCaps.supportedTransforms & VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR) ? VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR : surfaceCaps.currentTransform,
		.compositeAlpha = getSupportedCompositeAlpha(surfaceCaps.supportedCompositeAlpha),
		.presentMode = swapPresentMode,
		.clipped = VK_TRUE,
		.oldSwapchain = oldSwapchain};

	uint32_t queueFamilyIndices[] = {(uint32_t)vk_device.gfxFamilyIndex, (uint32_t)vk_device.presentFamilyIndex};
	if (vk_device.presentFamilyIndex != vk_device.gfxFamilyIndex)
	{
		scCreateInfo.imageSharingMode = VK_SHARING_MODE_CONCURRENT;
		scCreateInfo.queueFamilyIndexCount = 2;
		scCreateInfo.pQueueFamilyIndices = queueFamilyIndices;
	}

	vk_swapchain.format = swapSurfaceFormat.format;
	vk_swapchain.extent = extent;
	Com_Printf("...trying swapchain extent: %dx%d\n", vk_swapchain.extent.width, vk_swapchain.extent.height);
	Com_Printf("...trying swapchain image format: %d\n", vk_swapchain.format);

	/* optech2: AMD's swapchain or Vulkan's: picked on a fresh start (the
	   render passes follow it), kept when the swapchain is only made again */
	{
		const qboolean freshStart = (oldSwapchain == VK_NULL_HANDLE);
		const qboolean oldFramegen = vk_swapchain.framegen;
		qboolean framegen = !freshStart ? oldFramegen : (r_framegen && (r_framegen->value > 0.0f) && (vk_device.framegenFamilyIndex >= 0));

		if (framegen && (oldSwapchain != VK_NULL_HANDLE))
		{
			/* AMD's swapchain takes no old one of its own kind: hand it over first */
			QVk_DestroySwapchain(oldSwapchain, oldFramegen);
			oldSwapchain = VK_NULL_HANDLE;
			scCreateInfo.oldSwapchain = VK_NULL_HANDLE;
		}

		res = CreateSwapchain(&scCreateInfo, framegen);

		if ((res != VK_SUCCESS) && framegen && freshStart)
		{
			Com_Printf("...frame generation swapchain failed (%s); frame generation off\n", QVk_GetError(res));
			framegen = false;
			res = CreateSwapchain(&scCreateInfo, false);
		}

		if (res != VK_SUCCESS)
		{
			return res;
		}

		vk_swapchain.framegen = framegen;

		if (framegen)
		{
			Com_Printf("...using AMD's FSR 3 frame generation swapchain\n");
		}
	}

	VK_VERIFY(GetSwapchainImages(&imageCount, NULL));
	tmp = (VkImage *)realloc(vk_swapchain.images, imageCount * sizeof(VkImage));
	YQ2_COM_CHECK_OOM(tmp, "realloc()",
		imageCount * sizeof(VkImage))
	if (!tmp)
	{
		/* unaware about YQ2_ATTR_NORETURN_FUNCPTR? */
		return VK_ERROR_OUT_OF_DEVICE_MEMORY;
	}

	vk_swapchain.images = tmp;
	vk_swapchain.imageCount = imageCount;
	res = GetSwapchainImages(&imageCount, vk_swapchain.images);

	if (oldSwapchain != VK_NULL_HANDLE)
		QVk_DestroySwapchain(oldSwapchain, false); /* optech2: never AMD's (handed over above) */

	return res;
}
