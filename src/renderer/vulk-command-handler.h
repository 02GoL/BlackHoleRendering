#pragma once
#include "..\utils\vulkan-headers.h"
#include "..\utils\types.h"
#include "../utils/vulk-utils.h"
#include <array>
#include <stdexcept>

struct VulkCommand {
    VkCommandPool commandPool = nullptr;
    std::vector<VkCommandBuffer> commandBuffer;
};

class VulkCommandHandler {
    public:
        VulkCommandHandler(VkDevice& device, uint32_t graphicsFamily, uint32_t maxPoolCount);
        ~VulkCommandHandler();

        std::vector<VulkCommand>& getVulkCommands() { return vulkCommands_; }
        VulkCommand& getImmVulkCommand() { return immVulkCommand_; }

        void createCommandPool(VkCommandPool& commandPool, uint32_t graphicsFamily);
        void allocateCommandBuffers(VulkCommand& vulkCommand, uint32_t bufferCount);
        void createCommandBuffer(VkCommandBuffer* commandBuffersm, VkCommandPool& commandPool, uint32_t bufferCount);

    private:
        VkDevice device_;
        uint32_t maxPoolCount_ = 0;
        std::vector<VulkCommand> vulkCommands_;
        VulkCommand immVulkCommand_;

};