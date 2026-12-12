#include "vulk-resource-allocator.h"

VulkResourceAllocator::VulkResourceAllocator(VulkContext& ctx) : ctx_(ctx) {
    VmaAllocatorCreateInfo vmaAllocInfo {
        .flags = VMA_ALLOCATOR_CREATE_BUFFER_DEVICE_ADDRESS_BIT,
        .physicalDevice = ctx_.physicalDevice,
        .device = ctx_.device,
        .instance = ctx_.instance,
    };
    VmaVulkanFunctions vmaFuncInfo {};
    vmaImportVulkanFunctionsFromVolk(&vmaAllocInfo, &vmaFuncInfo);

    vmaAllocInfo.pVulkanFunctions = &vmaFuncInfo;

    if(vmaCreateAllocator(&vmaAllocInfo, &ctx_.vmaAllocator) != VK_SUCCESS) {
        throw std::runtime_error("failed to initialize vma");
    }
}

VulkResourceAllocator::~VulkResourceAllocator() {
    vmaDestroyAllocator(ctx_.vmaAllocator);
};

VulkImage VulkResourceAllocator::createImage(
        uint32_t width, 
        uint32_t height, 
        VkFormat format,
        VkImageUsageFlags usage,
        uint32_t mipLevels, 
        uint32_t arrayLayers,
        VmaMemoryUsage vmaUsage,
        VkImageViewType viewType) {

    VulkImage newImage;
    newImage.extent = { width, height, 1 };
    newImage.format = format;
    newImage.mipLevels = mipLevels;
    newImage.arrayLayers = arrayLayers;

    VkImageCreateInfo imageInfo {
        .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
        .imageType = VK_IMAGE_TYPE_2D,
        .format = newImage.format,
        .extent = { width, height, 1 },
        .mipLevels = newImage.mipLevels,
        .arrayLayers = newImage.arrayLayers,
        .samples = VK_SAMPLE_COUNT_1_BIT,
        .tiling = VK_IMAGE_TILING_OPTIMAL,
        .usage = usage,
        .initialLayout = newImage.imageLayout,
    };

    if(viewType == VK_IMAGE_VIEW_TYPE_CUBE ||
        viewType == VK_IMAGE_VIEW_TYPE_CUBE_ARRAY) {
        if(arrayLayers < 6 || arrayLayers % 6 != 0) {
            throw std::runtime_error(
                "Cubemap array layers must be a multiple of 6"
            );
        }
        imageInfo.flags |= VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT;
    }


    VmaAllocationCreateInfo vmaAllocInfo {
        .flags = VMA_ALLOCATION_CREATE_DEDICATED_MEMORY_BIT,
        .usage = vmaUsage
    };

    if(vmaCreateImage(ctx_.vmaAllocator, &imageInfo, &vmaAllocInfo, &newImage.image, 
                        &newImage.vmaAllocation, nullptr) != VK_SUCCESS) {
        std::runtime_error("failed to allocate depth image");
    }

    VkImageAspectFlags aspect = VK_IMAGE_ASPECT_COLOR_BIT;

    if(format == VK_FORMAT_D32_SFLOAT || format == VK_FORMAT_D16_UNORM ||
        format == VK_FORMAT_X8_D24_UNORM_PACK32) {
        aspect = VK_IMAGE_ASPECT_DEPTH_BIT;
    } else if (format == VK_FORMAT_D24_UNORM_S8_UINT || format == VK_FORMAT_D32_SFLOAT_S8_UINT || 
        format == VK_FORMAT_D16_UNORM_S8_UINT) {
        aspect = VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT;
    }

    VkImageViewCreateInfo imageViewInfo = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
        .image = newImage.image,
        .viewType = viewType,
        .format = newImage.format,
        .subresourceRange = {
            .aspectMask = aspect,
            .baseMipLevel = 0,
            .levelCount = newImage.mipLevels,
            .baseArrayLayer = 0,
            .layerCount = newImage.arrayLayers
        } 
    };

    if(vkCreateImageView(ctx_.device, &imageViewInfo, nullptr, 
                            &newImage.imageView) != VK_SUCCESS) {
        throw std::runtime_error("failed to create image views");
    }
    return newImage;
}

VulkTexture VulkResourceAllocator::createTextrue(
        uint32_t width, 
        uint32_t height, 
        VkFormat format, 
        VkImageUsageFlags usage, 
        uint32_t mipLevels, 
        uint32_t arrayLayers, 
        VkImageViewType viewType) {

    VulkTexture newTexture;
    newTexture.usageFlags = usage;

    newTexture.vulkImage = createImage(width, height, format, usage, mipLevels, 
        arrayLayers, VMA_MEMORY_USAGE_AUTO, viewType);
    
    newTexture.descriptorInfo.imageView = newTexture.vulkImage.imageView;
    newTexture.descriptorInfo.imageLayout = newTexture.vulkImage.imageLayout; 
    newTexture.descriptorInfo.sampler = nullptr;

    return newTexture;
}

VkSampler VulkResourceAllocator::createSampler(
        VkFilter filter, 
        VkSamplerAddressMode addressMode, 
        VkSamplerMipmapMode mipmapMode, 
        float maxLod) {
    VkSamplerCreateInfo samplerInfo {
        .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
        .magFilter = filter,
        .minFilter = filter,
        .mipmapMode = mipmapMode,
        .addressModeU = addressMode,
        .addressModeV = addressMode,
        .addressModeW = addressMode,
        .mipLodBias = 0.0f,
        .anisotropyEnable = VK_FALSE,
        .maxAnisotropy = 1.0f,
        .compareEnable = VK_FALSE,
        .compareOp = VK_COMPARE_OP_ALWAYS,
        .minLod = 0.0f,
        .maxLod = maxLod,
        .borderColor = VK_BORDER_COLOR_INT_OPAQUE_BLACK,
        .unnormalizedCoordinates = VK_FALSE,
    };

    VkSampler sampler = VK_NULL_HANDLE;

    if (vkCreateSampler(
        ctx_.device,
        &samplerInfo,
        nullptr,
        &sampler
    ) != VK_SUCCESS) {
        throw std::runtime_error(
            "Failed to create texture sampler"
        );
    }

    return sampler;
}

VulkBuffer VulkResourceAllocator::createBuffer(
        uint32_t allocSize, 
        VkBufferUsageFlags usage, 
        VmaMemoryUsage memoryUsage) {
    VulkBuffer newBuffer;
    newBuffer.size = allocSize;
    newBuffer.usageFlags = usage;

    VkBufferCreateInfo bufferInfo {
        .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
        .size = allocSize,
        .usage = usage,
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE
    };

    if(usage & VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT) {
        bufferInfo.usage |= VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;
    }

    VmaAllocationCreateInfo vmaAllocInfo {
        .flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_HOST_ACCESS_ALLOW_TRANSFER_INSTEAD_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT,
        .usage = memoryUsage
    };

    if(vmaCreateBuffer(ctx_.vmaAllocator, &bufferInfo, &vmaAllocInfo, &newBuffer.buffer, 
                        &newBuffer.allocation, &newBuffer.allocationInfo)!= VK_SUCCESS) {
        throw std::runtime_error("failed to create buffer!");
    }

    newBuffer.descriptor.buffer = newBuffer.buffer;
    newBuffer.descriptor.offset = 0;
    newBuffer.descriptor.range = allocSize;

    if (usage & VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT) {
        VkBufferDeviceAddressInfo deviceAddressInfo { 
            .sType = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO,
            .buffer = newBuffer.buffer
        };
        newBuffer.deviceAddress = vkGetBufferDeviceAddress(ctx_.device, &deviceAddressInfo);
    }

    return newBuffer;
}

void VulkResourceAllocator::destroyImage(VulkImage& vulkImage) {
    vkDestroyImageView(ctx_.device, vulkImage.imageView, nullptr);
    vmaDestroyImage(ctx_.vmaAllocator, vulkImage.image, vulkImage.vmaAllocation);
    vulkImage.imageView = nullptr;
    vulkImage = {};
}

void VulkResourceAllocator::destroyTexture(VulkTexture& vulkTexture) {
    destroyImage(vulkTexture.vulkImage);
    destroySampler(vulkTexture.sampler);
    vulkTexture = {};
}

void VulkResourceAllocator::destroySampler(VkSampler& sampler) {
    vkDestroySampler(ctx_.device, sampler, nullptr);
    sampler = VK_NULL_HANDLE;
}

void VulkResourceAllocator::destroyBuffer(VulkBuffer& buffer) {
    vmaDestroyBuffer(ctx_.vmaAllocator, buffer.buffer, buffer.allocation);
    buffer = {};
}