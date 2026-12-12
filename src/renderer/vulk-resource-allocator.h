#pragma once
#include "..\utils\vulkan-headers.h"
#include "..\utils\types.h"
#include "vulk-buffer.h"
#include "vulk-texture.h"
#include <stdexcept>

class VulkResourceAllocator {
    public:
        VulkResourceAllocator(VulkContext& ctx);
        ~VulkResourceAllocator();

        VulkImage createImage(
            uint32_t width, 
            uint32_t height, 
            VkFormat format,
            VkImageUsageFlags usage,
            uint32_t mipLevels = 1, 
            uint32_t arrayLayers = 1,
            VmaMemoryUsage vmaUsage = VMA_MEMORY_USAGE_AUTO,
            VkImageViewType viewType = VK_IMAGE_VIEW_TYPE_2D
        );

        VulkTexture createTextrue(
            uint32_t width, 
            uint32_t height, 
            VkFormat format, 
            VkImageUsageFlags usage, 
            uint32_t mipLevels = 1, 
            uint32_t arrayLayers = 1, 
            VkImageViewType viewType = VK_IMAGE_VIEW_TYPE_2D
        );

        VkSampler createSampler(
            VkFilter filter = VK_FILTER_LINEAR, 
            VkSamplerAddressMode addressMode = VK_SAMPLER_ADDRESS_MODE_REPEAT, 
            VkSamplerMipmapMode mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR, 
            float maxLod = 0.0f
        );
        
        VulkBuffer createBuffer(uint32_t allocSize, VkBufferUsageFlags usage, 
                                VmaMemoryUsage memoryUsage);


        void destroyTexture(VulkTexture& vulkTexture);
        void destroyImage(VulkImage& vulkImage);
        void destroySampler(VkSampler& sampler);
        void destroyBuffer(VulkBuffer& buffer);

    private:
        VulkContext& ctx_;

};