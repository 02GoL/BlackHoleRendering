#pragma once
#include "../utils/vulkan-headers.h"
#include "../utils/types.h"
#include "../utils/vulk-utils.h"
#include <vector>
#include <stdexcept>
#include <cassert>
#include <iostream>

class VulkSwapchain {
    public:
        VulkSwapchain(VulkContext& ctx, uint32_t width, uint32_t height);
        ~VulkSwapchain();

        VkSwapchainKHR getSwapchain() { return swapchain_; }
        VkImage getSwapchainImage(uint32_t imageIndex) { return swapchainImages_[imageIndex].image; }
        VkImageView getSwapchainImageView(uint32_t imageIndex) { return swapchainImages_[imageIndex].imageView; }
        uint32_t getSwapchainImageCount() { return swapchainImages_.size(); }
        VkSurfaceFormatKHR getSwapchainFormat() { return swapchainSurfaceFormat_; }

    private:
        struct SwapchainImage {
            VkImage image = nullptr;
            VkImageView imageView = nullptr;           
            VkSemaphore renderCompleteSemaphores = nullptr;
        };

        uint32_t imageCount = 0;
        uint32_t width_ = 0;
        uint32_t height_ = 0;

        VulkContext& ctx_;
        VkSwapchainKHR swapchain_ = nullptr;
        VkSurfaceFormatKHR swapchainSurfaceFormat_ = {};

        std::vector<SwapchainImage> swapchainImages_;

        void createSwapchain();
        void createImages();

        void destroySwapChain();
        void destroyImages();

        VkPresentModeKHR choosePresentMode(std::vector<VkPresentModeKHR>& presentModes);
        uint32_t chooseImageCount(VkSurfaceCapabilitiesKHR& capabilities);
        VkSurfaceFormatKHR chooseSwapSurfaceFormat(std::vector<VkSurfaceFormatKHR>& availableFormats);

};