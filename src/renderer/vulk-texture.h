#pragma once
#include "..\utils\vulkan-headers.h"
#include "..\utils\types.h"

struct VulkImage {
    VkImage image = nullptr;
    VkImageView imageView = nullptr;
    VkExtent3D extent = { 0, 0, 0 };
    VmaAllocation vmaAllocation = nullptr;
    
    VkFormat format = VK_FORMAT_UNDEFINED;
    VkImageLayout imageLayout = VK_IMAGE_LAYOUT_UNDEFINED;

    uint32_t mipLevels = 1;
    uint32_t arrayLayers = 1;
    VkImageViewType imageViewType = VK_IMAGE_VIEW_TYPE_2D;
};

struct VulkTexture {
    VulkImage vulkImage;
    VkSampler sampler = nullptr;

    VkDescriptorImageInfo descriptorInfo;

    VkImageUsageFlags usageFlags = 0;
};