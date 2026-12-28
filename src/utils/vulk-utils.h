#pragma once
#include "vulkan-headers.h"
#include "../utils/types.h"
#include "../utils/vulk-utils.h"

#include <vector>
#include <stdexcept>
#include <fstream>
#include <iostream>

std::vector<char> readFile(const std::string& filename);

void chk(VkResult err);

void chk(VkResult result, const std::string& message);

bool hasStencilComponent(VkFormat Format);

namespace VulkCommandUtils {
	void beginCommandBuffer(VkCommandBuffer commandBuffer, VkCommandBufferUsageFlags flags);
	void endCommandBuffer(VkCommandBuffer commandBuffer);

	void submitMemoryBarrier(
		VkCommandBuffer commandBuffer, 
		VkImage image,
		VkImageLayout oldLayout,
		VkImageLayout newLayout,
		VkPipelineStageFlags2 srcStageMask,
		VkPipelineStageFlags2 dstStageMask,
		VkImageAspectFlags aspectMask
	);
};

namespace VulkResourceUtils {
	VkSampler createSampler(
		VkDevice device,
		VkFilter magFilter,
		VkFilter minFilter,
		VkSamplerAddressMode addressMode, 
		VkSamplerMipmapMode mipmapMode, 
		uint32_t mipLevels
	);

	VulkImage createVulkImage(
		VkDevice device,
		VmaAllocator vmaAllocator,
		uint32_t width, 
		uint32_t height, 
		VkFormat format,
		VkImageUsageFlags usage,
		uint32_t mipLevels = 1, 
		uint32_t arrayLayers = 1,
		VmaMemoryUsage vmaUsage = VMA_MEMORY_USAGE_AUTO,
		VkImageViewType viewType = VK_IMAGE_VIEW_TYPE_2D,
		VkImageAspectFlags aspectMask = VK_IMAGE_ASPECT_COLOR_BIT
	);

	VulkTexture createVulkTexture(
		VkDevice device,
		VmaAllocator vmaAllocator,
		uint32_t width, 
		uint32_t height, 
		VkFormat format, 
		VkImageUsageFlags usage, 
		uint32_t mipLevels = 1, 
		uint32_t arrayLayers = 1, 
		VmaMemoryUsage vmaUsage = VMA_MEMORY_USAGE_AUTO,
		VkImageViewType viewType = VK_IMAGE_VIEW_TYPE_2D,
		VkImageAspectFlags aspectMask  = VK_IMAGE_ASPECT_COLOR_BIT
	);

	VulkBuffer createVulkBuffer(
		VkDevice device,
		VmaAllocator vmaAllocator,
		uint32_t allocSize, 
		VkBufferUsageFlags usage, 
		VmaMemoryUsage memoryUsage
	);

	void destroySampler(VkSampler& sampler, VkDevice device);

	void destroyVulkTexture(VulkTexture& vulkTexture, VkDevice device,  VmaAllocator vmaAllocator);

	void destroyVulkImage(VulkImage& vulkImage, VkDevice device, VmaAllocator vmaAllocator);

	void destroyVulkBuffer(VulkBuffer& vulkBuffer, VmaAllocator vmaAllocator);

	void bindData(VulkBuffer& vulkBuffer, void* data, VkDeviceSize size, VkDeviceSize offset=0);

};