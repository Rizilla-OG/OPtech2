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

static void PickFramegenQueues(const VkQueueFamilyProperties *families, const VkBool32 *presents, uint32_t count,
	int gfxFamily, int presentFamily, int transferFamily); /* optech2 */

/* optech2: how many extensions the device lists (0 when it can't list them) */
static uint32_t
deviceExtensionCount(VkPhysicalDevice physicalDevice)
{
	uint32_t count = 0;

	if (vkEnumerateDeviceExtensionProperties(physicalDevice, NULL, &count, NULL) != VK_SUCCESS)
	{
		return 0;
	}

	return count;
}

/* internal helper */
static qboolean
deviceExtensionsSupported(const VkPhysicalDevice *physicalDevice, const char *extensionName)
{
	uint32_t availableExtCount = deviceExtensionCount(*physicalDevice);
	qboolean vk_extension_available = false;

	if (availableExtCount > 0)
	{
		VkExtensionProperties *extensions;
		uint32_t i;

		extensions = (VkExtensionProperties *)malloc(
			availableExtCount * sizeof(VkExtensionProperties));

		YQ2_COM_CHECK_OOM(extensions, "malloc()",
			availableExtCount * sizeof(VkExtensionProperties))
		if (!extensions)
		{
			/* unaware about YQ2_ATTR_NORETURN_FUNCPTR? */
			return false;
		}

		VK_VERIFY(vkEnumerateDeviceExtensionProperties(*physicalDevice, NULL, &availableExtCount, extensions));

		for (i = 0; i < availableExtCount; ++i)
		{
			vk_extension_available |= strcmp(extensions[i].extensionName, extensionName) == 0;
		}

		free(extensions);
	}

	// lack of extension disqualifies the device
	return vk_extension_available;
}

/* internal helper */
static void
getBestPhysicalDevice(const VkPhysicalDevice *devices, int preferredIdx,
	int count, VkPhysicalDeviceType deviceType)
{
	VkPhysicalDeviceProperties deviceProperties;
	VkPhysicalDeviceFeatures deviceFeatures;
#if defined(__APPLE__)
	MVKPhysicalDeviceMetalFeatures deviceMetalFeatures;
	size_t featuresSize = sizeof(MVKPhysicalDeviceMetalFeatures);
#endif
	uint32_t queueFamilyCount = 0;

	for (int i = 0; i < count; ++i)
	{
		vkGetPhysicalDeviceProperties(devices[i], &deviceProperties);
		vkGetPhysicalDeviceFeatures(devices[i], &deviceFeatures);
#if defined(__APPLE__)
		qvkGetPhysicalDeviceMetalFeaturesMVK(devices[i], &deviceMetalFeatures, &featuresSize);
#endif
		vkGetPhysicalDeviceQueueFamilyProperties(devices[i], &queueFamilyCount, NULL);

		if (queueFamilyCount == 0)
			continue;

		// prefer discrete GPU but if it's the only one available then don't be picky
		// also - if the user specifies a preferred device, select it
		qboolean bestProperties = deviceProperties.deviceType == deviceType;
		if (preferredIdx == i || (bestProperties && preferredIdx < 0) || count == 1)
		{
			VkQueueFamilyProperties *queueFamilies;
			uint32_t formatCount = 0;
			uint32_t presentModesCount = 0;

			// check if requested device extensions are present
			if (!deviceExtensionsSupported(&devices[i], VK_KHR_SWAPCHAIN_EXTENSION_NAME))
			{
				// no required extensions? try next device
				continue;
			}

#if defined(VK_KHR_PORTABILITY_SUBSET_EXTENSION_NAME) && defined(__APPLE__)
			if (!deviceExtensionsSupported(&devices[i], VK_KHR_PORTABILITY_SUBSET_EXTENSION_NAME))
			{
				continue;
			}
#endif

			// if extensions are fine, query surface formats and present modes to see if the device can be used
			VK_VERIFY(vkGetPhysicalDeviceSurfaceFormatsKHR(devices[i], vk_surface,
				&formatCount, NULL));
			VK_VERIFY(vkGetPhysicalDeviceSurfacePresentModesKHR(devices[i], vk_surface,
				&presentModesCount, NULL));

			if (formatCount == 0 || presentModesCount == 0)
			{
				continue;
			}

			int gfxFamily = -1;
			int presentFamily = -1;
			int transferFamily = -1;

			queueFamilies = (VkQueueFamilyProperties *)malloc(
				queueFamilyCount * sizeof(VkQueueFamilyProperties));
			YQ2_COM_CHECK_OOM(queueFamilies, "malloc()",
				queueFamilyCount * sizeof(VkQueueFamilyProperties))
			if (!queueFamilies)
			{
				/* unaware about YQ2_ATTR_NORETURN_FUNCPTR? */
				return;
			}

			vkGetPhysicalDeviceQueueFamilyProperties(devices[i], &queueFamilyCount, queueFamilies);

			/* optech2: which families can present, for the frame generation queues */
			VkBool32 *familyPresents = (VkBool32 *)calloc(queueFamilyCount, sizeof(VkBool32));
			YQ2_COM_CHECK_OOM(familyPresents, "calloc()", queueFamilyCount * sizeof(VkBool32))
			if (!familyPresents)
			{
				free(queueFamilies);
				return;
			}

			// secondary check - device is OK if there's at least on queue with VK_QUEUE_GRAPHICS_BIT set
			for (uint32_t j = 0; j < queueFamilyCount; ++j)
			{
				// check if this queue family has support for presentation
				VkBool32 presentSupported;
				VK_VERIFY(vkGetPhysicalDeviceSurfaceSupportKHR(devices[i], j, vk_surface, &presentSupported));
				familyPresents[j] = presentSupported;

				// good optimization would be to find a queue where presentIdx == gfxQueueIdx for less overhead
				if (presentFamily < 0 && queueFamilies[j].queueCount > 0 && presentSupported)
				{
					presentFamily = j;
				}

				if (gfxFamily < 0 && queueFamilies[j].queueCount > 0 && (queueFamilies[j].queueFlags & VK_QUEUE_GRAPHICS_BIT))
				{
					gfxFamily = j;
				}

				if (transferFamily < 0 && queueFamilies[j].queueCount > 0 && !(queueFamilies[j].queueFlags & VK_QUEUE_GRAPHICS_BIT) && (queueFamilies[j].queueFlags & VK_QUEUE_TRANSFER_BIT))
				{
					transferFamily = j;
				}
			}

			// accept only device that has support for presentation and drawing
			if (presentFamily >= 0 && gfxFamily >= 0)
			{
				if (transferFamily < 0)
				{
					transferFamily = gfxFamily;
				}

				PickFramegenQueues(queueFamilies, familyPresents, queueFamilyCount, gfxFamily, presentFamily,
					transferFamily);
			}

			free(familyPresents);
			free(queueFamilies);

			if (presentFamily >= 0 && gfxFamily >= 0)
			{

				vk_device.presentFamilyIndex = presentFamily;
				vk_device.gfxFamilyIndex = gfxFamily;
				vk_device.transferFamilyIndex = transferFamily;
				vk_device.physical = devices[i];
				vk_device.properties = deviceProperties;
				vk_device.features = deviceFeatures;
#if defined(__APPLE__)
				vk_device.metalFeatures = deviceMetalFeatures;
#endif
				return;
			}
		}
	}
}

/* internal helper */
static qboolean
selectPhysicalDevice(int preferredDeviceIdx)
{
	VkPhysicalDeviceType typePriorities[] = {
		VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU,
		VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU,
		VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU,
		VK_PHYSICAL_DEVICE_TYPE_CPU,
		VK_PHYSICAL_DEVICE_TYPE_OTHER};
	uint32_t physicalDeviceCount = 0;
	int i;

	VK_VERIFY(vkEnumeratePhysicalDevices(vk_instance, &physicalDeviceCount, NULL));

	if (physicalDeviceCount == 0)
	{
		Com_Printf("No Vulkan-capable devices found!\n");
		return false;
	}

	Com_Printf("...found %d Vulkan-capable device(s)\n", physicalDeviceCount);

	VkPhysicalDevice *physicalDevices = (VkPhysicalDevice *)malloc(physicalDeviceCount * sizeof(VkPhysicalDevice));
	VK_VERIFY(vkEnumeratePhysicalDevices(vk_instance, &physicalDeviceCount, physicalDevices));

	for (i = 0; i < sizeof(typePriorities) / sizeof(*typePriorities); i++)
	{
		getBestPhysicalDevice(physicalDevices, preferredDeviceIdx < physicalDeviceCount ? preferredDeviceIdx : -1,
			physicalDeviceCount, typePriorities[i]);
		if (vk_device.physical != VK_NULL_HANDLE)
			break;
	}

	free(physicalDevices);

	if (vk_device.physical == VK_NULL_HANDLE)
	{
		Com_Printf("Could not find a suitable physical device!\n");
		return false;
	}

	if (!vk_device.features.samplerAnisotropy)
	{
		Com_Printf("...anisotropy filtering is unsupported.\n");
	}

	return true;
}

/* internal helper */
/* optech2: the queues our renderer itself takes from a family */
static uint32_t
QueuesTakenFrom(int family, int gfxFamily, int presentFamily, int transferFamily)
{
	uint32_t taken = 0;

	if ((family == gfxFamily) || (family == presentFamily) || (family == transferFamily))
	{
		taken = 1; /* the three share index 0 of their family */
	}

	return taken;
}

/* optech2: AMD's frame generation swapchain wants two queues of its own that
   can present (one presents, one acquires images): a family with two spare
   queues, best one without graphics (they stay out of the drawing's way) */
static void
PickFramegenQueues(const VkQueueFamilyProperties *families, const VkBool32 *presents, uint32_t count, int gfxFamily,
	int presentFamily, int transferFamily)
{
	int pass;

	vk_device.framegenFamilyIndex = -1;
	vk_device.framegenFirstQueue = 0;

	for (pass = 0; pass < 2; pass++)
	{
		for (uint32_t j = 0; j < count; ++j)
		{
			const qboolean graphics = (families[j].queueFlags & VK_QUEUE_GRAPHICS_BIT) != 0;
			const uint32_t taken = QueuesTakenFrom((int)j, gfxFamily, presentFamily, transferFamily);

			if (!presents[j] || ((pass == 0) == graphics) || (families[j].queueCount < taken + 2))
			{
				continue;
			}

			vk_device.framegenFamilyIndex = (int)j;
			vk_device.framegenFirstQueue = taken;
			return;
		}
	}
}

static VkResult
createLogicalDevice()
{
	// at least one queue (graphics and present combined) has to be present
	uint32_t numQueues = 1;
	/* optech2: up to 3 queues from one family (frame generation's two after ours) */
	static const float queuePriority[3] = {1.f, 1.f, 1.f};
	VkDeviceQueueCreateInfo queueCreateInfo[4];
	queueCreateInfo[0].sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
	queueCreateInfo[0].pNext = NULL;
	queueCreateInfo[0].flags = 0;
	queueCreateInfo[0].queueFamilyIndex = vk_device.gfxFamilyIndex;
	queueCreateInfo[0].queueCount = 1;
	queueCreateInfo[0].pQueuePriorities = queuePriority;
	queueCreateInfo[1].sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
	queueCreateInfo[1].pNext = NULL;
	queueCreateInfo[1].flags = 0;
	queueCreateInfo[1].queueFamilyIndex = 0;
	queueCreateInfo[1].queueCount = 1;
	queueCreateInfo[1].pQueuePriorities = queuePriority;
	queueCreateInfo[2].sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
	queueCreateInfo[2].pNext = NULL;
	queueCreateInfo[2].flags = 0;
	queueCreateInfo[2].queueFamilyIndex = 0;
	queueCreateInfo[2].queueCount = 1;
	queueCreateInfo[2].pQueuePriorities = queuePriority;
	queueCreateInfo[3] = queueCreateInfo[2];

	VkPhysicalDeviceFeatures wantedDeviceFeatures = {
		.samplerAnisotropy = vk_device.features.samplerAnisotropy,
		.fillModeNonSolid = vk_device.features.fillModeNonSolid, // for wireframe rendering
		.sampleRateShading = vk_device.features.sampleRateShading, // for sample shading
		.shaderInt16 = vk_device.features.shaderInt16, /* optech2: FSR 3's 16-bit shaders */
	};

	// a graphics and present queue are different - two queues have to be created
	if (vk_device.gfxFamilyIndex != vk_device.presentFamilyIndex)
	{
		queueCreateInfo[numQueues++].queueFamilyIndex = vk_device.presentFamilyIndex;
	}

	// a separate transfer queue exists that's different from present and graphics queue?
	if (vk_device.transferFamilyIndex != vk_device.gfxFamilyIndex && vk_device.transferFamilyIndex != vk_device.presentFamilyIndex)
	{
		queueCreateInfo[numQueues++].queueFamilyIndex = vk_device.transferFamilyIndex;
	}

	/* optech2: frame generation's two queues, after the one we take there (if any) */
	if (vk_device.framegenFamilyIndex >= 0)
	{
		uint32_t q;

		for (q = 0; q < numQueues; q++)
		{
			if (queueCreateInfo[q].queueFamilyIndex == (uint32_t)vk_device.framegenFamilyIndex)
			{
				break;
			}
		}

		if (q == numQueues)
		{
			queueCreateInfo[numQueues].queueFamilyIndex = (uint32_t)vk_device.framegenFamilyIndex;
			queueCreateInfo[numQueues++].queueCount = 0;
		}

		queueCreateInfo[q].queueCount = vk_device.framegenFirstQueue + 2;
	}

	const char *deviceExtensions[5] = {
		/* optech2: room for anti-lag and 16-bit floats */
		VK_KHR_SWAPCHAIN_EXTENSION_NAME,
#if defined(VK_KHR_PORTABILITY_SUBSET_EXTENSION_NAME) && defined(__APPLE__)
		VK_KHR_PORTABILITY_SUBSET_EXTENSION_NAME,
#endif
	};
	uint32_t numExtensions = 1;
	const void *featureChain = NULL;

#if defined(VK_KHR_PORTABILITY_SUBSET_EXTENSION_NAME) && defined(__APPLE__)
	numExtensions++;
#endif

	/* optech2: AMD Anti-Lag 2 where the driver has it (RADV and AMD's own
	   drivers on RDNA cards); the vk_antilag cvar turns it on and off */
	vk_device.antiLag = false;
#ifdef VK_AMD_anti_lag
	static VkPhysicalDeviceAntiLagFeaturesAMD antiLagFeatures = {
		.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ANTI_LAG_FEATURES_AMD};

	if (vkGetPhysicalDeviceFeatures2 && (vk_device.properties.apiVersion >= VK_API_VERSION_1_1) &&
		deviceExtensionsSupported(&vk_device.physical, VK_AMD_ANTI_LAG_EXTENSION_NAME))
	{
		VkPhysicalDeviceFeatures2 features2 = {
			.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2,
			.pNext = &antiLagFeatures};

		antiLagFeatures.pNext = NULL;
		vkGetPhysicalDeviceFeatures2(vk_device.physical, &features2);

		if (antiLagFeatures.antiLag)
		{
			deviceExtensions[numExtensions++] = VK_AMD_ANTI_LAG_EXTENSION_NAME;
			featureChain = &antiLagFeatures;
			vk_device.antiLag = true;
			Com_Printf("...AMD Anti-Lag 2 available (vk_antilag)\n");
		}
	}
#endif

	/* optech2: 16-bit floats in shaders where the GPU has them (FSR 3 picks its
	   faster half precision shaders then) */
	static VkPhysicalDeviceShaderFloat16Int8Features float16Features = {
		.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_FLOAT16_INT8_FEATURES};

	if (vkGetPhysicalDeviceFeatures2 && deviceExtensionsSupported(&vk_device.physical, VK_KHR_SHADER_FLOAT16_INT8_EXTENSION_NAME))
	{
		VkPhysicalDeviceShaderFloat16Int8Features supported = {
			.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_FLOAT16_INT8_FEATURES};
		VkPhysicalDeviceFeatures2 features2 = {
			.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2,
			.pNext = &supported};

		vkGetPhysicalDeviceFeatures2(vk_device.physical, &features2);

		if (supported.shaderFloat16)
		{
			float16Features.shaderFloat16 = VK_TRUE;
			float16Features.pNext = (void *)featureChain;
			featureChain = &float16Features;
			deviceExtensions[numExtensions++] = VK_KHR_SHADER_FLOAT16_INT8_EXTENSION_NAME;
		}
	}

	/* optech2: AMD's frame generation swapchain uses timeline semaphores (core in
	   Vulkan 1.2); without them it isn't offered */
	static VkPhysicalDeviceTimelineSemaphoreFeatures timelineFeatures = {
		.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_TIMELINE_SEMAPHORE_FEATURES};

	if (vk_device.framegenFamilyIndex >= 0)
	{
		VkPhysicalDeviceTimelineSemaphoreFeatures supported = {
			.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_TIMELINE_SEMAPHORE_FEATURES};
		VkPhysicalDeviceFeatures2 features2 = {
			.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2,
			.pNext = &supported};

		if (vkGetPhysicalDeviceFeatures2 && (vk_device.properties.apiVersion >= VK_API_VERSION_1_2))
		{
			vkGetPhysicalDeviceFeatures2(vk_device.physical, &features2);
		}

		if (supported.timelineSemaphore)
		{
			timelineFeatures.timelineSemaphore = VK_TRUE;
			timelineFeatures.pNext = (void *)featureChain;
			featureChain = &timelineFeatures;
		}
		else
		{
			vk_device.framegenFamilyIndex = -1;
		}
	}

	VkDeviceCreateInfo deviceCreateInfo = {
		.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
		.pNext = featureChain,
		.pEnabledFeatures = &wantedDeviceFeatures,
		.ppEnabledExtensionNames = deviceExtensions,
		.enabledExtensionCount = numExtensions,
		.enabledLayerCount = 0,
		.ppEnabledLayerNames = NULL,
		.queueCreateInfoCount = numQueues,
		.pQueueCreateInfos = queueCreateInfo};

	return vkCreateDevice(vk_device.physical, &deviceCreateInfo, NULL, &vk_device.logical);
}

/* internal helper */
static const char *
deviceTypeString(VkPhysicalDeviceType dType)
{
#define DEVTYPESTR(r) \
	case VK_##r:      \
		return "VK_" #r
	switch (dType)
	{
		DEVTYPESTR(PHYSICAL_DEVICE_TYPE_OTHER);
		DEVTYPESTR(PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU);
		DEVTYPESTR(PHYSICAL_DEVICE_TYPE_DISCRETE_GPU);
		DEVTYPESTR(PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU);
		DEVTYPESTR(PHYSICAL_DEVICE_TYPE_CPU);
		default:
			return "<unknown>";
	}
#undef DEVTYPESTR
}

/* internal helper */
static const char *
vendorNameString(uint32_t vendorId)
{
	switch (vendorId)
	{
		/* PCI vendor ID */
		case 0x1002:
			return "AMD";
		case 0x1010:
			return "ImgTec";
		case 0x106B:
			return "Apple";
		case 0x10DE:
			return "NVIDIA";
		case 0x13B5:
			return "ARM";
		case 0x5143:
			return "Qualcomm";
		case 0x8086:
			return "Intel";
		/* Khronos vendor ID */
		case 0x10001:
			return "VIV";
		case 0x10002:
			return "VSI";
		case 0x10003:
			return "KAZAN";
		case 0x10004:
			return "CODEPLAY";
		case 0x10005:
			return "MESA";
		case 0x10006:
			return "POCL";
		default:
			return "unknown";
	}
}

qboolean
QVk_CreateDevice(int preferredDeviceIdx)
{
	if (!selectPhysicalDevice(preferredDeviceIdx))
		return false;

	vk_config.vendor_name = vendorNameString(vk_device.properties.vendorID);
	vk_config.device_type = deviceTypeString(vk_device.properties.deviceType);

	VkResult res = createLogicalDevice();
	if (res != VK_SUCCESS)
	{
		Com_Printf("Could not create Vulkan logical device: %s\n", QVk_GetError(res));
		return false;
	}

	QVk_CreateQueueLock(); /* optech2 */

	vkGetDeviceQueue(vk_device.logical, vk_device.gfxFamilyIndex, 0, &vk_device.gfxQueue);
	vkGetDeviceQueue(vk_device.logical, vk_device.presentFamilyIndex, 0, &vk_device.presentQueue);
	vkGetDeviceQueue(vk_device.logical, vk_device.transferFamilyIndex, 0, &vk_device.transferQueue);
	vk_device.framegenPresentQueue = VK_NULL_HANDLE;
	vk_device.framegenAcquireQueue = VK_NULL_HANDLE;

	if (vk_device.framegenFamilyIndex >= 0)
	{
		vkGetDeviceQueue(vk_device.logical, (uint32_t)vk_device.framegenFamilyIndex, vk_device.framegenFirstQueue,
			&vk_device.framegenPresentQueue);
		vkGetDeviceQueue(vk_device.logical, (uint32_t)vk_device.framegenFamilyIndex,
			vk_device.framegenFirstQueue + 1, &vk_device.framegenAcquireQueue);
		R_Printf(PRINT_ALL, "...frame generation queues: family %d, %u and %u\n", vk_device.framegenFamilyIndex,
			vk_device.framegenFirstQueue, vk_device.framegenFirstQueue + 1);
	}
	else
	{
		R_Printf(PRINT_ALL, "...no spare queues for frame generation\n");
	}

	/* for the video menu */
	ri.Cvar_Set("r_framegen_available", (vk_device.framegenFamilyIndex >= 0) ? "1" : "0");
	vkGetPhysicalDeviceMemoryProperties(vk_device.physical, &vk_device.mem_properties);
	// init our memory management
	vulkan_memory_init();

	return true;
}

// debug label related functions
void
QVk_DebugSetObjectName(uint64_t obj, VkObjectType objType, const char *objName)
{
	if (qvkSetDebugUtilsObjectNameEXT)
	{
		VkDebugUtilsObjectNameInfoEXT oNameInf = {
			.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_OBJECT_NAME_INFO_EXT,
			.pNext = NULL,
			.objectType = objType,
			.objectHandle = obj,
			.pObjectName = objName};

		qvkSetDebugUtilsObjectNameEXT(vk_device.logical, &oNameInf);
	}
}

void
QVk_DebugSetObjectTag(uint64_t obj, VkObjectType objType, uint64_t tagName,
	size_t tagSize, const void *tagData)
{
	if (qvkSetDebugUtilsObjectTagEXT)
	{
		VkDebugUtilsObjectTagInfoEXT oTagInf = {
			.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_OBJECT_TAG_INFO_EXT,
			.pNext = NULL,
			.objectType = objType,
			.objectHandle = obj,
			.tagName = tagName,
			.tagSize = tagSize,
			.pTag = tagData};

		qvkSetDebugUtilsObjectTagEXT(vk_device.logical, &oTagInf);
	}
}

void
QVk_DebugLabelBegin(const VkCommandBuffer *cmdBuffer, const char *labelName, const float r, const float g, const float b)
{
	if (qvkCmdBeginDebugUtilsLabelEXT)
	{
		VkDebugUtilsLabelEXT labelInfo = {
			.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_LABEL_EXT,
			.pNext = NULL,
			.pLabelName = labelName,
			.color = {r, g, b, 1.f}};

		qvkCmdBeginDebugUtilsLabelEXT(*cmdBuffer, &labelInfo);
	}
}

void
QVk_DebugLabelEnd(const VkCommandBuffer *cmdBuffer)
{
	if (qvkCmdEndDebugUtilsLabelEXT)
	{
		qvkCmdEndDebugUtilsLabelEXT(*cmdBuffer);
	}
}

void
QVk_DebugLabelInsert(const VkCommandBuffer *cmdBuffer, const char *labelName, const float r, const float g, const float b)
{
	if (qvkInsertDebugUtilsLabelEXT)
	{
		VkDebugUtilsLabelEXT labelInfo = {
			.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_LABEL_EXT,
			.pNext = NULL,
			.pLabelName = labelName,
			.color = {r, g, b, 1.f}};

		qvkInsertDebugUtilsLabelEXT(*cmdBuffer, &labelInfo);
	}
}
