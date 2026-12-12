#pragma once
#include "..\utils\vulkan-headers.h"
#include "..\utils\types.h"
#include "vulk-buffer.h"
#include "vulk-texture.h"
#include <stdexcept>

class VulkStagingUploader {
    public:
        VulkStagingUploader(VkDevice device, QueueFamilyIndices queueIndices);
        ~VulkStagingUploader();

        VkCommandBuffer beginSingleTimeCommand(
            VkCommandPool immCmdPool, 
            VkCommandBuffer immCmdBuf,
            VkDevice device
        );
        void endSingleTimeCommand(VkCommandPool immCmdPool, VkCommandBuffer immCmdBuf);
        void cmdBeginRecording(VkCommandBuffer cmdBuf);
        void cmdEndRecording(VkCommandBuffer cmdBuf);

        void cmdSubmitBarrier(VkCommandBuffer cmdBuf, std::vector<VkImageMemoryBarrier2> barriers);
        void cmdSubmitBarrier(VkCommandBuffer cmdBuf, VkImageMemoryBarrier2 barriers);

        void transitionImageLayout(
            VkCommandBuffer cmdBuf, 
            VkImage& image, 
            VkImageLayout oldLayout, 
            VkImageLayout newLayout
        );
        void transitionBufferToImage(
            VkCommandBuffer cmdBuf, 
            VulkBuffer& vulkBuffer, 
            VulkImage& vulkImage
        );

    private:
        VkDevice device_;
        QueueFamilyIndices queueIndices_;


};