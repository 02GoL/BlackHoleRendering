#pragma once
#include "..\utils\vulkan-headers.h"
#include "..\utils\types.h"
#include <array>
#include <stdexcept>

class VulkCommandBuffer {
    public:
        VulkCommandBuffer(VkDevice device, QueueFamilyIndices queueIndices, uint32_t maxPoolCount);
        ~VulkCommandBuffer();

        VkCommandBuffer aquireCommandBuffer(uint16_t index) { return command_[index].commandBuffer; }
        VkCommandPool aquireCommandPool(uint16_t index) { return command_[index].commandPool; }
        VkSemaphore aquireCommandSemaphore(uint16_t index) { return command_[index].imageAvailableSemaphore; }

        VkCommandBuffer aquireImmCommandBuffer() { return immCommand_.commandBuffer; }
        VkCommandPool aquireImmCommandPool() { return immCommand_.commandPool; }

    private:
        struct CommandPool {
            VkCommandPool commandPool = nullptr;
            VkCommandBuffer commandBuffer = nullptr;
            VkSemaphore imageAvailableSemaphore = nullptr; 
        };

        VkDevice device_;
        QueueFamilyIndices queueIndices_;

        uint32_t maxPoolCount_ = 0;
        std::vector<CommandPool> command_;
        CommandPool immCommand_;

};