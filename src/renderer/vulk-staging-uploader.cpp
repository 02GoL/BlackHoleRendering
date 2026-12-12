#include "vulk-staging-uploader.h"

VulkStagingUploader::VulkStagingUploader(VkDevice device, QueueFamilyIndices queueIndices) : 
    device_(device), queueIndices_(queueIndices) {}
VulkStagingUploader::~VulkStagingUploader() {}

VkCommandBuffer VulkStagingUploader::beginSingleTimeCommand(
        VkCommandPool immCmdPool, 
        VkCommandBuffer immCmdBuf, 
        VkDevice device) {
    VkCommandBufferAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    allocInfo.commandPool = immCmdPool;
    allocInfo.commandBufferCount = 1;

    vkAllocateCommandBuffers(device, &allocInfo, &immCmdBuf);

    VkCommandBufferBeginInfo beginInfo{
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
        .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT
    };

    if(vkBeginCommandBuffer(immCmdBuf, &beginInfo) != VK_SUCCESS) {
        throw std::runtime_error("failed to begin recording command buffer!");
    }

    return immCmdBuf;
}

void VulkStagingUploader::endSingleTimeCommand(VkCommandPool immCmdPool, VkCommandBuffer immCmdBuf) {
    vkEndCommandBuffer(immCmdBuf);
    
    VkFenceCreateInfo fenceOneTimeCI{
        .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO
    };
    VkFence fenceOneTime;
    vkCreateFence(device_, &fenceOneTimeCI, nullptr, &fenceOneTime);

    VkCommandBufferSubmitInfo cbOneTimeSubmitInfo{
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO,
        .commandBuffer = immCmdBuf
    };
    VkSubmitInfo2 oneTimeSI{
        .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2,
        .commandBufferInfoCount = 1,
        .pCommandBufferInfos = &cbOneTimeSubmitInfo
    };

    vkQueueSubmit2(queueIndices_.graphicsQueue, 1, &oneTimeSI, fenceOneTime);
    vkWaitForFences(device_, 1, &fenceOneTime, VK_TRUE, UINT64_MAX);

    vkDestroyFence(device_, fenceOneTime, nullptr);
    vkFreeCommandBuffers(device_, immCmdPool, 1, &immCmdBuf);
}

void VulkStagingUploader::cmdBeginRecording(VkCommandBuffer cmdBuf) {
    VkCommandBufferBeginInfo cbBI {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
        .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT
    };
    vkResetCommandBuffer(cmdBuf, 0);
    if(vkBeginCommandBuffer(cmdBuf, &cbBI) != VK_SUCCESS) {
        throw std::runtime_error("failed to begin recording command buffer!");
    }
}

void VulkStagingUploader::cmdEndRecording(VkCommandBuffer cmdBuf) {
    vkEndCommandBuffer(cmdBuf);
}

void VulkStagingUploader::cmdSubmitBarrier(VkCommandBuffer cmdBuf, std::vector<VkImageMemoryBarrier2> barriers) {
    VkDependencyInfo barrierDependencyInfo {
        .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
        .imageMemoryBarrierCount = uint32_t(barriers.size()),
        .pImageMemoryBarriers = barriers.data()
    };
    vkCmdPipelineBarrier2(cmdBuf, &barrierDependencyInfo);
}

void VulkStagingUploader::cmdSubmitBarrier(VkCommandBuffer cmdBuf, VkImageMemoryBarrier2 barriers) {
    VkDependencyInfo barrierDependencyInfo {
        .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
        .imageMemoryBarrierCount = 1,
        .pImageMemoryBarriers = &barriers
    };
    vkCmdPipelineBarrier2(cmdBuf, &barrierDependencyInfo);
}

void VulkStagingUploader::transitionImageLayout(
        VkCommandBuffer cmdBuf, 
        VkImage& image, 
        VkImageLayout oldLayout, 
        VkImageLayout newLayout) {
    VkImageMemoryBarrier2 barrierTexImage {
        .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
        .srcStageMask = VK_PIPELINE_STAGE_2_NONE,
        .srcAccessMask = VK_ACCESS_2_NONE,
        .dstStageMask = VK_PIPELINE_STAGE_2_TRANSFER_BIT,
        .dstAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT,
        .oldLayout = oldLayout,
        .newLayout = newLayout,
        .image = image,
        .subresourceRange = { 
            .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, 
            .levelCount = 1, 
            .layerCount = 1 
        }
    };

    if(oldLayout == VK_IMAGE_LAYOUT_UNDEFINED && newLayout == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL) {
        barrierTexImage.srcAccessMask = 0;
        barrierTexImage.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    } else if(oldLayout == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL && newLayout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) {
        barrierTexImage.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        barrierTexImage.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
    } else {
        throw std::invalid_argument("unsupported layout transition!");
    }

    cmdSubmitBarrier(cmdBuf, barrierTexImage);
}

void VulkStagingUploader::transitionBufferToImage(
        VkCommandBuffer cmdBuf, 
        VulkBuffer& vulkBuffer, 
        VulkImage& vulkImage) {
    VkBufferImageCopy copy {};
    copy.imageSubresource = {
        .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
        .layerCount = 1
    };
    copy.imageExtent = {
        static_cast<uint32_t>(vulkImage.extent.width),
        static_cast<uint32_t>(vulkImage.extent.height),
        1
    };
    vkCmdCopyBufferToImage(cmdBuf, vulkBuffer.buffer, vulkImage.image, 
        VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy);

    VkImageMemoryBarrier2 toSample{
        .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
        .srcStageMask = VK_PIPELINE_STAGE_2_TRANSFER_BIT,
        .srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT,
        .dstStageMask = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
        .dstAccessMask = VK_ACCESS_2_SHADER_SAMPLED_READ_BIT,
        .oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
        .newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .image = vulkImage.image,
        .subresourceRange = {
            .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
            .levelCount = 1,
            .layerCount = 1
        }
    };
    cmdSubmitBarrier(cmdBuf, toSample);

    vulkImage.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
}