#include "vulk-command-buffer.h"

VulkCommandBuffer::VulkCommandBuffer(
    VkDevice device, 
    QueueFamilyIndices queueIndices, 
    uint32_t maxPoolCount) : 
    device_(device), queueIndices_(queueIndices), maxPoolCount_(maxPoolCount) {
    command_.resize(maxPoolCount_);
    VkCommandPoolCreateInfo commandPoolInfo{
        .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
        .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,
        .queueFamilyIndex = queueIndices_.graphicsFamily
    };

    VkCommandBufferAllocateInfo allocInfo = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
        .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
        .commandBufferCount = MAXFRAMESINFLIGHT_,
    };

    for(uint16_t i = 0; i < MAXFRAMESINFLIGHT_; i++) {
        if(vkCreateCommandPool(device_, &commandPoolInfo, nullptr, &command_[i].commandPool) != VK_SUCCESS) {
            throw std::runtime_error("failed to create command pool");
        }

        allocInfo.commandPool = command_[i].commandPool;
        
        if(vkAllocateCommandBuffers(device_, &allocInfo, &command_[i].commandBuffer) != VK_SUCCESS) {
            throw std::runtime_error("failed to allocate command buffers");
        }
    }

    // creation for immediate command pool and buffer

    if(vkCreateCommandPool(device_, &commandPoolInfo, nullptr, &immCommand_.commandPool) != VK_SUCCESS) {
        throw std::runtime_error("failed to create command pool");
    }

    allocInfo.commandPool = immCommand_.commandPool;
    
    if(vkAllocateCommandBuffers(device_, &allocInfo, &immCommand_.commandBuffer) != VK_SUCCESS) {
        throw std::runtime_error("failed to allocate command buffers");
    }          
}

VulkCommandBuffer::~VulkCommandBuffer() {
    for(CommandPool commandPool : command_) {
        vkDestroyCommandPool(device_, commandPool.commandPool, nullptr);
    }
    vkDestroyCommandPool(device_, immCommand_.commandPool, nullptr);
}