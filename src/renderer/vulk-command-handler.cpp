#include "./vulk-command-handler.h"

VulkCommandHandler::VulkCommandHandler(
    VkDevice& device, 
    uint32_t graphicsFamily, 
    uint32_t maxPoolCount) : 
    device_(device), 
    maxPoolCount_(maxPoolCount) 
{
    vulkCommands_.resize(maxPoolCount_);
}

VulkCommandHandler::~VulkCommandHandler() {
    for(VulkCommand& vulkCommand : vulkCommands_) {
        vkDestroyCommandPool(device_, vulkCommand.commandPool, nullptr);
    }
    vkDestroyCommandPool(device_, immVulkCommand_.commandPool, nullptr);
}

void VulkCommandHandler::createCommandPool(VkCommandPool& commandPool, uint32_t graphicsFamily) {
    VkCommandPoolCreateInfo commandPoolInfo{
        .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
        .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,
        .queueFamilyIndex = graphicsFamily
    };

    VkResult res = vkCreateCommandPool(device_, &commandPoolInfo, nullptr, &commandPool);
    chk(res, "vkCreateCommandPool");
}

void VulkCommandHandler::allocateCommandBuffers(VulkCommand& vulkCommand, uint32_t bufferCount) {
    vulkCommand.commandBuffer.resize(bufferCount);
    createCommandBuffer(vulkCommand.commandBuffer.data(), vulkCommand.commandPool, bufferCount);
}

void VulkCommandHandler::createCommandBuffer(
    VkCommandBuffer* commandBuffers, 
    VkCommandPool& commandPool, 
    uint32_t bufferCount
) {
    VkCommandBufferAllocateInfo allocInfo = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
        .commandPool = commandPool,
        .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
        .commandBufferCount = bufferCount,
    };
    VkResult res = vkAllocateCommandBuffers(device_, &allocInfo, commandBuffers);
    chk(res, "vkAllocateCommandBuffers");
}