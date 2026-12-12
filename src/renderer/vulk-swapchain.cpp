#include "vulk-swapchain.h"

VulkSwapchain::VulkSwapchain(VulkContext& ctx, uint32_t width, uint32_t height) 
    : ctx_(ctx), width_(width), height_(height) {
    createSwapchain();
    createImages();
    createDepthImage();
}
VulkSwapchain::~VulkSwapchain() {
    destroyDepthImage();
    destroyImages();
    destroySwapChain();
}


void VulkSwapchain::createSwapchain() {
    VkSurfaceCapabilitiesKHR surfaceCaps;
    vkGetPhysicalDeviceSurfaceCapabilitiesKHR(ctx_.physicalDevice, ctx_.surface, &surfaceCaps);

    VkExtent2D swapchainExtent { surfaceCaps.currentExtent };
    if(surfaceCaps.currentExtent.width == 0xFFFFFFFF) {
        swapchainExtent = { 
            .width = static_cast<uint32_t>(width_), 
            .height = static_cast<uint32_t>(height_)
        };
    }

    VkSwapchainCreateInfoKHR swapchainCreateInfo = {
        .sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
        .surface = ctx_.surface,
        .minImageCount = surfaceCaps.minImageCount,
        .imageFormat = imageFormat_,
        .imageColorSpace = VK_COLORSPACE_SRGB_NONLINEAR_KHR, 
        .imageExtent = swapchainExtent,
        .imageArrayLayers = 1,
        .imageUsage = (VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | 
                                        VK_IMAGE_USAGE_TRANSFER_DST_BIT),
        .preTransform = VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR,
        .compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
        .presentMode = VK_PRESENT_MODE_FIFO_KHR
    };

    if(vkCreateSwapchainKHR(ctx_.device, &swapchainCreateInfo, nullptr, &swapchain_) != VK_SUCCESS) {
        throw std::runtime_error("failed to create swap chain!");
    }
}


void VulkSwapchain::createImages() {
    uint32_t imageCount = 0;
    vkGetSwapchainImagesKHR(ctx_.device, swapchain_, &imageCount, nullptr);
    if(imageCount > MAXSWAPCHAINIMAGES) imageCount = MAXSWAPCHAINIMAGES;
    images_.resize(imageCount);

    VkImage images[imageCount];
    vkGetSwapchainImagesKHR(ctx_.device, swapchain_, &imageCount, images);

    VkImageViewCreateInfo imageViewCreateInfo = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
        .viewType = VK_IMAGE_VIEW_TYPE_2D,
        .format = imageFormat_,
        .components = {
            .r = VK_COMPONENT_SWIZZLE_IDENTITY,
            .g = VK_COMPONENT_SWIZZLE_IDENTITY,
            .b = VK_COMPONENT_SWIZZLE_IDENTITY,
            .a = VK_COMPONENT_SWIZZLE_IDENTITY,
        },
        .subresourceRange = { 
            .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
            .baseMipLevel = 0,
            .levelCount = 1,
            .baseArrayLayer = 0,
            .layerCount = 1
        }
    };

    VkSemaphoreCreateInfo semaphoreInfo = { 
        .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO 
    };

    for(uint32_t i = 0; i < imageCount; i++) {
        images_[i] = {
            .image = images[i]
        };

        imageViewCreateInfo.image = images_[i].image;
        
        if(vkCreateImageView(ctx_.device, &imageViewCreateInfo, nullptr, 
            &images_[i].imageView) != VK_SUCCESS) {
            throw std::runtime_error("failed to create image views");
        }
        if(vkCreateSemaphore(ctx_.device, &semaphoreInfo, nullptr, 
            &images_[i].renderCompleteSemaphores) != VK_SUCCESS) {
            throw std::runtime_error("failed to create render complete semaphores");
        }
    }  
}



void VulkSwapchain::createDepthImage() {
    std::vector<VkFormat> depthFormatList{ VK_FORMAT_D32_SFLOAT_S8_UINT, VK_FORMAT_D24_UNORM_S8_UINT };
    for (VkFormat& format : depthFormatList) {
        VkFormatProperties2 formatProperties { 
            .sType = VK_STRUCTURE_TYPE_FORMAT_PROPERTIES_2 
        };
        vkGetPhysicalDeviceFormatProperties2(ctx_.physicalDevice, format, &formatProperties);
        if(formatProperties.formatProperties.optimalTilingFeatures & VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT) {
            depthFormat_ = format;
            break;
        }
    }

    VkImageCreateInfo depthCreateInfo {
        .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
        .imageType = VK_IMAGE_TYPE_2D,
        .format = depthFormat_,
        .extent = { 
            .width = static_cast<uint32_t>(width_), 
            .height = static_cast<uint32_t>(height_), 
            .depth = 1 
        },
        .mipLevels = 1,
        .arrayLayers = 1,
        .samples = VK_SAMPLE_COUNT_1_BIT,
        .tiling = VK_IMAGE_TILING_OPTIMAL,
        .usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
        .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
    };

    VmaAllocationCreateInfo allocInfo {
        .flags = VMA_ALLOCATION_CREATE_DEDICATED_MEMORY_BIT,
        .usage = VMA_MEMORY_USAGE_AUTO
    };
    
    if(vmaCreateImage(ctx_.vmaAllocator, &depthCreateInfo, &allocInfo, &depthImage_.image, 
                        &depthImage_.vmaAllocation, nullptr) != VK_SUCCESS) {
        std::runtime_error("failed to allocate depth image");
    }

    VkImageViewCreateInfo depthImageViewInfo = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
        .image = depthImage_.image,
        .viewType = VK_IMAGE_VIEW_TYPE_2D,
        .format = depthFormat_,
        .subresourceRange = { 
            .aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT, 
            .levelCount = 1,
            .layerCount = 1
        }
    };

    if(vkCreateImageView(ctx_.device, &depthImageViewInfo, nullptr, &depthImage_.imageView) != VK_SUCCESS) {
        throw std::runtime_error("failed to create image views");
    }
}

void VulkSwapchain::destroySwapChain() {
    vkDestroySwapchainKHR(ctx_.device, swapchain_, nullptr);
}

void VulkSwapchain::destroyImages() {
    for(Image image : images_) {
        vkDestroyImageView(ctx_.device, image.imageView, nullptr);
        image.imageView = nullptr;
        vkDestroySemaphore(ctx_.device, image.renderCompleteSemaphores, nullptr);
    }
}

void VulkSwapchain::destroyDepthImage() {
    vkDestroyImageView(ctx_.device, depthImage_.imageView, nullptr);
    vmaDestroyImage(ctx_.vmaAllocator, depthImage_.image, depthImage_.vmaAllocation);
    depthImage_.imageView = nullptr;
}