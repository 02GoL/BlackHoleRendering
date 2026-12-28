#include "vulk-swapchain.h"

VulkSwapchain::VulkSwapchain(VulkContext& ctx, uint32_t width, uint32_t height) 
    : ctx_(ctx), width_(width), height_(height) {
    createSwapchain();
    createImages();
}

VulkSwapchain::~VulkSwapchain() {
    destroyImages();
    vkDestroySwapchainKHR(ctx_.device, swapchain_, NULL);
}

void VulkSwapchain::createSwapchain() {
    VkSurfaceCapabilitiesKHR surfaceCaps;
    VkResult res = vkGetPhysicalDeviceSurfaceCapabilitiesKHR(
        ctx_.physicalDeviceInfo.physicalDevice, ctx_.surface, &surfaceCaps);
    chk(res, "vkGetPhysicalDeviceSurfaceCapabilitiesKHR");
    
    ctx_.physicalDeviceInfo.swapchainDetails.capabilities = surfaceCaps;
    VkPresentModeKHR presentMode = choosePresentMode(
        ctx_.physicalDeviceInfo.swapchainDetails.presentModes);
    imageCount = chooseImageCount(surfaceCaps);
    swapchainSurfaceFormat_ = chooseSwapSurfaceFormat(
        ctx_.physicalDeviceInfo.swapchainDetails.surfaceFormats);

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
        .minImageCount = imageCount,
        .imageFormat = swapchainSurfaceFormat_.format,
        .imageColorSpace = swapchainSurfaceFormat_.colorSpace, 
        .imageExtent = swapchainExtent,
        .imageArrayLayers = 1,
        .imageUsage = (VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT),
        .imageSharingMode = VK_SHARING_MODE_EXCLUSIVE,
        .queueFamilyIndexCount = 1,
        .pQueueFamilyIndices = &ctx_.queueIndices.graphicsFamily,
        .preTransform = surfaceCaps.currentTransform,
        .compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
        .presentMode = presentMode,
        .clipped = VK_TRUE
    };

    res = vkCreateSwapchainKHR(ctx_.device, &swapchainCreateInfo, nullptr, &swapchain_);
    chk(res, "Create Vulkan Swapchain");
}


void VulkSwapchain::createImages() {
    uint32_t swapchainImageCount = 0;
    VkResult res = vkGetSwapchainImagesKHR(ctx_.device, swapchain_, &swapchainImageCount, nullptr);
    chk(res, "vkGetSwapchainImagesKHR");

    if(imageCount < swapchainImageCount) { 
        throw std::runtime_error("Insufficient number of swapchain images created");
    }

    swapchainImages_.resize(swapchainImageCount);
    std::vector<VkImage> images(swapchainImageCount);

    res = vkGetSwapchainImagesKHR(ctx_.device, swapchain_, &swapchainImageCount, images.data());
    chk(res, "vkGetSwapchainImagesKHR (2)");

    VkImageViewCreateInfo imageViewCreateInfo = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
        .viewType = VK_IMAGE_VIEW_TYPE_2D,
        .format = swapchainSurfaceFormat_.format,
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

    for(uint32_t i = 0; i < swapchainImageCount; i++) {
        swapchainImages_[i] = {
            .image = images[i]
        };

        imageViewCreateInfo.image = swapchainImages_[i].image;
        
        if(vkCreateImageView(ctx_.device, &imageViewCreateInfo, nullptr, 
            &swapchainImages_[i].imageView) != VK_SUCCESS) {
            throw std::runtime_error("failed to create image views");
        }
        if(vkCreateSemaphore(ctx_.device, &semaphoreInfo, nullptr, 
            &swapchainImages_[i].renderCompleteSemaphores) != VK_SUCCESS) {
            throw std::runtime_error("failed to create render complete semaphores");
        }
    }  
}


// void VulkSwapchain::createDepthImage() {
//     std::vector<VkFormat> depthFormatList{ VK_FORMAT_D32_SFLOAT_S8_UINT, VK_FORMAT_D24_UNORM_S8_UINT };
//     for (VkFormat& format : depthFormatList) {
//         VkFormatProperties2 formatProperties { 
//             .sType = VK_STRUCTURE_TYPE_FORMAT_PROPERTIES_2 
//         };
//         vkGetPhysicalDeviceFormatProperties2(ctx_.physicalDeviceInfo.physicalDevice, format, &formatProperties);
//         if(formatProperties.formatProperties.optimalTilingFeatures & VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT) {
//             depthFormat_ = format;
//             break;
//         }
//     }

//     VkImageCreateInfo depthCreateInfo {
//         .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
//         .imageType = VK_IMAGE_TYPE_2D,
//         .format = depthFormat_,
//         .extent = { 
//             .width = static_cast<uint32_t>(width_), 
//             .height = static_cast<uint32_t>(height_), 
//             .depth = 1 
//         },
//         .mipLevels = 1,
//         .arrayLayers = 1,
//         .samples = VK_SAMPLE_COUNT_1_BIT,
//         .tiling = VK_IMAGE_TILING_OPTIMAL,
//         .usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
//         .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
//     };

//     VmaAllocationCreateInfo allocInfo {
//         .flags = VMA_ALLOCATION_CREATE_DEDICATED_MEMORY_BIT,
//         .usage = VMA_MEMORY_USAGE_AUTO
//     };
    
//     if(vmaCreateImage(ctx_.vmaAllocator, &depthCreateInfo, &allocInfo, &depthImage_.image, 
//                         &depthImage_.vmaAllocation, nullptr) != VK_SUCCESS) {
//         std::runtime_error("failed to allocate depth image");
//     }

//     VkImageViewCreateInfo depthImageViewInfo = {
//         .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
//         .image = depthImage_.image,
//         .viewType = VK_IMAGE_VIEW_TYPE_2D,
//         .format = depthFormat_,
//         .subresourceRange = { 
//             .aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT, 
//             .levelCount = 1,
//             .layerCount = 1
//         }
//     };

//     if(vkCreateImageView(ctx_.device, &depthImageViewInfo, nullptr, &depthImage_.imageView) != VK_SUCCESS) {
//         throw std::runtime_error("failed to create image views");
//     }
// }

void VulkSwapchain::destroySwapChain() {
    vkDestroySwapchainKHR(ctx_.device, swapchain_, nullptr);
}

void VulkSwapchain::destroyImages() {
    for(SwapchainImage image : swapchainImages_) {
        vkDestroyImageView(ctx_.device, image.imageView, nullptr);
        image.imageView = nullptr;
        vkDestroySemaphore(ctx_.device, image.renderCompleteSemaphores, nullptr);
    }
}

// void VulkSwapchain::destroyDepthImage() {
//     vkDestroyImageView(ctx_.device, depthImage_.imageView, nullptr);
//     vmaDestroyImage(ctx_.vmaAllocator, depthImage_.image, depthImage_.vmaAllocation);
//     depthImage_.imageView = nullptr;
// }

VkPresentModeKHR VulkSwapchain::choosePresentMode(std::vector<VkPresentModeKHR>& presentModes) {
    for (int i = 0; i < presentModes.size(); i++) {
		if(presentModes[i] == VK_PRESENT_MODE_MAILBOX_KHR) {
			return presentModes[i];
		}
	}

	return VK_PRESENT_MODE_FIFO_KHR;
}

uint32_t VulkSwapchain::chooseImageCount(VkSurfaceCapabilitiesKHR& capabilities) {
    if(capabilities.minImageCount > MAXFRAMESINFLIGHT_) {
        throw std::runtime_error(
            "Surface requires more swapchain images than the fixed count");
    }
    if(capabilities.maxImageCount > 0 && MAXFRAMESINFLIGHT_ > capabilities.maxImageCount) {
        throw std::runtime_error(
            "Surface does not support the fixed swapchain image count");
    }

    return MAXFRAMESINFLIGHT_;
}

VkSurfaceFormatKHR VulkSwapchain::chooseSwapSurfaceFormat(std::vector<VkSurfaceFormatKHR>& availableFormats) {
    if(availableFormats.size() <= 0) {
        throw std::runtime_error("failed to find sufficient swapchain surface format from physical device required flags");
    }
    for(VkSurfaceFormatKHR& format : availableFormats) {
        if(format.format == VK_FORMAT_B8G8R8A8_SRGB &&
            format.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
            return format;
        }
    }

    return availableFormats.front();
}