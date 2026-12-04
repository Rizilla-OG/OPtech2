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
 * optech2: the FSR 3 glue for builds without AMD's SDK (32-bit: the SDK keeps
 * Vulkan handles in pointers, which only fit on 64-bit). FSR 3 can't start
 * (r_upscaler 2 falls back as when the card lacks it) and frame generation's
 * swapchain fails, so the normal one is made.
 *
 * =======================================================================
 */

#include "header/local.h"
#include "header/fsr3_glue.h"

int
Fsr3Glue_Create(VkPhysicalDevice physicalDevice, VkDevice device, uint32_t displayWidth, uint32_t displayHeight,
	VkSwapchainKHR framegenSwapchain, VkFormat backBufferFormat)
{
	(void)physicalDevice;
	(void)device;
	(void)displayWidth;
	(void)displayHeight;
	(void)framegenSwapchain;
	(void)backBufferFormat;
	R_Printf(PRINT_ALL, "...AMD FSR 3 isn't in 32-bit builds\n");
	return 0;
}

void
Fsr3Glue_SkipFramegen(void)
{
}
void
Fsr3Glue_Destroy(void)
{
}

int
Fsr3Glue_Dispatch(VkCommandBuffer commandBuffer, const fsr3_glue_dispatch_t *dispatch)
{
	(void)commandBuffer;
	(void)dispatch;
	return 0;
}

int
Fsr3Glue_JitterPhaseCount(int renderWidth, int displayWidth)
{
	(void)renderWidth;
	(void)displayWidth;
	return 1;
}

void
Fsr3Glue_JitterOffset(float *x, float *y, int index, int phaseCount)
{
	(void)index;
	(void)phaseCount;
	*x = 0.0f;
	*y = 0.0f;
}

VkResult
Fsr3Glue_CreateSwapchain(VkPhysicalDevice physicalDevice, VkDevice device, const VkSwapchainCreateInfoKHR *createInfo,
	const fsr3_glue_queues_t *queues, VkSwapchainKHR *swapchain)
{
	(void)physicalDevice;
	(void)device;
	(void)createInfo;
	(void)queues;
	(void)swapchain;
	return VK_ERROR_FEATURE_NOT_PRESENT;
}

void
Fsr3Glue_DestroySwapchain(VkDevice device, VkSwapchainKHR swapchain)
{
	(void)device;
	(void)swapchain;
}

VkResult
Fsr3Glue_GetSwapchainImages(VkDevice device, VkSwapchainKHR swapchain, uint32_t *count, VkImage *images)
{
	(void)device;
	(void)swapchain;
	(void)count;
	(void)images;
	return VK_ERROR_FEATURE_NOT_PRESENT;
}

VkResult
Fsr3Glue_AcquireNextImage(VkDevice device, VkSwapchainKHR swapchain, uint64_t timeout, VkSemaphore semaphore,
	uint32_t *imageIndex)
{
	(void)device;
	(void)swapchain;
	(void)timeout;
	(void)semaphore;
	(void)imageIndex;
	return VK_ERROR_FEATURE_NOT_PRESENT;
}

VkResult
Fsr3Glue_QueuePresent(VkQueue queue, const VkPresentInfoKHR *presentInfo)
{
	(void)queue;
	(void)presentInfo;
	return VK_ERROR_FEATURE_NOT_PRESENT;
}

void
Fsr3Glue_WaitForPresents(VkSwapchainKHR swapchain)
{
	(void)swapchain;
}
uint64_t
Fsr3Glue_PresentCount(VkSwapchainKHR swapchain)
{
	(void)swapchain;
	return 0;
}
uint64_t
Fsr3Glue_FrameCount(void)
{
	return 0;
}
