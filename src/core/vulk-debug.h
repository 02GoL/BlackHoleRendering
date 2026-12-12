#pragma once
#include "..\utils\vulkan-headers.h"
#include "..\utils\types.h"
#include <stdexcept>
#include <iostream>

class VulkDebug {
    public:
        VulkDebug(VulkContext& ctx);
        ~VulkDebug();

        void populateDebugMessengerCreateInfo(VkDebugUtilsMessengerCreateInfoEXT& createInfo);
        static VkResult setDebugObjectName(VkDevice logicalDevice, VkObjectType type, uint64_t handle, const char* name);

    private:
        VulkContext& ctx_;

        VkResult createDebugUtilsMessengerEXT(
            VkInstance instance, 
            const VkDebugUtilsMessengerCreateInfoEXT* pCreateInfo, 
            const VkAllocationCallbacks* pAllocator, 
            VkDebugUtilsMessengerEXT* pDebugMessenger
        );
        void destroyDebugUtilsMessengerEXT(
            VkInstance instance, 
            VkDebugUtilsMessengerEXT debugMessenger, 
            const VkAllocationCallbacks* pAllocator
        );
        static VKAPI_ATTR VkBool32 VKAPI_CALL debugCallback(
            VkDebugUtilsMessageSeverityFlagBitsEXT messageSeverity,
            VkDebugUtilsMessageTypeFlagsEXT messageType,
            const VkDebugUtilsMessengerCallbackDataEXT* pCallbackData,
            void* pUserData
        );

};