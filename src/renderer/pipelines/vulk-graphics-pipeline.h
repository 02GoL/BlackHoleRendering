#pragma once

#include "..\..\utils\vulkan-headers.h"
#include "..\..\utils\vulk-utils.h"
#include <vector>
#include <stdexcept>

class VulkGraphicsPipeline {
    public:
        VulkGraphicsPipeline(VkDevice device) : device_(device) { clearStates(); }
        ~VulkGraphicsPipeline() {}

        VulkPipelineState buildPipeline() {
            VulkPipelineState pipelineState;
            pipelineState.pipelineLayout = createPipelineLayout();
            pipelineState.pipeline = createPipeline(pipelineState.pipelineLayout);
            clearStates();
            return pipelineState;
        }

        void destroyPipeline(VulkPipelineState pipelineState) {
            vkDestroyPipelineLayout(device_, pipelineState.pipelineLayout, nullptr);
            vkDestroyPipeline(device_, pipelineState.pipeline, nullptr);
        }

        void addPushConstant(uint32_t pushConstantSize, VkShaderStageFlags stageFlags = VK_SHADER_STAGE_VERTEX_BIT) {
            VkPushConstantRange pushConstantRange = { 
                .stageFlags = stageFlags, 
                .size = pushConstantSize
            };
            pushConstants_.push_back(pushConstantRange);
        }

        void createShaderStage(VkShaderStageFlagBits stageFlag, VkShaderModule module, const char* name) {
            VkPipelineShaderStageCreateInfo shaderStage = {
                .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
                .stage = stageFlag,
                .module = module,
                .pName = name
            };
            shaderStages_.push_back(shaderStage);
        }

        void setVertexInputState(VkPipelineVertexInputStateCreateInfo vertexInputState) {
            vertexInputState_ = vertexInputState;
        }

        void setInputAssemblyState(VkPipelineInputAssemblyStateCreateInfo inputAssemblyState) {
            inputAssemblyState_ = inputAssemblyState;
        }

        void setRasterizationState(VkPipelineRasterizationStateCreateInfo rasterizationState) {
            rasterizationState_ = rasterizationState;
        }

        void setMultiSampleState(VkPipelineMultisampleStateCreateInfo multisampleState) {
            multisampleState_ = multisampleState;
        }

        void setDepthStencialState(VkPipelineDepthStencilStateCreateInfo depthStencilState) {
            depthStencilState_ = depthStencilState;
        }

        void setTessellationState(VkPipelineTessellationStateCreateInfo tessellationState) {
            tessellationState_ = tessellationState;
        }

        void setDepthFormat(VkFormat format) {
            depthAttachmentFormat_ = format;
        }

        void setStencilFormat(VkFormat format) {
            stencilAttachmentFormat_ = format;
        }

        void setColorFormat(VkFormat* format, uint32_t numAttachments) {
            for (uint32_t i = 0; i < numAttachments; i++) {
                colorAttachmentFormat_[i] = format[i];
                numColorAttachments_++;
            }
        }

        void addDescriptorSet(const std::vector<VkDescriptorSetLayout>& descriptorSetLayouts) {
            descriptorSetLayouts_ = descriptorSetLayouts;
        }

    private:
        VkDevice device_ = nullptr;

        VkPipelineVertexInputStateCreateInfo vertexInputState_;
        VkPipelineInputAssemblyStateCreateInfo inputAssemblyState_;
        VkPipelineRasterizationStateCreateInfo rasterizationState_;
        VkPipelineMultisampleStateCreateInfo multisampleState_;
        VkPipelineDepthStencilStateCreateInfo depthStencilState_;
        VkPipelineTessellationStateCreateInfo tessellationState_;

        VkFormat depthAttachmentFormat_ = VK_FORMAT_UNDEFINED;
        VkFormat stencilAttachmentFormat_ = VK_FORMAT_UNDEFINED;
        VkFormat colorAttachmentFormat_[MAXCOLORFORMATSATTACHMENTS] = {};
        uint32_t numColorAttachments_ = 0;
        std::vector<VkDescriptorSetLayout> descriptorSetLayouts_;

        std::vector<VkPushConstantRange> pushConstants_;
        std::vector<VkPipelineShaderStageCreateInfo> shaderStages_;
        const std::vector<VkDynamicState> dynamicStates = {
            VK_DYNAMIC_STATE_VIEWPORT,
            VK_DYNAMIC_STATE_SCISSOR
        };


        VkPipelineLayout createPipelineLayout() {
            VkPipelineLayoutCreateInfo pipelineLayoutInfo = {
                .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
                .setLayoutCount = static_cast<uint32_t>(descriptorSetLayouts_.size()),
                .pSetLayouts = descriptorSetLayouts_.data(),
                .pushConstantRangeCount = static_cast<uint32_t>(pushConstants_.size()),
                .pPushConstantRanges = pushConstants_.data()
            };

            VkPipelineLayout newPipelineLayout = nullptr;
            if (vkCreatePipelineLayout(device_, &pipelineLayoutInfo, nullptr, &newPipelineLayout) != VK_SUCCESS) {
                throw std::runtime_error("failed to create pipeline layout!");
            }
            return newPipelineLayout;
        }

        VkPipeline createPipeline(VkPipelineLayout pipelineLayout) {
            VkPipelineViewportStateCreateInfo viewportState = {
                .sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
                .viewportCount = 1,
                .pViewports = nullptr,
                .scissorCount = 1,
                .pScissors = nullptr
            };

            VkPipelineColorBlendAttachmentState colorBlendAttach = {
                .blendEnable = VK_FALSE,
                .colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | 
                    VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT,
            };

            VkPipelineColorBlendStateCreateInfo colorBlendState = {
                .sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
                .pNext = nullptr,
                .logicOpEnable = VK_FALSE,
                .logicOp = VK_LOGIC_OP_COPY,
                .attachmentCount = 1,
                .pAttachments = &colorBlendAttach
            };

            VkPipelineDynamicStateCreateInfo dynamicState = {
                .sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
                .dynamicStateCount = static_cast<uint32_t>(dynamicStates.size()),
                .pDynamicStates = dynamicStates.data()
            };

            VkPipelineRenderingCreateInfo renderInfo = {
                .sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO,
                .pNext = nullptr,
                .colorAttachmentCount = numColorAttachments_,
                .pColorAttachmentFormats = colorAttachmentFormat_,
                .depthAttachmentFormat = depthAttachmentFormat_,
                .stencilAttachmentFormat = stencilAttachmentFormat_
            };

            VkGraphicsPipelineCreateInfo pipelineInfo = {
                .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
                .pNext = &renderInfo,
                .flags = 0,
                .stageCount = static_cast<uint32_t>(shaderStages_.size()),
                .pStages = shaderStages_.data(),
                .pVertexInputState = &vertexInputState_,
                .pInputAssemblyState = &inputAssemblyState_,
                .pViewportState = &viewportState,
                .pRasterizationState = &rasterizationState_,
                .pMultisampleState = &multisampleState_,
                .pDepthStencilState = &depthStencilState_, // Optional
                .pColorBlendState = &colorBlendState,
                .pDynamicState = &dynamicState,
                .layout = pipelineLayout,
                .renderPass = nullptr,
                .subpass = 0,
                .basePipelineHandle = nullptr,
                .basePipelineIndex = -1,
            };

            VkPipeline newPipeline = nullptr;
            if (vkCreateGraphicsPipelines(device_, nullptr, 1, &pipelineInfo, 
                                            nullptr, &newPipeline) != VK_SUCCESS) {
                throw std::runtime_error("failed to create graphics pipeline!");
            }
            return newPipeline;
        }

        void clearStates() {
            vertexInputState_ = {
                .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
                .vertexBindingDescriptionCount = 0,
                .pVertexBindingDescriptions = nullptr,
                .vertexAttributeDescriptionCount = 0,
                .pVertexAttributeDescriptions = nullptr
            };

            inputAssemblyState_ = {
                .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
                .flags = 0,
                .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
                .primitiveRestartEnable = VK_FALSE
            };

            rasterizationState_ = {
                .sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
                .flags = 0,
                .depthClampEnable = VK_FALSE,
                .rasterizerDiscardEnable = VK_FALSE,
                .polygonMode = VK_POLYGON_MODE_FILL,
                .cullMode = VK_CULL_MODE_NONE,
                .frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE,
                .depthBiasEnable = VK_FALSE,
                .depthBiasConstantFactor = 0.0f,
                .depthBiasClamp = 0.0f,
                .depthBiasSlopeFactor = 0.0f,
                .lineWidth = 1.0f
            };

            multisampleState_ = {
                .sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
                .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT,
                .sampleShadingEnable = VK_FALSE,
                .minSampleShading = 0.0f,
                .pSampleMask = nullptr,
                .alphaToCoverageEnable = VK_FALSE,
                .alphaToOneEnable = VK_FALSE
            };

            depthStencilState_ = {
                .sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO,
                .pNext = nullptr,
                .flags = 0,
                .depthTestEnable = VK_FALSE,
                .depthWriteEnable = VK_FALSE,
                .depthCompareOp = VK_COMPARE_OP_LESS,
                .depthBoundsTestEnable = VK_FALSE,
                .stencilTestEnable = VK_FALSE,
                .front = {
                    .failOp = VK_STENCIL_OP_KEEP,
                    .passOp = VK_STENCIL_OP_KEEP,
                    .depthFailOp = VK_STENCIL_OP_KEEP,
                    .compareOp = VK_COMPARE_OP_NEVER,
                    .compareMask = 0,
                    .writeMask = 0,
                    .reference = 0,
                },
                .back = {
                    .failOp = VK_STENCIL_OP_KEEP,
                    .passOp = VK_STENCIL_OP_KEEP,
                    .depthFailOp = VK_STENCIL_OP_KEEP,
                    .compareOp = VK_COMPARE_OP_NEVER,
                    .compareMask = 0,
                    .writeMask = 0,
                    .reference = 0,
                },
                .minDepthBounds = 0.0f,
                .maxDepthBounds = 1.0f
            };

            tessellationState_ = {
                .sType = VK_STRUCTURE_TYPE_PIPELINE_TESSELLATION_STATE_CREATE_INFO,
                .flags = 0,
                .patchControlPoints = 0,
            };

            depthAttachmentFormat_ = VK_FORMAT_UNDEFINED;
            stencilAttachmentFormat_ = VK_FORMAT_UNDEFINED;
            colorAttachmentFormat_[MAXCOLORFORMATSATTACHMENTS] = {};
            shaderStages_.clear();
            pushConstants_.clear();
            descriptorSetLayouts_.clear();
        }

};