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
 * optech2: plain C calls into AMD's FSR 3 (vk_fsr3_glue.cpp), for vk_fsr3.c.
 *
 * =======================================================================
 */

#ifndef REF_VK_FSR3_GLUE_H
#define REF_VK_FSR3_GLUE_H

/* C++ (vk_fsr3_glue.cpp) gives the members their zero start too */
#ifdef __cplusplus
#define FSR3_GLUE_ZERO = {}
extern "C"
{
#else
#define FSR3_GLUE_ZERO
#endif

	/* one image FSR 3 reads or writes: its full size; renderWidth and
	   renderHeight say how much of the inputs holds this frame */
	typedef struct fsr3_glue_image_s
	{
		VkImage image FSR3_GLUE_ZERO;
		VkImageView view FSR3_GLUE_ZERO;
		uint32_t width FSR3_GLUE_ZERO;
		uint32_t height FSR3_GLUE_ZERO;
		VkFormat format FSR3_GLUE_ZERO;
	} fsr3_glue_image_t;

	typedef struct fsr3_glue_dispatch_s
	{
		fsr3_glue_image_t color, depth, motion, output;
		fsr3_glue_image_t hudless; /* frame generation: the view without the HUD (image NULL: none) */
		uint32_t renderWidth FSR3_GLUE_ZERO;
		uint32_t renderHeight FSR3_GLUE_ZERO;
		float jitterX FSR3_GLUE_ZERO; /* in render pixels */
		float jitterY FSR3_GLUE_ZERO;
		float frameTimeMs FSR3_GLUE_ZERO;
		int reset FSR3_GLUE_ZERO; /* the frame before doesn't follow on (new map, teleport, size change) */
		float cameraNear FSR3_GLUE_ZERO;
		float cameraFar FSR3_GLUE_ZERO;
		float fovYRadians FSR3_GLUE_ZERO;
		int onlyGenerated FSR3_GLUE_ZERO; /* frame generation test: show the generated frames alone */
	} fsr3_glue_dispatch_t;

	/* framegenSwapchain: AMD's swapchain to generate frames for, or VK_NULL_HANDLE */
	int Fsr3Glue_Create(VkPhysicalDevice physicalDevice, VkDevice device, uint32_t displayWidth, uint32_t displayHeight,
		VkSwapchainKHR framegenSwapchain, VkFormat backBufferFormat);
	void Fsr3Glue_SkipFramegen(void);
	void Fsr3Glue_Destroy(void);
	int Fsr3Glue_Dispatch(VkCommandBuffer commandBuffer, const fsr3_glue_dispatch_t *dispatch);
	int Fsr3Glue_JitterPhaseCount(int renderWidth, int displayWidth);
	void Fsr3Glue_JitterOffset(float *x, float *y, int index, int phaseCount);

	/* the queues AMD's frame generation swapchain uses: our graphics queue (its
	   submits there go through submit, which takes our queue lock) and two
	   spare ones of its own */
	typedef VkResult (*fsr3_glue_submit_t)(uint32_t submitCount, const VkSubmitInfo *submits, VkFence fence);

	typedef struct fsr3_glue_queues_s
	{
		VkQueue gameQueue FSR3_GLUE_ZERO;
		uint32_t gameFamily FSR3_GLUE_ZERO;
		fsr3_glue_submit_t submit FSR3_GLUE_ZERO;
		VkQueue presentQueue FSR3_GLUE_ZERO;
		VkQueue acquireQueue FSR3_GLUE_ZERO;
		uint32_t spareFamily FSR3_GLUE_ZERO;
	} fsr3_glue_queues_t;

	/* AMD's frame generation swapchain, in place of the five Vulkan calls */
	VkResult Fsr3Glue_CreateSwapchain(VkPhysicalDevice physicalDevice, VkDevice device,
		const VkSwapchainCreateInfoKHR *createInfo, const fsr3_glue_queues_t *queues, VkSwapchainKHR *swapchain);
	void Fsr3Glue_DestroySwapchain(VkDevice device, VkSwapchainKHR swapchain);
	VkResult Fsr3Glue_GetSwapchainImages(VkDevice device, VkSwapchainKHR swapchain, uint32_t *count, VkImage *images);
	VkResult Fsr3Glue_AcquireNextImage(VkDevice device, VkSwapchainKHR swapchain, uint64_t timeout,
		VkSemaphore semaphore, uint32_t *imageIndex);
	VkResult Fsr3Glue_QueuePresent(VkQueue queue, const VkPresentInfoKHR *presentInfo);
	void Fsr3Glue_WaitForPresents(VkSwapchainKHR swapchain);
	uint64_t Fsr3Glue_PresentCount(VkSwapchainKHR swapchain);
	uint64_t Fsr3Glue_FrameCount(void);

#ifdef __cplusplus
}
#endif

#endif
