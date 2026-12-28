#include "vulk-descriptor-allocator.h"

VulkDescriptorBuilder::VulkDescriptorBuilder(VkDevice device) : device_(device) {}

VulkDescriptorBuilder::~VulkDescriptorBuilder() {}

VulkDescriptor VulkDescriptorBuilder::build() { 
    VulkDescriptor newDescriptor;
    createDescriptorLayout(newDescriptor);
    createDescriptorPool(newDescriptor);
    allocateSet(newDescriptor);
    return newDescriptor;
}

void VulkDescriptorBuilder::destroy(VulkDescriptor& descriptor) {
    vkDestroyDescriptorPool(device_, descriptor.descriptorPool, nullptr);
    vkDestroyDescriptorSetLayout(device_, descriptor.descriptorSetLayout, nullptr);
}

void VulkDescriptorBuilder::addBinding(
        uint32_t binding, 
        VkDescriptorType type, 
        VkShaderStageFlags stageFlags, 
        uint32_t descriptorCount) {
    VkDescriptorSetLayoutBinding layoutBinding {
        .binding = binding,
        .descriptorType = type,
        .descriptorCount = descriptorCount,
        .stageFlags = stageFlags,
    };
    bindings.push_back(layoutBinding);
    poolSizes[type] += descriptorCount;
}

void VulkDescriptorBuilder::clearDescriptor() {
    bindings.clear();
    poolSizes.clear();
}

void VulkDescriptorBuilder::writeBuffer(
        VulkDescriptor descriptor, 
        uint32_t binding, 
        VkBuffer buffer, 
        VkDeviceSize size, 
        VkDeviceSize offset) {
    VkDescriptorBufferInfo bufferInfo {
        .buffer = buffer,
        .offset = offset,
        .range = size,
    };

    VkWriteDescriptorSet descriptorWrite {
        .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
        .dstSet = descriptor.descriptorSet,
        .dstBinding = binding,
        .dstArrayElement = 0,
        .descriptorCount = 1,
        .descriptorType = getBindingType(binding),
        .pBufferInfo = &bufferInfo,
    };

    vkUpdateDescriptorSets(device_, 1, &descriptorWrite, 0, nullptr);
}

void VulkDescriptorBuilder::writeImage(
        VulkDescriptor descriptor, 
        uint32_t binding, 
        VkImageView imageView, 
        VkSampler sampler, 
        VkImageLayout imageLayout) {
    VkDescriptorImageInfo imageInfo {
        .sampler = sampler,
        .imageView = imageView,
        .imageLayout = imageLayout,
    };

    VkWriteDescriptorSet descriptorWrite {
        .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
        .dstSet = descriptor.descriptorSet,
        .dstBinding = binding,
        .dstArrayElement = 0,
        .descriptorCount = 1,
        .descriptorType = getBindingType(binding),
        .pImageInfo = &imageInfo,
    };

    vkUpdateDescriptorSets(device_, 1, &descriptorWrite, 0, nullptr);
}

void VulkDescriptorBuilder::writeSampler(VulkDescriptor descriptor, uint32_t binding,VkSampler sampler) {
    VkDescriptorImageInfo imageInfo{};
    imageInfo.sampler = sampler;

    VkWriteDescriptorSet writeInfo{};

    writeInfo.sType =
        VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;

    writeInfo.dstSet = descriptor.descriptorSet;
    writeInfo.dstBinding = binding;
    writeInfo.dstArrayElement = 0;
    writeInfo.descriptorCount = 1;

    writeInfo.descriptorType =
        VK_DESCRIPTOR_TYPE_SAMPLER;

    writeInfo.pImageInfo = &imageInfo;

    vkUpdateDescriptorSets(device_, 1, &writeInfo, 0, nullptr);
}

VkDescriptorType VulkDescriptorBuilder::getBindingType(uint32_t binding) {
    for (const auto& b : bindings) {
        if (b.binding == binding) return b.descriptorType;
    }
    throw std::runtime_error("Binding not found in descriptor set layout");
}

void VulkDescriptorBuilder::createDescriptorLayout(VulkDescriptor& descriptor) {
    VkDescriptorSetLayoutCreateInfo layoutInfo {};
    layoutInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    layoutInfo.bindingCount = static_cast<uint32_t>(bindings.size());;
    layoutInfo.pBindings = bindings.data();

    if(vkCreateDescriptorSetLayout(device_, &layoutInfo, nullptr, &descriptor.descriptorSetLayout) != VK_SUCCESS) {
        throw std::runtime_error("Failed to create descriptor set layout");
    }        
}

void VulkDescriptorBuilder::createDescriptorPool(VulkDescriptor& descriptor) {
    std::vector<VkDescriptorPoolSize> poolSizeInfos;
    for (const auto& [type, count] : poolSizes) {
        poolSizeInfos.push_back({type, count});
    }
    
    VkDescriptorPoolCreateInfo poolInfo {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
        .maxSets = 1,
        .poolSizeCount = static_cast<uint32_t>(poolSizeInfos.size()),
        .pPoolSizes = poolSizeInfos.data(),
    };

    if(vkCreateDescriptorPool(device_, &poolInfo, nullptr, &descriptor.descriptorPool) != VK_SUCCESS) {
        throw std::runtime_error("Failed to create descriptor pool");
    }
}

void VulkDescriptorBuilder::allocateSet(VulkDescriptor& descriptor) {
    VkDescriptorSetAllocateInfo allocInfo {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
        .descriptorPool = descriptor.descriptorPool,
        .descriptorSetCount = 1,
        .pSetLayouts = &descriptor.descriptorSetLayout,
    };

    if(vkAllocateDescriptorSets(device_, &allocInfo, &descriptor.descriptorSet) != VK_SUCCESS) {
        throw std::runtime_error("Failed to allocate descriptor set");
    }
}