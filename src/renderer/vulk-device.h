#pragma once

#include "../utils/vulkan-headers.h"
#include "../utils/types.h"
#include "../utils/vulk-utils.h"
#include <vector>
#include <stdexcept>
#include <cassert>
#include <iostream>
#include <set>

class VulkDevice {
    public:
        VulkDevice(VulkContext& ctx);
        
        ~VulkDevice();
        
        uint32_t selectDevice(VkQueueFlags requiredQueueType, bool supportsPresent);

        VulkDeviceInfo getDevice();
        
    private:
        std::vector<VulkDeviceInfo> physicalDevicesInfo;
        int physicalDeviceIndex = -1;

        void getDeviceQueueFamilyProperties(VulkDeviceInfo& vulkPhysicalDeviceInfo, VkSurfaceKHR& surface);

        void getDeviceSwapchainSupportInfo(VulkDeviceInfo& vulkPhysicalDeviceInfo, VkSurfaceKHR& surface);

};