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
 * optech2: plain C calls into AMD's FSR 2 (vk_fsr2_glue.cpp), for vk_fsr2.c.
 *
 * =======================================================================
 */

#ifndef REF_VK_FSR2_GLUE_H
#define REF_VK_FSR2_GLUE_H

/* C++ (vk_fsr2_glue.cpp) gives the members their zero start too */
#ifdef __cplusplus
#define FSR2_GLUE_ZERO = {}
extern "C"
{
#else
#define FSR2_GLUE_ZERO
#endif

	/* one image FSR 2 reads or writes: its full size; renderWidth and
	   renderHeight say how much of the inputs holds this frame */
	typedef struct fsr2_glue_image_s
	{
		VkImage image FSR2_GLUE_ZERO;
		VkImageView view FSR2_GLUE_ZERO;
		uint32_t width FSR2_GLUE_ZERO;
		uint32_t height FSR2_GLUE_ZERO;
		VkFormat format FSR2_GLUE_ZERO;
	} fsr2_glue_image_t;

	typedef struct fsr2_glue_dispatch_s
	{
		fsr2_glue_image_t color, depth, motion, output;
		uint32_t renderWidth FSR2_GLUE_ZERO;
		uint32_t renderHeight FSR2_GLUE_ZERO;
		float jitterX FSR2_GLUE_ZERO; /* in render pixels */
		float jitterY FSR2_GLUE_ZERO;
		float frameTimeMs FSR2_GLUE_ZERO;
		int reset FSR2_GLUE_ZERO; /* the frame before doesn't follow on (new map, teleport, size change) */
		float cameraNear FSR2_GLUE_ZERO;
		float cameraFar FSR2_GLUE_ZERO;
		float fovYRadians FSR2_GLUE_ZERO;
	} fsr2_glue_dispatch_t;

	int Fsr2Glue_Create(VkPhysicalDevice physicalDevice, VkDevice device, uint32_t displayWidth, uint32_t displayHeight);
	void Fsr2Glue_Destroy(void);
	int Fsr2Glue_Dispatch(VkCommandBuffer commandBuffer, const fsr2_glue_dispatch_t *dispatch);
	int Fsr2Glue_JitterPhaseCount(int renderWidth, int displayWidth);
	void Fsr2Glue_JitterOffset(float *x, float *y, int index, int phaseCount);

#ifdef __cplusplus
}
#endif

#endif
