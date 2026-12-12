#pragma once
#include "..\utils\vulkan-headers.h"
#include "..\utils\types.h"
#include <vector>
#include <stdexcept>
#include <cassert>
#include <iostream>

class VulkSwapchain {
    public:
        VulkSwapchain(VulkContext& ctx, uint32_t width, uint32_t height);
        ~VulkSwapchain();

        VkResult aquireNextImage(VkSemaphore imageAquiredSemahpore, uint32_t& imageIndex) {
            return vkAcquireNextImageKHR(ctx_.device, swapchain_, UINT64_MAX, 
                                         imageAquiredSemahpore, VK_NULL_HANDLE, &imageIndex);
        }

        VkImage getImage(uint16_t index) { return images_[index].image; }
        VkImageView getImageView(uint16_t index) { return images_[index].imageView; }
        VkFormat getImageFormat() { return imageFormat_; }
        VkSemaphore getAquireSemaphore(uint16_t index) { 
            return images_[index].renderCompleteSemaphores;
        }
       
        VkImage getDepthImage() { return depthImage_.image; }
        VkImageView getDepthImageView() { return depthImage_.imageView; }
        VkFormat getDepthImageFormat() { return depthFormat_; }

        VkSwapchainKHR getSwapChain() { return swapchain_; }

    private:
        struct Image {
            VkImage image = nullptr;
            VkImageView imageView = nullptr;           
            VkSemaphore renderCompleteSemaphores = nullptr;
        };

        struct DepthImage {
            VkImage image = nullptr;
            VkImageView imageView = nullptr;        
            VkFormat depthFormat = VK_FORMAT_UNDEFINED;
            VmaAllocation vmaAllocation;
        };

        uint32_t MAXSWAPCHAINIMAGES = 16;
        uint32_t width_ = 0;
        uint32_t height_ = 0;

        VulkContext& ctx_;
        VkSwapchainKHR swapchain_ = nullptr;

        std::vector<Image> images_;
        DepthImage depthImage_;

        VkFormat imageFormat_ = { VK_FORMAT_B8G8R8A8_SRGB };
        VkFormat depthFormat_ = { VK_FORMAT_UNDEFINED };


        void createSwapchain();
        void createImages();
        void createDepthImage();

        void destroySwapChain();
        void destroyImages();
        void destroyDepthImage();


};