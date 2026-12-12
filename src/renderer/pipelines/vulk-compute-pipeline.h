#pragma once

#include "..\..\utils\vulkan-headers.h"
#include "..\..\utils\vulk-utils.h"
#include "..\..\utils\types.h"
#include "..\vulk-buffer.h"
#include <stdexcept>

class VulkComputePipeline {
    public:
        VulkComputePipeline(VkDevice device) : device_(device) {}
        VulkComputePipeline() = default;

        ~VulkComputePipeline() {}

        VulkPipelineState build() {
            VulkPipelineState pipelineState;
            pipelineState.pipelineLayout = createPipelineLayout();
            pipelineState.pipeline = createPipeline(pipelineState.pipelineLayout);
            return pipelineState;
        }

        void destroy(VulkPipelineState pipelineState) {
            vkDestroyPipelineLayout(device_, pipelineState.pipelineLayout, nullptr);
            vkDestroyPipeline(device_, pipelineState.pipeline, nullptr);
        }

        void addPushConstant(uint32_t pushConstantSize) {
            VkPushConstantRange pushConstantRange = { 
                .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT, 
                .size = pushConstantSize
            };
            pushConstants_.push_back(pushConstantRange);
        }

        void addDescriptorSet(const std::vector<VkDescriptorSetLayout>& descriptorSetLayouts) {
            descriptorSetLayouts_ = descriptorSetLayouts;
        }

        void createShaderStage(VkShaderModule module, const char* name) {
            computeShaderStage_ = {
                .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
                .stage = VK_SHADER_STAGE_COMPUTE_BIT,
                .module = module,
                .pName = name
            };
        }
        
    private:
        VkDevice device_ = nullptr;

        std::vector<VkDescriptorSetLayout> descriptorSetLayouts_;
        std::vector<VkPushConstantRange> pushConstants_;
        VkPipelineShaderStageCreateInfo computeShaderStage_;

        VkPipelineLayout createPipelineLayout() {
            VkPipelineLayoutCreateInfo pipelineLayoutInfo = {
                .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
                .setLayoutCount = static_cast<uint32_t>(descriptorSetLayouts_.size()),
                .pSetLayouts = descriptorSetLayouts_.data(),
                .pushConstantRangeCount = static_cast<uint32_t>(pushConstants_.size()),
                .pPushConstantRanges = pushConstants_.data()
            };

            VkPipelineLayout newPipelineLayout = nullptr;
            if(vkCreatePipelineLayout(device_, &pipelineLayoutInfo, nullptr, &newPipelineLayout) != VK_SUCCESS) {
                throw std::runtime_error("failed to create pipeline layout!");
            }
            return newPipelineLayout;
        }

        VkPipeline createPipeline(VkPipelineLayout pipelineLayout) {
            VkComputePipelineCreateInfo computeCreateInfo = {
                .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
                .flags = 0,
                .stage = computeShaderStage_,
                .layout = pipelineLayout,
                .basePipelineHandle = nullptr,
                .basePipelineIndex = -1,
            };

            VkPipeline newPipeline = nullptr;
            if(vkCreateComputePipelines(device_, NULL, 1, &computeCreateInfo, 
                                        NULL, &newPipeline) != VK_SUCCESS) {
                throw std::runtime_error("failed to create compute pipeline!");
            }
            return newPipeline;
        }


        // void createDescriptorSetLayout() {
        //     // VkDescriptorSetLayoutBinding layoutBinding {
        //     //     .binding = 0,
        //     //     .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
        //     //     .descriptorCount = 1,
        //     //     .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT,
        //     // };

        //     // VkDescriptorSetLayoutCreateInfo layoutInfo {
        //     //     .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        //     //     .bindingCount = 1,
        //     //     .pBindings = &layoutBinding,
        //     // };

        //     // if(vkCreateDescriptorSetLayout(device_, &layoutInfo, nullptr, &descriptorSetLayout_) != VK_SUCCESS) {
        //     //     throw std::runtime_error("Failed to create compute descriptor set layout!");
        //     // }

        //     std::array<VkDescriptorSetLayoutBinding, 3> layoutBindings{};
        //     layoutBindings[0].binding = 0;
        //     layoutBindings[0].descriptorCount = 1;
        //     layoutBindings[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
        //     layoutBindings[0].pImmutableSamplers = nullptr;
        //     layoutBindings[0].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;

        //     layoutBindings[1].binding = 1;
        //     layoutBindings[1].descriptorCount = 1;
        //     layoutBindings[1].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        //     layoutBindings[1].pImmutableSamplers = nullptr;
        //     layoutBindings[1].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;

        //     layoutBindings[2].binding = 2;
        //     layoutBindings[2].descriptorCount = 1;
        //     layoutBindings[2].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        //     layoutBindings[2].pImmutableSamplers = nullptr;
        //     layoutBindings[2].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;

        //     VkDescriptorSetLayoutCreateInfo layoutInfo{};
        //     layoutInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
        //     layoutInfo.bindingCount = 3;
        //     layoutInfo.pBindings = layoutBindings.data();

        //     if (vkCreateDescriptorSetLayout(device_, &layoutInfo, nullptr, &descriptorSetLayout_) != VK_SUCCESS) {
        //         throw std::runtime_error("failed to create compute descriptor set layout!");
        //     }
        // }

        // void createComputeDescriptorSets() {
        //     std::vector<VkDescriptorSetLayout> layouts(MAXFRAMESINFLIGHT_, descriptorSetLayout_);
        //     VkDescriptorSetAllocateInfo allocInfo{};
        //     allocInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
        //     allocInfo.descriptorPool = descriptorPool_;
        //     allocInfo.descriptorSetCount = static_cast<uint32_t>(MAXFRAMESINFLIGHT_);
        //     allocInfo.pSetLayouts = layouts.data();

        //     computeDescriptorSets.resize(MAX_FRAMES_IN_FLIGHT);
        //     if (vkAllocateDescriptorSets(device, &allocInfo, computeDescriptorSets.data()) != VK_SUCCESS) {
        //         throw std::runtime_error("failed to allocate descriptor sets!");
        //     }

        //     for (size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
        //         VkDescriptorBufferInfo uniformBufferInfo{};
        //         uniformBufferInfo.buffer = uniformBuffers[i];
        //         uniformBufferInfo.offset = 0;
        //         uniformBufferInfo.range = sizeof(UniformBufferObject);

        //         std::array<VkWriteDescriptorSet, 3> descriptorWrites{};
        //         descriptorWrites[0].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        //         descriptorWrites[0].dstSet = computeDescriptorSets[i];
        //         descriptorWrites[0].dstBinding = 0;
        //         descriptorWrites[0].dstArrayElement = 0;
        //         descriptorWrites[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
        //         descriptorWrites[0].descriptorCount = 1;
        //         descriptorWrites[0].pBufferInfo = &uniformBufferInfo;

        //         VkDescriptorBufferInfo storageBufferInfoLastFrame{};
        //         storageBufferInfoLastFrame.buffer = shaderStorageBuffers[(i - 1) % MAX_FRAMES_IN_FLIGHT];
        //         storageBufferInfoLastFrame.offset = 0;
        //         storageBufferInfoLastFrame.range = sizeof(Particle) * PARTICLE_COUNT;

        //         descriptorWrites[1].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        //         descriptorWrites[1].dstSet = computeDescriptorSets[i];
        //         descriptorWrites[1].dstBinding = 1;
        //         descriptorWrites[1].dstArrayElement = 0;
        //         descriptorWrites[1].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        //         descriptorWrites[1].descriptorCount = 1;
        //         descriptorWrites[1].pBufferInfo = &storageBufferInfoLastFrame;

        //         VkDescriptorBufferInfo storageBufferInfoCurrentFrame{};
        //         storageBufferInfoCurrentFrame.buffer = shaderStorageBuffers[i];
        //         storageBufferInfoCurrentFrame.offset = 0;
        //         storageBufferInfoCurrentFrame.range = sizeof(Particle) * PARTICLE_COUNT;

        //         descriptorWrites[2].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        //         descriptorWrites[2].dstSet = computeDescriptorSets[i];
        //         descriptorWrites[2].dstBinding = 2;
        //         descriptorWrites[2].dstArrayElement = 0;
        //         descriptorWrites[2].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        //         descriptorWrites[2].descriptorCount = 1;
        //         descriptorWrites[2].pBufferInfo = &storageBufferInfoCurrentFrame;

        //         vkUpdateDescriptorSets(device, 3, descriptorWrites.data(), 0, nullptr);
        //     }
        // }

        // void createDescriptors(std::vector<VulkBuffer> sBuffers) {
        //     // 1. Layout
        //     VkDescriptorSetLayoutBinding layoutBindings[2]{};
        
        //     layoutBindings[0].binding = 0;
        //     layoutBindings[0].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        //     layoutBindings[0].descriptorCount = 1;
        //     layoutBindings[0].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;

        //     layoutBindings[1].binding = 1;
        //     layoutBindings[1].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        //     layoutBindings[1].descriptorCount = 1;
        //     layoutBindings[1].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;

        //     VkDescriptorSetLayoutCreateInfo layoutInfo{};
        //     layoutInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
        //     layoutInfo.bindingCount = 2;
        //     layoutInfo.pBindings = layoutBindings;

        //     vkCreateDescriptorSetLayout(device_, &layoutInfo, nullptr, &descriptorSetLayout_);

        //     // 2. Pool
        //     VkDescriptorPoolSize poolSize{};
        //     poolSize.type = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        //     poolSize.descriptorCount = 2;

        //     VkDescriptorPoolCreateInfo poolInfo{};
        //     poolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
        //     poolInfo.poolSizeCount = 1;
        //     poolInfo.pPoolSizes = &poolSize;
        //     poolInfo.maxSets = 1;

        //     vkCreateDescriptorPool(device_, &poolInfo, nullptr, &descriptorPool_);

        //     // 3. Allocate Set
        //     VkDescriptorSetAllocateInfo allocInfo{};
        //     allocInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
        //     allocInfo.descriptorPool = descriptorPool_;
        //     allocInfo.descriptorSetCount = 1;
        //     allocInfo.pSetLayouts = &descriptorSetLayout_;

        //     vkAllocateDescriptorSets(device_, &allocInfo, &descriptorSet_);

        //     // 4. Update Set with Buffer


        //     VkWriteDescriptorSet descriptorWrites[2]{};

        //     descriptorWrites[0].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        //     descriptorWrites[0].dstSet = descriptorSet_;
        //     descriptorWrites[0].dstBinding = 0; // Binding 0
        //     descriptorWrites[0].dstArrayElement = 0;
        //     descriptorWrites[0].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        //     descriptorWrites[0].descriptorCount = 1;
        //     descriptorWrites[0].pBufferInfo = &sBuffers[0].descriptor;

        //     descriptorWrites[1].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        //     descriptorWrites[1].dstSet = descriptorSet_;
        //     descriptorWrites[1].dstBinding = 1; // Binding 1
        //     descriptorWrites[1].dstArrayElement = 0;
        //     descriptorWrites[1].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        //     descriptorWrites[1].descriptorCount = 1;
        //     descriptorWrites[1].pBufferInfo = &sBuffers[1].descriptor;

        //     vkUpdateDescriptorSets(device_, 2, descriptorWrites, 0, nullptr);
        // }

        

};