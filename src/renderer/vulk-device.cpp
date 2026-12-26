#include "./vulk-device.h"

VulkDevice::VulkDevice(VulkContext& ctx) {
    uint32_t deviceCount = 0;
    VkResult res = vkEnumeratePhysicalDevices(ctx.instance, &deviceCount, nullptr);
    chk(res, "vkEnumeratePhysicalDevices");

    if(deviceCount == 0) {
        throw std::runtime_error("failed to find GPUs with Vulkan support!");
    }


    std::vector<VkPhysicalDevice> devices(deviceCount);
    physicalDevicesInfo.resize(deviceCount);

    res = vkEnumeratePhysicalDevices(ctx.instance, &deviceCount, devices.data());
    chk(res, "vkEnumeratePhysicalDevices (2)");
    
    for(uint32_t i = 0; i < deviceCount; i++) {
        VkPhysicalDevice physicalDevice = devices[i];
        physicalDevicesInfo[i].physicalDevice = physicalDevice;

        physicalDevicesInfo[i].devProperties.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2;

        vkGetPhysicalDeviceProperties2(physicalDevice, &physicalDevicesInfo[i].devProperties);
        std::cout << "Available device: " << physicalDevicesInfo[i].devProperties.properties.deviceName << "\n";

        getDeviceQueueFamilyProperties(physicalDevicesInfo[i], ctx.surface);
        getDeviceSwapchainSupportInfo(physicalDevicesInfo[i], ctx.surface);
    }
}

VulkDevice::~VulkDevice() {}

uint32_t VulkDevice::selectDevice(VkQueueFlags requiredQueueType, bool supportsPresent) {
    for(uint32_t  i = 0; i < physicalDevicesInfo.size(); i++) {
        for(uint32_t  j = 0; j < physicalDevicesInfo[i].queueFamilyProps.size(); j++) {
            VkQueueFamilyProperties& queueFamilyProp = physicalDevicesInfo[i].queueFamilyProps[j].queueFamilyProperties;
            bool supportsQueueRequirments = (queueFamilyProp.queueFlags & requiredQueueType) == requiredQueueType;
            bool supportsPresentRequirments = (bool)physicalDevicesInfo[i].queueSupportsPresent[j] == VK_TRUE;
            if(supportsQueueRequirments && (supportsPresentRequirments == supportsPresent)) {
                physicalDeviceIndex = i;
                std::cout << "Seleceted device: " << physicalDevicesInfo[i].devProperties.properties.deviceName << "\n";
                return j;
            }
        }
    }
    
    throw std::runtime_error("failed to select physical device with required flags");
}

VulkDeviceInfo VulkDevice::getDevice() {
    if(physicalDeviceIndex < 0) {
        throw std::runtime_error("failed to select physical device with required flags");
    }
    return physicalDevicesInfo[physicalDeviceIndex];
}
        
void VulkDevice::getDeviceQueueFamilyProperties(VulkDeviceInfo& vulkPhysicalDeviceInfo, VkSurfaceKHR& surface) {
    uint32_t queueFamilyCount = 0;
    vkGetPhysicalDeviceQueueFamilyProperties2(vulkPhysicalDeviceInfo.physicalDevice, &queueFamilyCount, nullptr);

    vulkPhysicalDeviceInfo.queueFamilyProps.resize(queueFamilyCount);
    vulkPhysicalDeviceInfo.queueSupportsPresent.resize(queueFamilyCount);

    for(VkQueueFamilyProperties2& props : vulkPhysicalDeviceInfo.queueFamilyProps) {
        props.sType = VK_STRUCTURE_TYPE_QUEUE_FAMILY_PROPERTIES_2;
    }

    vkGetPhysicalDeviceQueueFamilyProperties2(vulkPhysicalDeviceInfo.physicalDevice, 
        &queueFamilyCount, vulkPhysicalDeviceInfo.queueFamilyProps.data());
    
    for(uint32_t i = 0; i < queueFamilyCount; i++) {
        VkBool32 presentSupport = false;
        
        VkResult res = vkGetPhysicalDeviceSurfaceSupportKHR(
            vulkPhysicalDeviceInfo.physicalDevice, i, surface, &presentSupport);  
        chk(res, "vkGetPhysicalDeviceSurfaceSupportKHR");

        vulkPhysicalDeviceInfo.queueSupportsPresent[i] = presentSupport;
    }
}

void VulkDevice::getDeviceSwapchainSupportInfo(VulkDeviceInfo& vulkPhysicalDeviceInfo, VkSurfaceKHR& surface) {
    VkResult res = vkGetPhysicalDeviceSurfaceCapabilitiesKHR(
        vulkPhysicalDeviceInfo.physicalDevice, surface, &vulkPhysicalDeviceInfo.swapchainDetails.capabilities);
    chk(res, "vkGetPhysicalDeviceSurfaceCapabilitiesKHR");

    uint32_t presentModeCount = 0;
    vkGetPhysicalDeviceSurfacePresentModesKHR(vulkPhysicalDeviceInfo.physicalDevice, 
        surface, &presentModeCount, nullptr);

    if(presentModeCount <= 0) { return; } // should throw error or terminate

    vulkPhysicalDeviceInfo.swapchainDetails.presentModes.resize(presentModeCount);
    res = vkGetPhysicalDeviceSurfacePresentModesKHR(vulkPhysicalDeviceInfo.physicalDevice, 
        surface, &presentModeCount, vulkPhysicalDeviceInfo.swapchainDetails.presentModes.data());
    chk(res, "vkGetPhysicalDeviceSurfacePresentModesKHR");

    uint32_t formatCount = 0;
    res = vkGetPhysicalDeviceSurfaceFormatsKHR(vulkPhysicalDeviceInfo.physicalDevice, 
        surface, &formatCount, nullptr);
    chk(res, "vkGetPhysicalDeviceSurfaceFormatsKHR");

    if(formatCount <= 0) { return; } // should throw error or terminate
    
    vulkPhysicalDeviceInfo.swapchainDetails.surfaceFormats.resize(formatCount);
    res = vkGetPhysicalDeviceSurfaceFormatsKHR(vulkPhysicalDeviceInfo.physicalDevice, 
        surface, &formatCount, vulkPhysicalDeviceInfo.swapchainDetails.surfaceFormats.data());
    chk(res, "vkGetPhysicalDeviceSurfaceFormatsKHR (2)");
}