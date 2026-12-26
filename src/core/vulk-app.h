#pragma once

#define STB_IMAGE_IMPLEMENTATION
#include "../utils/stb_image.h"
#include "..\utils\vulkan-headers.h"
#include "..\utils\types.h"
#include "vulk-window.h"


#include "./vulk-camera.h"
#include "../renderer/vulk-renderer.h"
#include "../renderer/vulk-command-handler.h"

#include <thread>
#include <iostream>
#include <vector>
#include <set>
#include <string.h>
#include <array>
#include <random>

class VulkApp {
    public:
        VulkApp() {
            try {
                createWindow();
                createRenderer();
                createCommandHandler();
                createDescriptorBuilder();
            } catch(const std::exception& e) {
                std::cerr << e.what() << std::endl;
            }
        }

        ~VulkApp() {
            vulkRenderer_->waitIdle();
            destroyCommandHandler();
            destroyRenderer();
            destroyWindow();
        }

        void init() {

        }

        void run() {
            double lastTime = glfwGetTime();
            while(!vulkWindow_->shouldClose()) {
                float currentTime = (float)glfwGetTime();
                float deltaTime = static_cast<float>(currentTime - lastTime);
                renderScene();
                lastTime = currentTime;
                glfwPollEvents();
            }
        }

        void renderScene() {
            uint32_t imageIndex = vulkRenderer_->aquireNextImage();
            uint32_t frameIndex = vulkRenderer_->aquireNextFrame();
            if(imageIndex == UINT32_MAX) {
                return;
            }

            std::vector<VulkCommand>& commandBuffer = vulkCommandHandler_->getVulkCommands();
            recordCommandBuffer(commandBuffer[frameIndex].commandBuffer[0], imageIndex);
            vulkRenderer_->submitAsync(commandBuffer[frameIndex].commandBuffer[0], imageIndex);
            vulkRenderer_->present(imageIndex);            
        }

    private:
        uint32_t width_ = 800;
        uint32_t height_ = 600;
        uint32_t frameIndex_ = 0;

        VulkContext ctx_;
        std::unique_ptr<VulkWindow> vulkWindow_ = nullptr;
        std::unique_ptr<VulkRenderer> vulkRenderer_ = nullptr;
        std::unique_ptr<VulkCommandHandler> vulkCommandHandler_ = nullptr;
        std::unique_ptr<VulkDescriptorBuilder> vulkDescriptorBuilder_ = nullptr;

        Camera camera_;
        std::vector<VulkBuffer> camBuffer_;
        std::vector<VulkDescriptor> camDescriptor_;

        VulkPipelineState geodesicPipeline_;
        std::vector<VulkTexture> geodesicTextures_;
        std::vector<VulkDescriptor> geodesicDescriptors_;

        VulkPipelineState geodesicRenderPipeline_;
        std::vector<VulkDescriptor> geodesicRenderDescriptors_;

        VulkTexture skyboxTexture_;
        VulkDescriptor skyboxDescriptor_;

        void recordCommandBuffer(VkCommandBuffer commandBuffer, uint32_t imageIndex) {
            VulkCommandUtils::beginCommandBuffer(
                commandBuffer, VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT);

            VkImage image = vulkRenderer_->getSwapchainImage(imageIndex);
            VkImage depthImage = vulkRenderer_->getDepthImage(imageIndex);
            VulkCommandUtils::submitMemoryBarrier(commandBuffer, image, 
                VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_ATTACHMENT_OPTIMAL, 
                VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, 
                VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                VK_IMAGE_ASPECT_COLOR_BIT);


            VulkCommandUtils::submitMemoryBarrier(commandBuffer, depthImage, 
                VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_ATTACHMENT_OPTIMAL, 
                VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT, 
                VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT,
                VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT);

            vulkRenderer_->beginRendering(commandBuffer, imageIndex);

            VkViewport vp {
                .width = static_cast<float>(width_),
                .height = static_cast<float>(height_),
                .minDepth = 0.0f,
                .maxDepth = 1.0f
            };
            vkCmdSetViewport(commandBuffer, 0, 1, &vp);
            VkRect2D scissor {
                .extent = { 
                    .width = static_cast<uint32_t>(width_), 
                    .height = static_cast<uint32_t>(height_) 
                } 
            };

            vkCmdSetScissor(commandBuffer, 0, 1, &scissor);

            vulkRenderer_->endRendering(commandBuffer);
            VulkCommandUtils::submitMemoryBarrier(commandBuffer, image, 
                VK_IMAGE_LAYOUT_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, 
                VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, 
                VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                VK_IMAGE_ASPECT_COLOR_BIT);
            VulkCommandUtils::endCommandBuffer(commandBuffer);
        }

        // void initCamera() {
        //     uint32_t imageCount = vulkRenderer_->getSwapchainImageCount();
        //     camBuffer_.resize(imageCount);
        //     for(VulkBuffer& buffer : camBuffer_) {
        //         buffer = VulkResourceUtils::createVulkBuffer(ctx_.device, ctx_.vmaAllocator,
        //             sizeof(CameraUBO), VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, VMA_MEMORY_USAGE_AUTO);
        //     }

        //     camDescriptor_.resize(imageCount);
        //     for(uint32_t i = 0; i < imageCount; i++) {
        //         vulkDescriptorBuilder_->addBinding(0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 
        //             VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_COMPUTE_BIT);

        //         camDescriptor_[i] = vulkDescriptorBuilder_->build();
        //         vulkDescriptorBuilder_->writeBuffer(camDescriptor_[i], 0, 
        //             camBuffer_[i].buffer, sizeof(CameraUBO));

        //         vulkDescriptorBuilder_->clearDescriptor();
        //     }      
        // }

        // void initSkybox() {
        //     int width, height, channels;

        //     stbi_uc* pixels = stbi_load("assets/bgedit.jpg", &width, &height, &channels,STBI_rgb_alpha);
        //     if(!pixels) {
        //         throw std::runtime_error("Failed to load skybox image");
        //     }

        //     VkDeviceSize bytes = width * height * 4;

        //     VulkBuffer skyboxBuffer_ = vulkRenderer_->createVulkBuffer(static_cast<uint32_t>(bytes), 
        //         VK_BUFFER_USAGE_TRANSFER_SRC_BIT, VMA_MEMORY_USAGE_CPU_TO_GPU);
        //     skyboxBuffer_.bindData(pixels, bytes);
        //     stbi_image_free(pixels);

        //     skyboxTexture_ = vulkRenderer_->createVulkTexture(width, height, 
        //         VK_FORMAT_R8G8B8A8_SRGB, VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT);

        //     vulkDescriptorBuilder_->addBinding(0, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 
        //         VK_SHADER_STAGE_COMPUTE_BIT);
        //     vulkDescriptorBuilder_->addBinding(1, VK_DESCRIPTOR_TYPE_SAMPLER, 
        //         VK_SHADER_STAGE_COMPUTE_BIT);
        //     skyboxDescriptor_ = vulkDescriptorBuilder_->build();

        //     vulkDescriptorBuilder_->writeImage(skyboxDescriptor_, 0, skyboxTexture_.vulkImage.imageView, 
        //         VK_NULL_HANDLE, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);

        //     vulkDescriptorBuilder_->writeSampler(skyboxDescriptor_, 1, skyboxTexture_.sampler);
        //     vulkDescriptorBuilder_->clearDescriptor();    
                
        //     // VkCommandBuffer immCmdBuf = vulkCommandHandler_->beginSingleTimeCommand(
        //     //     vulkCommandBuffer_->aquireImmCommandPool(), nullptr, ctx_.device);
            
        //     VulkCommand immCommandBuffer = vulkCommandHandler_->getImmVulkCommand();
        //     vulkRenderer_->transitionImageLayout(immCommandBuffer.commandBuffer[0], skyboxTexture_.vulkImage.image, 
        //         VK_FORMAT_UNDEFINED, skyboxTexture_.vulkImage.imageLayout, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, 1);
        //     vulkRenderer_->copyBufferToImage(skyboxBuffer_, skyboxTexture_.vulkImage, immCommandBuffer.commandBuffer[0], 
        //         VK_FORMAT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, 1, 1);

        //     // vulkResourceAllocator_->destroyBuffer(skyboxBuffer_);
        // }

        // void initGeodesic() {
        //     geodesicTextures_.resize(MAXFRAMESINFLIGHT_);
        //     geodesicDescriptors_.resize(MAXFRAMESINFLIGHT_);
        //     geodesicRenderDescriptors_.resize(MAXFRAMESINFLIGHT_);

        //     for(uint32_t i = 0; i < MAXFRAMESINFLIGHT_; ++i) {
        //         geodesicTextures_[i] = vulkResourceAllocator_->createTextrue(width_, height_,
        //             VK_FORMAT_R32G32B32A32_SFLOAT, VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT);
        //         geodesicTextures_[i].sampler = vulkResourceAllocator_->createSampler(VK_FILTER_LINEAR);
        //         geodesicTextures_[i].descriptorInfo.sampler = geodesicTextures_[i].sampler;    

        //         vulkDescriptorBuilder_->addBinding(0,
        //             VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, VK_SHADER_STAGE_COMPUTE_BIT);

        //         geodesicDescriptors_[i] = vulkDescriptorBuilder_->build();

        //         vulkDescriptorBuilder_->writeImage(geodesicDescriptors_[i], 0, 
        //             geodesicTextures_[i].vulkImage.imageView, VK_NULL_HANDLE, VK_IMAGE_LAYOUT_GENERAL);

        //         vulkDescriptorBuilder_->clearDescriptor();
                
        //         vulkDescriptorBuilder_->addBinding(0,
        //             VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, VK_SHADER_STAGE_FRAGMENT_BIT);
        //         vulkDescriptorBuilder_->addBinding(1,
        //             VK_DESCRIPTOR_TYPE_SAMPLER, VK_SHADER_STAGE_FRAGMENT_BIT);

        //         geodesicRenderDescriptors_[i] = vulkDescriptorBuilder_->build();

        //         vulkDescriptorBuilder_->writeImage(geodesicRenderDescriptors_[i], 0, geodesicTextures_[i].vulkImage.imageView, 
        //             VK_NULL_HANDLE, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        //         vulkDescriptorBuilder_->writeSampler(geodesicRenderDescriptors_[i], 1, geodesicTextures_[i].sampler);
                
        //         vulkDescriptorBuilder_->clearDescriptor();
        //     }
        // }

        // void initGeodesicPipeline() {
        //     VkShaderModule smShader = createShaderModule(ctx_.device, "geodesic", "src/shaders/geodesic.slang");
        //     vulkComputePipe_->createShaderStage(smShader, "main");
        //     vulkComputePipe_->addPushConstant(sizeof(ComputeGeodesicPC));
        //     vulkComputePipe_->addDescriptorSet({ 
        //         camDescriptor_[0].descriptorSetLayout,
        //         geodesicDescriptors_[0].descriptorSetLayout,
        //         skyboxDescriptor_.descriptorSetLayout
        //      });
            
        //     geodesicPipeline_ = vulkComputePipe_->build();
        //     destroyShaderModule(ctx_.device, smShader);

        //     smShader = createShaderModule(ctx_.device, "renderer", "src/shaders/schwarzschild.slang");
        //     VkFormat colorFormat[] = { vulkSwapchain_->getImageFormat() };
            
        //     vulkGraphicsPipe_->setDepthFormat(vulkSwapchain_->getDepthImageFormat());
        //     vulkGraphicsPipe_->setColorFormat(colorFormat, 1);

        //     vulkGraphicsPipe_->createShaderStage(VK_SHADER_STAGE_VERTEX_BIT, smShader, "vertexMain");
        //     vulkGraphicsPipe_->createShaderStage(VK_SHADER_STAGE_FRAGMENT_BIT, smShader, "fragmentMain");
        //     vulkGraphicsPipe_->addDescriptorSet({ 
        //         geodesicRenderDescriptors_[0].descriptorSetLayout
        //     });
            
        //     geodesicRenderPipeline_ = vulkGraphicsPipe_->buildPipeline();
        //     destroyShaderModule(ctx_.device, smShader);
        // }












        void createWindow() {
            if(vulkWindow_) { return; }
            try {
                vulkWindow_ = std::make_unique<VulkWindow>(width_, height_, "Window");
                std::cout << "Window created\n";
            } catch(const std::exception& e) {
                throw std::runtime_error(std::string("failed to create window: ") + e.what());
            }
        }

        void createRenderer() {
            if(vulkRenderer_) { return; }
            try {
                vulkRenderer_ = std::make_unique<VulkRenderer>(ctx_, vulkWindow_->getWindow());
                std::cout << "Vulkan renderer created\n";
            } catch(const std::exception& e) {
                throw std::runtime_error(std::string("failed to create vulkan renderer: ") + e.what());
            }
        }

        void createCommandHandler() {
            if(vulkCommandHandler_) { return; }
            try {
                uint32_t maxPoolCount = vulkRenderer_->getSwapchainImageCount();
                vulkCommandHandler_ = std::make_unique<VulkCommandHandler>(ctx_.device, ctx_.queueIndices.graphicsFamily, maxPoolCount);
                for(VulkCommand& vulkCommand : vulkCommandHandler_->getVulkCommands()) {
                    vulkCommandHandler_->createCommandPool(vulkCommand.commandPool, ctx_.queueIndices.graphicsFamily);
                    vulkCommandHandler_->allocateCommandBuffers(vulkCommand, 1);
                }
                VulkCommand& immVulkCommand = vulkCommandHandler_->getImmVulkCommand();
                vulkCommandHandler_->createCommandPool(immVulkCommand.commandPool, ctx_.queueIndices.graphicsFamily);
                vulkCommandHandler_->allocateCommandBuffers(immVulkCommand, 1);
                std::cout << "Vulkan command handler created\n";
            } catch(const std::exception& e) {
                throw std::runtime_error(std::string("failed to create vulkan command buffers: ") + e.what());
            }  
        }

        void createDescriptorBuilder() {
            if(vulkDescriptorBuilder_) { return; }
            try {
                vulkDescriptorBuilder_ = std::make_unique<VulkDescriptorBuilder>(ctx_.device);
            } catch(const std::exception& e) {
                throw std::runtime_error(std::string("failed to create vulkan command buffers: ") + e.what());
            } 
        }



        void destroyWindow() {
            if(!vulkWindow_) {
                throw std::runtime_error("Tried destroying window that doesn't exist");
            }
            vulkWindow_ = nullptr;
        }

        void destroyRenderer() {
            if(!vulkRenderer_) {
                throw std::runtime_error("Tried destroying vulkan renderer that doesn't exist");
            }
            vulkRenderer_ = nullptr;
        }

        void destroyCommandHandler() {
            if(!vulkCommandHandler_) {
                throw std::runtime_error("failed destroying vulkan command handler that doesn't exist");
            }
            vulkCommandHandler_= nullptr;
        }

};