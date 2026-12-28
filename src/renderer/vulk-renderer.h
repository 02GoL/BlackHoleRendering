#pragma once

#include "../utils/vulkan-headers.h"
#include "../utils/types.h"
#include "../utils/vulk-utils.h"
#include "../core/vulk-debug.h"

#include "./vulk-device.h"
#include "./vulk-swapchain.h"
#include "./vulk-shaders.h"

#include <thread>
#include <iostream>
#include <vector>
#include <set>
#include <string.h>
#include <array>
#include <random>
#include <windows.h>
#include <psapi.h>

#ifdef NDEBUG
    constexpr bool enableValidationLayers = false;
#else
    constexpr bool enableValidationLayers = true;
#endif

class VulkRenderer {
    public:
        VulkRenderer(VulkContext& ctx, GLFWwindow* window);

        ~VulkRenderer();

        void transitionImageLayout(
            VulkImage& vulkImage,
            VkCommandBuffer commandBuffer,
            VkImageLayout oldLayout,
            VkImageLayout newLayout,
            VkPipelineStageFlags2 srcStageMask,
            VkPipelineStageFlags2 dstStageMask,
            VkImageAspectFlags aspectMask           
        );

        void copyBufferToImage(
            VulkBuffer& vulkBuffer, 
            VulkImage& vulkImage,
            VkCommandBuffer commandBuffer,
            VkImageLayout oldLayout, 
            VkImageLayout newLayout, 
            VkPipelineStageFlags2 srcStageMask,
            VkPipelineStageFlags2 dstStageMask,
            VkImageAspectFlags aspectMask   
        );

        uint32_t aquireNextImage();

        uint32_t aquireNextFrame() { return frameIndex_; }

        void beginRendering(VkCommandBuffer commandBuffer, uint32_t imageIndex);

        void endRendering(VkCommandBuffer commandBuffer);

        void submitAsync(VkCommandBuffer commandBuffer, uint32_t imageIndex);

        void submitAsync(std::vector<VkCommandBuffer>& commandBuffers, uint32_t imageIndex);

        void submitAsync(VkCommandBuffer* commandBuffers, int commandBufferCount, uint32_t imageIndex);

        void submitSync(VkCommandBuffer commandBuffer);

        void present(uint32_t imageIndex);

        void waitIdle();

        VkImage getDepthImage(uint32_t imageIndex) { return depthImages_[imageIndex].image; }
        
        VkFormat getDepthImageFormat() { return depthImages_.front().format; }

        VkImage getSwapchainImage(uint32_t imageIndex) { return vulkSwapchain_->getSwapchainImage(imageIndex); }

        VkSurfaceFormatKHR getSwapchainFormat() { return vulkSwapchain_->getSwapchainFormat(); }

        uint32_t getSwapchainImageCount() { return vulkSwapchain_->getSwapchainImageCount(); }

        SystemResources getSystemResources();
        
    private:
        int width_ = 0;
        int height_ = 0;
        uint32_t swapchainImageCount_ = 0;
        uint32_t frameIndex_ = 0;

        VulkContext& ctx_;
        GLFWwindow* window_;
        std::unique_ptr<VulkDebug> vulkDebug_ = nullptr;
        std::unique_ptr<VulkDevice> vulkDevice_ = nullptr;
        std::unique_ptr<VulkSwapchain> vulkSwapchain_ = nullptr;

        std::vector<VkSemaphore> imageAvailableSemaphores_;
        std::vector<VkSemaphore> renderFinishedSemaphores_;
        std::vector<VkFence> inFlightFences_;
        std::vector<VkFence> imagesInFlight_;

        bool depthEnabled = true;
        std::vector<VulkImage> depthImages_;
        
        const std::vector<const char*> validationLayers = {
            "VK_LAYER_KHRONOS_validation"
        };
        const std::vector<const char*> deviceExtensions = {
            VK_KHR_SWAPCHAIN_EXTENSION_NAME,
            VK_KHR_DYNAMIC_RENDERING_EXTENSION_NAME,
        };

        void createInstance();

        void createDebug();

        void createSurface();

        void createDevice();

        void createVMA();

        void createSwapchain();

        void recreateSwapchain();

        void createQueue();

        void createDepthImage();

        void destroyInstance();

        void destroyDebug();

        void destroySurface();

        void destroyDevice();
     
        void destroyVMA();

        void destroySwapchain();

        void destroyQueue();

        void destroyDepthImage();

        bool checkValidationLayerSupport();

        std::vector<const char*> getRequiredExtensions();

};