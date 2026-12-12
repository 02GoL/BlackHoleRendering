#pragma once
#include "..\utils\vulkan-headers.h"
#include "..\utils\vulk-utils.h"
#include <memory>
#include <unordered_map>
#include <vector>

struct VulkDescriptor {
    VkDescriptorPool descriptorPool = nullptr;
    VkDescriptorSetLayout descriptorSetLayout = nullptr;
    VkDescriptorSet descriptorSet = nullptr;
};

class VulkDescriptorBuilder {
    public:
        VulkDescriptorBuilder(VkDevice device);
        ~VulkDescriptorBuilder();

        VulkDescriptor build();
        void destroy(VulkDescriptor& descriptor);
        void addBinding(
            uint32_t binding, 
            VkDescriptorType type, 
            VkShaderStageFlags stageFlags, 
            uint32_t descriptorCount = 1
        );
        void clearDescriptor();

        void writeBuffer(        
            VulkDescriptor descriptor, 
            uint32_t binding, 
            VkBuffer buffer, 
            VkDeviceSize size, 
            VkDeviceSize offset = 0
        );

        void writeImage(        
            VulkDescriptor descriptor, 
            uint32_t binding, 
            VkImageView imageView, 
            VkSampler sampler, 
            VkImageLayout imageLayout = VK_IMAGE_LAYOUT_GENERAL
        );

        void writeSampler(VulkDescriptor descriptor, uint32_t binding,VkSampler sampler);

    private:
        VkDevice device_ = nullptr;

        std::vector<VkDescriptorSetLayoutBinding> bindings;
        std::unordered_map<VkDescriptorType, uint32_t> poolSizes;

        VkDescriptorType getBindingType(uint32_t binding);

        void createDescriptorLayout(VulkDescriptor& descriptor);
        void createDescriptorPool(VulkDescriptor& descriptor);
        void allocateSet(VulkDescriptor& descriptor);

};