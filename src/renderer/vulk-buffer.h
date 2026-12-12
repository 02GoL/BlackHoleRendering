#pragma once
#include "..\utils\vulkan-headers.h"
#include "..\utils\types.h"
#include <cstring>

struct VulkBuffer {
    VkBuffer buffer = nullptr;
    VmaAllocation allocation = nullptr;
    VmaAllocationInfo allocationInfo;
    VkDescriptorBufferInfo descriptor;
    VkDeviceAddress deviceAddress = 0;
    VkDeviceSize size = 0;
    VkBufferUsageFlags usageFlags = 0;

    void bindData(void* data, VkDeviceSize size, VkDeviceSize offset=0) {
        if(!data) { return; }
        memcpy(((char*)allocationInfo.pMappedData) + offset, data, size);
    }
};
