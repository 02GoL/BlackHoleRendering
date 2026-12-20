#pragma once
#define STB_IMAGE_IMPLEMENTATION
#include "../utils/stb_image.h"
#include "..\utils\vulkan-headers.h"
#include "..\utils\types.h"
#include "vulk-window.h"
#include "vulk-debug.h"
#include "vulk-camera.h"

#include "../renderer/vulk-swapchain.h"
#include "../renderer/vulk-resource-allocator.h"
#include "../renderer/vulk-command-buffer.h"
#include "../renderer/vulk-shaders.h"
#include "../renderer/vulk-staging-uploader.h"
#include "../renderer/vulk-buffer.h"
#include "../renderer/vulk-texture.h"
#include "../renderer/vulk-descriptor-allocator.h"
#include "../renderer/pipelines/vulk-graphics-pipeline.h"
#include "../renderer/pipelines/vulk-compute-pipeline.h"
#include "../renderer/vulk-descriptor-allocator.h"

#include <thread>
#include <iostream>
#include <vector>
#include <set>
#include <string.h>
#include <array>
#include <random>

#ifdef NDEBUG
    constexpr bool enableValidationLayers = false;
#else
    constexpr bool enableValidationLayers = true;
#endif

class VulkEngine {
    public:
        VulkEngine() {
            try {
                createWindow();
                createVulkanCore();
                createSwapchain();
                createGraphicsPipe();
                createComputePipe();
                createSyncObject();
                createCommandBuffer();
                createStagingUploader();
                createDescriptorBuilder();
                setInputHandles();
            } catch(const std::exception& e) {
                std::cerr << e.what() << std::endl;
            }
        }

        ~VulkEngine() {
            destroyCommandBuffer();
            destroySyncObject();
            destroyPipelineBuilder();
            destroySwapchain();
            destroyVulkanCore();
            destroyWindow();
        }

        void run() {               
            initCamera();
            initSkybox();
            initGeodesic();

            initGeodesicPipeline();

            double lastTime = glfwGetTime();

            while(!vulkWindow_->shouldClose()) {
                glfwPollEvents();

                double currentTime = glfwGetTime();
                float deltaTime = static_cast<float>(currentTime - lastTime);
                lastTime = currentTime;

                vkWaitForFences(ctx_.device, 1, &fences_[frameIndex_], VK_TRUE, UINT64_MAX);
                uint32_t imageIndex_ = 0;
                VkResult result = vulkSwapchain_->aquireNextImage(imageAcquiredSemaphores_[frameIndex_], imageIndex_);
                
                if(result != VK_SUCCESS) {
                    if (result == VK_ERROR_OUT_OF_DATE_KHR) {
                        recreateSwapchain();
                        return;
                    }
                    throw std::runtime_error("failed to acquire swapchain image");
                }
                
                vkResetFences(ctx_.device, 1, &fences_[frameIndex_]);

                VkCommandBuffer cmdBuf = vulkCommandBuffer_->aquireCommandBuffer(frameIndex_);
                vulkStagingUploader_->cmdBeginRecording(cmdBuf);
                
                {
                    vkCmdBindPipeline(cmdBuf, VK_PIPELINE_BIND_POINT_COMPUTE, geodesicPipeline_.pipeline);
                    std::array<VkDescriptorSet, 3> geodesicSets{
                        camDescriptor_[frameIndex_].descriptorSet,       // set 0: camera
                        geodesicDescriptors_[frameIndex_].descriptorSet, // set 1: output image
                        skyboxDescriptor_.descriptorSet
                    };
                    vkCmdBindDescriptorSets(cmdBuf, VK_PIPELINE_BIND_POINT_COMPUTE, 
                        geodesicPipeline_.pipelineLayout, 0, static_cast<uint32_t>(geodesicSets.size()), 
                        geodesicSets.data(), 0, nullptr);

                    ComputeGeodesicPC computePush {
                        .resolution = glm::vec2(width_, height_),
                        .deltaTime = deltaTime,
                    };
                    vkCmdPushConstants(cmdBuf, geodesicPipeline_.pipelineLayout, VK_SHADER_STAGE_COMPUTE_BIT, 
                        0, sizeof(ComputeGeodesicPC), &computePush);

                    VkImageMemoryBarrier2 toGeneralBarrier {
                        .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
                        .srcStageMask = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
                        .srcAccessMask = VK_ACCESS_2_SHADER_SAMPLED_READ_BIT,
                        .dstStageMask = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
                        .dstAccessMask = VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT,
                        .oldLayout = VK_IMAGE_LAYOUT_UNDEFINED,
                        .newLayout = VK_IMAGE_LAYOUT_GENERAL,
                        .image = geodesicTextures_[frameIndex_].vulkImage.image,
                        .subresourceRange = {
                            .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                            .levelCount = 1,
                            .layerCount = 1
                        }
                    };
                    vulkStagingUploader_->cmdSubmitBarrier(cmdBuf, toGeneralBarrier);

                    const uint32_t groupCountX = (static_cast<uint32_t>(width_) + 15) / 16;
                    const uint32_t groupCountY = (static_cast<uint32_t>(height_) + 15) / 16;
                    vkCmdDispatch(cmdBuf, groupCountX, groupCountY, 1);

                    // uint32_t workgroupCount = (PARTICLECOUNT + 255) / 256;
                    // vkCmdDispatch(cmdBuf, workgroupCount, 1, 1);
                    uint32_t nextFrame = (frameIndex_ + 1) % MAXFRAMESINFLIGHT_;
                    VkImageMemoryBarrier2 toSampledBarrier {
                        .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
                        .srcStageMask = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
                        .srcAccessMask = VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT,
                        .dstStageMask = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
                        .dstAccessMask = VK_ACCESS_2_SHADER_SAMPLED_READ_BIT,
                        .oldLayout = VK_IMAGE_LAYOUT_GENERAL,
                        .newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                        .image = geodesicTextures_[frameIndex_].vulkImage.image,
                        .subresourceRange = {
                            .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                            .levelCount = 1,
                            .layerCount = 1
                        }
                    };
                    vulkStagingUploader_->cmdSubmitBarrier(cmdBuf, toSampledBarrier);
                }

                std::vector<VkImageMemoryBarrier2> outputBarriers {
                    VkImageMemoryBarrier2 {
                        .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
                        .srcStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                        .srcAccessMask = 0,
                        .dstStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                        .dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
                        .oldLayout = VK_IMAGE_LAYOUT_UNDEFINED,
                        .newLayout = VK_IMAGE_LAYOUT_ATTACHMENT_OPTIMAL,
                        .image = vulkSwapchain_->getImage(imageIndex_),
                        .subresourceRange = {
                            .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, 
                            .levelCount = 1, 
                            .layerCount = 1 
                        }
                    },
                    VkImageMemoryBarrier2 {
                        .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
                        .srcStageMask = VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT,
                        .srcAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
                        .dstStageMask = VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT,
                        .dstAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
                        .oldLayout = VK_IMAGE_LAYOUT_UNDEFINED,
                        .newLayout = VK_IMAGE_LAYOUT_ATTACHMENT_OPTIMAL,
                        .image = vulkSwapchain_->getDepthImage(),
                        .subresourceRange = {
                            .aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT, 
                            .levelCount = 1, 
                            .layerCount = 1 
                        }
                    }
                };
                vulkStagingUploader_->cmdSubmitBarrier(cmdBuf, outputBarriers);

                VkRenderingAttachmentInfo colorAttachmentInfo {
                    .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
                    .imageView = vulkSwapchain_->getImageView(imageIndex_),
                    .imageLayout = VK_IMAGE_LAYOUT_ATTACHMENT_OPTIMAL,
                    .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
                    .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
                    .clearValue{.color{ 0.0f, 0.0f, 0.0f, 1.0f }}
                };

                VkRenderingAttachmentInfo depthAttachmentInfo {
                    .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
                    .imageView = vulkSwapchain_->getDepthImageView(),
                    .imageLayout = VK_IMAGE_LAYOUT_ATTACHMENT_OPTIMAL,
                    .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
                    .storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
                    .clearValue = { .depthStencil = { 1.0f,  0 } }
                };

                VkRenderingInfo renderingInfo {
                    .sType = VK_STRUCTURE_TYPE_RENDERING_INFO,
                    .renderArea = { 
                        .extent = { 
                            .width = static_cast<uint32_t>(width_), 
                            .height = static_cast<uint32_t>(height_) 
                        } 
                    },
                    .layerCount = 1,
                    .colorAttachmentCount = 1,
                    .pColorAttachments = &colorAttachmentInfo,
                    .pDepthAttachment = &depthAttachmentInfo
                };
                vkCmdBeginRendering(cmdBuf, &renderingInfo);

                VkViewport vp {
                    .width = static_cast<float>(width_),
                    .height = static_cast<float>(height_),
                    .minDepth = 0.0f,
                    .maxDepth = 1.0f
                };
                vkCmdSetViewport(cmdBuf, 0, 1, &vp);
                VkRect2D scissor {
                    .extent = { 
                        .width = static_cast<uint32_t>(width_), 
                        .height = static_cast<uint32_t>(height_) 
                    } 
                };

                vkCmdSetScissor(cmdBuf, 0, 1, &scissor);

                {
                    glm::mat4 view = camera_.getViewMatrix();
                    glm::mat4 proj = glm::perspective(glm::radians(45.0f), 
                                    static_cast<float>(width_) / static_cast<float>(height_), 
                                    0.1f, 100.0f);
                    proj[1][1] *= -1.0f;

                    CameraUBO cameraUBO{
                        .model = glm::mat4(1.0f),
                        .view = glm::inverse(camera_.getViewMatrix()),
                        .proj = glm::inverse(proj),
                        .pos = glm::vec4(camera_.getPosition(), 1.0)
                    };
                    camBuffer_[frameIndex_].bindData(&cameraUBO, sizeof(cameraUBO));

                    CameraPushConstants skyboxPush{};
                    skyboxPush.viewProj = glm::inverse(proj); 
                    skyboxPush.model = glm::inverse(view);

                    vkCmdBindPipeline(cmdBuf,VK_PIPELINE_BIND_POINT_GRAPHICS,
                        geodesicRenderPipeline_.pipeline);
                    vkCmdBindDescriptorSets(cmdBuf, VK_PIPELINE_BIND_POINT_GRAPHICS, geodesicRenderPipeline_.pipelineLayout, 
                        0, 1, &geodesicRenderDescriptors_[frameIndex_].descriptorSet, 0, nullptr);
                    vkCmdDraw(cmdBuf, 3, 1, 0, 0);
                }
                
                vkCmdEndRendering(cmdBuf);

                std::vector<VkImageMemoryBarrier2> barrierPresent {
                    VkImageMemoryBarrier2 {
                        .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
                        .srcStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                        .srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
                        .dstStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                        .dstAccessMask = 0,
                        .oldLayout = VK_IMAGE_LAYOUT_ATTACHMENT_OPTIMAL,
                        .newLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
                        .image = vulkSwapchain_->getImage(imageIndex_),
                        .subresourceRange{.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .levelCount = 1, .layerCount = 1 }
                    }
                };

                vulkStagingUploader_->cmdSubmitBarrier(cmdBuf, barrierPresent);
                vulkStagingUploader_->cmdEndRecording(cmdBuf);


                VkSemaphoreSubmitInfo waitSemaphoreInfo {
                    .sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
                    .semaphore = imageAcquiredSemaphores_[frameIndex_],
                    .stageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                };
                VkCommandBufferSubmitInfo commandBufferSubmitInfo {
                    .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO,
                    .commandBuffer = cmdBuf
                };
                VkSemaphoreSubmitInfo signalSemaphoreInfo {
                    .sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
                    .semaphore = vulkSwapchain_->getAquireSemaphore(imageIndex_),
                    .stageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                };
                VkSubmitInfo2 submitInfo {
                    .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2,
                    .waitSemaphoreInfoCount = 1,
                    .pWaitSemaphoreInfos = &waitSemaphoreInfo,
                    .commandBufferInfoCount = 1,
                    .pCommandBufferInfos = &commandBufferSubmitInfo,
                    .signalSemaphoreInfoCount = 1,
                    .pSignalSemaphoreInfos = &signalSemaphoreInfo,
                };

                
                if(vkQueueSubmit2(ctx_.queueIndices.graphicsQueue, 1, &submitInfo, 
                                   fences_[frameIndex_]) != VK_SUCCESS) {
                    throw std::runtime_error("failed to submit commands to command buffer");
                }

                frameIndex_ = (frameIndex_ + 1) % MAXFRAMESINFLIGHT_;
                VkSwapchainKHR swapchain = vulkSwapchain_->getSwapChain();
                VkSemaphore swapchainImageSemaphore = vulkSwapchain_->getAquireSemaphore(imageIndex_);
                VkPresentInfoKHR presentInfo {
                    .sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,
                    .waitSemaphoreCount = 1,
                    .pWaitSemaphores = &swapchainImageSemaphore,
                    .swapchainCount = 1,
                    .pSwapchains = &swapchain,
                    .pImageIndices = &imageIndex_
                };
                VkResult presentResult = vkQueuePresentKHR(ctx_.queueIndices.graphicsQueue, &presentInfo);

                if(presentResult < VK_SUCCESS) {
                    if (presentResult == VK_ERROR_OUT_OF_DATE_KHR || presentResult == VK_SUBOPTIMAL_KHR) {
                        recreateSwapchain();
                    } else {
                        throw std::runtime_error("failed to recreate swapchain image");
                    }
                }
            }
            vkDeviceWaitIdle(ctx_.device);
            vulkResourceAllocator_->destroyTexture(skyboxTexture_);
            vulkDescriptorBuilder_->destroy(skyboxDescriptor_);
            {
                vulkComputePipe_->destroy(geodesicPipeline_);
                vulkGraphicsPipe_->destroyPipeline(geodesicRenderPipeline_);
                for(VulkTexture texture : geodesicTextures_) {
                    vulkResourceAllocator_->destroyTexture(texture);
                }
                for(VulkDescriptor descriptor : geodesicDescriptors_) {
                    vulkDescriptorBuilder_->destroy(descriptor);
                }
                for(VulkDescriptor descriptor : geodesicRenderDescriptors_) {
                    vulkDescriptorBuilder_->destroy(descriptor);
                }
            }
            {
                for(VulkBuffer buffer : camBuffer_) {
                    vulkResourceAllocator_->destroyBuffer(buffer);
                }
                for(VulkDescriptor descriptor : camDescriptor_) {
                    vulkDescriptorBuilder_->destroy(descriptor);
                }
            }
        }

    private:
        uint32_t width_ = 800;
        uint32_t height_ = 600;
        uint32_t frameIndex_ = 0;

        VulkContext ctx_;
        std::unique_ptr<VulkWindow> vulkWindow_ = nullptr;
        std::unique_ptr<VulkDebug> vulkDebug_ = nullptr;
        std::unique_ptr<VulkResourceAllocator> vulkResourceAllocator_ = nullptr;
        std::unique_ptr<VulkSwapchain> vulkSwapchain_ = nullptr;
        std::unique_ptr<VulkCommandBuffer> vulkCommandBuffer_ = nullptr;
        std::unique_ptr<VulkGraphicsPipeline> vulkGraphicsPipe_ = nullptr;
        std::unique_ptr<VulkComputePipeline> vulkComputePipe_ = nullptr;
        std::unique_ptr<VulkDescriptorBuilder> vulkDescriptorBuilder_ = nullptr;
        std::unique_ptr<VulkStagingUploader> vulkStagingUploader_ = nullptr;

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

        VulkBuffer vBuffer_;
        std::vector<VulkBuffer> sBuffer_;

        std::array<VkFence, MAXFRAMESINFLIGHT_> fences_;
        std::array<VkSemaphore, MAXFRAMESINFLIGHT_> imageAcquiredSemaphores_;

        const std::vector<const char*> validationLayers = {
            "VK_LAYER_KHRONOS_validation"
        };
        const std::vector<const char*> deviceExtensions = {
            VK_KHR_SWAPCHAIN_EXTENSION_NAME,
            VK_KHR_DYNAMIC_RENDERING_EXTENSION_NAME,
        };

        bool isMiddleMouseDown = false;
        double lastMouseX = 0.0;
        double lastMouseY = 0.0;

        void initCamera() {
            camBuffer_.resize(MAXFRAMESINFLIGHT_);
            for(VulkBuffer& buffer : camBuffer_) {
                buffer = vulkResourceAllocator_->createBuffer(sizeof(CameraUBO), 
                    VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, VMA_MEMORY_USAGE_AUTO);
            }

            camDescriptor_.resize(MAXFRAMESINFLIGHT_);
            for(uint32_t i = 0; i < MAXFRAMESINFLIGHT_; i++) {
                vulkDescriptorBuilder_->addBinding(0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 
                    VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_COMPUTE_BIT);

                camDescriptor_[i] = vulkDescriptorBuilder_->build();
                vulkDescriptorBuilder_->writeBuffer(camDescriptor_[i], 0, 
                    camBuffer_[i].buffer, sizeof(CameraUBO));

                vulkDescriptorBuilder_->clearDescriptor();
            }      
        }

        void initSkybox() {
            int width, height, channels;

            stbi_uc* pixels = stbi_load("assets/bgedit.jpg", &width, &height, &channels,STBI_rgb_alpha);
            if(!pixels) {
                throw std::runtime_error("Failed to load skybox image");
            }

            VkDeviceSize bytes = width * height * 4;

            VulkBuffer skyboxBuffer_ = vulkResourceAllocator_->createBuffer(static_cast<uint32_t>(bytes), 
                VK_BUFFER_USAGE_TRANSFER_SRC_BIT, VMA_MEMORY_USAGE_CPU_TO_GPU);
            skyboxBuffer_.bindData(pixels, bytes);
            stbi_image_free(pixels);

            skyboxTexture_ = vulkResourceAllocator_->createTextrue(width, height, 
                VK_FORMAT_R8G8B8A8_SRGB, VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT);

            skyboxTexture_.sampler = vulkResourceAllocator_->createSampler(VK_FILTER_LINEAR, 
                VK_SAMPLER_ADDRESS_MODE_REPEAT, VK_SAMPLER_MIPMAP_MODE_LINEAR, 0.0f);
            
            vulkDescriptorBuilder_->addBinding(0, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 
                VK_SHADER_STAGE_COMPUTE_BIT);
            vulkDescriptorBuilder_->addBinding(1, VK_DESCRIPTOR_TYPE_SAMPLER, 
                VK_SHADER_STAGE_COMPUTE_BIT);
            skyboxDescriptor_ = vulkDescriptorBuilder_->build();

            vulkDescriptorBuilder_->writeImage(skyboxDescriptor_, 0, skyboxTexture_.vulkImage.imageView, 
                VK_NULL_HANDLE, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);

            vulkDescriptorBuilder_->writeSampler(skyboxDescriptor_, 1, skyboxTexture_.sampler);
            vulkDescriptorBuilder_->clearDescriptor();    
                
            VkCommandBuffer immCmdBuf = vulkStagingUploader_->beginSingleTimeCommand(
                vulkCommandBuffer_->aquireImmCommandPool(), nullptr, ctx_.device);
            vulkStagingUploader_->transitionImageLayout(immCmdBuf, skyboxTexture_.vulkImage.image, 
                skyboxTexture_.vulkImage.imageLayout, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
            vulkStagingUploader_->transitionBufferToImage(immCmdBuf, skyboxBuffer_, skyboxTexture_.vulkImage);
            vulkStagingUploader_->endSingleTimeCommand(vulkCommandBuffer_->aquireImmCommandPool(), immCmdBuf);
            vulkResourceAllocator_->destroyBuffer(skyboxBuffer_);
        }

        void initGeodesic() {
            geodesicTextures_.resize(MAXFRAMESINFLIGHT_);
            geodesicDescriptors_.resize(MAXFRAMESINFLIGHT_);
            geodesicRenderDescriptors_.resize(MAXFRAMESINFLIGHT_);

            for(uint32_t i = 0; i < MAXFRAMESINFLIGHT_; ++i) {
                geodesicTextures_[i] = vulkResourceAllocator_->createTextrue(width_, height_,
                    VK_FORMAT_R32G32B32A32_SFLOAT, VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT);
                geodesicTextures_[i].sampler = vulkResourceAllocator_->createSampler(VK_FILTER_LINEAR);
                geodesicTextures_[i].descriptorInfo.sampler = geodesicTextures_[i].sampler;    

                vulkDescriptorBuilder_->addBinding(0,
                    VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, VK_SHADER_STAGE_COMPUTE_BIT);

                geodesicDescriptors_[i] = vulkDescriptorBuilder_->build();

                vulkDescriptorBuilder_->writeImage(geodesicDescriptors_[i], 0, 
                    geodesicTextures_[i].vulkImage.imageView, VK_NULL_HANDLE, VK_IMAGE_LAYOUT_GENERAL);

                vulkDescriptorBuilder_->clearDescriptor();
                
                vulkDescriptorBuilder_->addBinding(0,
                    VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, VK_SHADER_STAGE_FRAGMENT_BIT);
                vulkDescriptorBuilder_->addBinding(1,
                    VK_DESCRIPTOR_TYPE_SAMPLER, VK_SHADER_STAGE_FRAGMENT_BIT);

                geodesicRenderDescriptors_[i] = vulkDescriptorBuilder_->build();

                vulkDescriptorBuilder_->writeImage(geodesicRenderDescriptors_[i], 0, geodesicTextures_[i].vulkImage.imageView, 
                    VK_NULL_HANDLE, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
                vulkDescriptorBuilder_->writeSampler(geodesicRenderDescriptors_[i], 1, geodesicTextures_[i].sampler);
                
                vulkDescriptorBuilder_->clearDescriptor();
            }
        }

        void initGeodesicPipeline() {
            VkShaderModule smShader = createShaderModule(ctx_.device, "geodesic", "src/shaders/geodesic.slang");
            vulkComputePipe_->createShaderStage(smShader, "main");
            vulkComputePipe_->addPushConstant(sizeof(ComputeGeodesicPC));
            vulkComputePipe_->addDescriptorSet({ 
                camDescriptor_[0].descriptorSetLayout,
                geodesicDescriptors_[0].descriptorSetLayout,
                skyboxDescriptor_.descriptorSetLayout
             });
            
            geodesicPipeline_ = vulkComputePipe_->build();
            destroyShaderModule(ctx_.device, smShader);

            smShader = createShaderModule(ctx_.device, "renderer", "src/shaders/schwarzschild.slang");
            VkFormat colorFormat[] = { vulkSwapchain_->getImageFormat() };
            
            vulkGraphicsPipe_->setDepthFormat(vulkSwapchain_->getDepthImageFormat());
            vulkGraphicsPipe_->setColorFormat(colorFormat, 1);

            vulkGraphicsPipe_->createShaderStage(VK_SHADER_STAGE_VERTEX_BIT, smShader, "vertexMain");
            vulkGraphicsPipe_->createShaderStage(VK_SHADER_STAGE_FRAGMENT_BIT, smShader, "fragmentMain");
            vulkGraphicsPipe_->addDescriptorSet({ 
                geodesicRenderDescriptors_[0].descriptorSetLayout
            });
            
            geodesicRenderPipeline_ = vulkGraphicsPipe_->buildPipeline();
            destroyShaderModule(ctx_.device, smShader);
        }



        void createWindow() {
            if(vulkWindow_) { return; }
            try {
                vulkWindow_ = std::make_unique<VulkWindow>(width_, height_, "NonWindow");
            } catch(const std::exception& e) {
                throw std::runtime_error(std::string("failed to create window: ") + e.what());
            }
        }

        void createVulkanCore() {
            createInstance();
            createDebug();
            createSurface();
            selectPhysicalDevice();
            createDevice();
            createResourceAllocator();
        }

        void createInstance() {
            if(volkInitialize() != VK_SUCCESS) {
                throw std::runtime_error("failed to create initialize volk");
            }

            if(enableValidationLayers && !checkValidationLayerSupport()) {
                throw std::runtime_error("validation layers requested, but not available");
            }

            VkApplicationInfo appInfo {
                .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
                .pApplicationName = "Hello Triangle",
                .applicationVersion = VK_MAKE_VERSION(1, 0, 0),
                .pEngineName = "No Engine",
                .engineVersion = VK_MAKE_VERSION(1, 0, 0),
                .apiVersion = VK_API_VERSION_1_3,
            };

            auto extensions = getRequiredExtensions();
            VkInstanceCreateInfo instanceCreateInfo {
                .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
                .pApplicationInfo = &appInfo,
                .enabledLayerCount = 0,
                .enabledExtensionCount = static_cast<uint32_t>(extensions.size()),
                .ppEnabledExtensionNames = extensions.data()
            };

            if(enableValidationLayers) {
                VkDebugUtilsMessengerCreateInfoEXT debugCreateInfo{};
                instanceCreateInfo.enabledLayerCount = static_cast<uint32_t>(validationLayers.size());
                instanceCreateInfo.ppEnabledLayerNames = validationLayers.data();

                vulkDebug_->populateDebugMessengerCreateInfo(debugCreateInfo);
                instanceCreateInfo.pNext = (VkDebugUtilsMessengerCreateInfoEXT*) &debugCreateInfo;
            }

            if(vkCreateInstance(&instanceCreateInfo, nullptr, &ctx_.instance) != VK_SUCCESS) {
                throw std::runtime_error("failed to create instance");
            }
            volkLoadInstance(ctx_.instance);
        }

        void createDebug() {
            if(!enableValidationLayers) { return; }
            if(vulkDebug_) { return; }
            try {
                vulkDebug_ = std::make_unique<VulkDebug>(ctx_);
            } catch(const std::exception& e) {
                throw std::runtime_error(std::string("failed to create vulkan debug handler: ") + e.what());
            }
        }

        void createSurface() { //might want to make it so window is parameter
            if(glfwCreateWindowSurface(ctx_.instance, vulkWindow_->getWindow(), nullptr, &ctx_.surface) != VK_SUCCESS) {
                throw std::runtime_error("failed to create window surface!");
            }
        }

        void selectPhysicalDevice() {
            uint32_t deviceCount = 0;
            vkEnumeratePhysicalDevices(ctx_.instance, &deviceCount, nullptr);

            if(deviceCount == 0) {
                throw std::runtime_error("failed to find GPUs with Vulkan support!");
            }

            std::vector<VkPhysicalDevice> devices(deviceCount);
            vkEnumeratePhysicalDevices(ctx_.instance, &deviceCount, devices.data());

            for(const auto& device : devices) {
                if(isDeviceSuitable(device)) {
                    ctx_.physicalDevice = device;
                    break;
                }
            }
            VkPhysicalDeviceProperties2 deviceProperties { 
                .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2 
            };
            vkGetPhysicalDeviceProperties2(ctx_.physicalDevice, &deviceProperties);
            std::cout << "Selected device: " << deviceProperties.properties.deviceName <<  "\n";

            if(ctx_.physicalDevice == VK_NULL_HANDLE) {
                throw std::runtime_error("failed to find a suitable GPU!");
            }
        }

        void createDevice() {
            ctx_.queueIndices = findQueueFamilies(ctx_.physicalDevice);

            std::vector<VkDeviceQueueCreateInfo> queueCreateInfos;
            std::set<uint32_t> uniqueQueueFamilies = {
                ctx_.queueIndices.graphicsFamily, 
                ctx_.queueIndices.presentFamily
            };

            float queuePriority = 1.0f;
            for (uint32_t queueFamily : uniqueQueueFamilies) {
                VkDeviceQueueCreateInfo queueCreateInfo{
                    .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
                    .queueFamilyIndex = queueFamily,
                    .queueCount = 1,
                    .pQueuePriorities = &queuePriority,
                };
                queueCreateInfos.push_back(queueCreateInfo);
            }

            // VkPhysicalDeviceVulkan14Features features14 {
            //     .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_4_FEATURES,
            //     .pNext = nullptr,
            // };
            VkPhysicalDeviceVulkan11Features enabledVk11Features{ .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES, .shaderDrawParameters = VK_TRUE };
            VkPhysicalDeviceVulkan12Features enabledVk12Features{ .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES, .pNext = &enabledVk11Features, .descriptorIndexing = true, .shaderSampledImageArrayNonUniformIndexing = true, .descriptorBindingVariableDescriptorCount = true, .runtimeDescriptorArray = true, .bufferDeviceAddress = true };
            VkPhysicalDeviceVulkan13Features enabledVk13Features{ .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES, .pNext = &enabledVk12Features, .synchronization2 = true, .dynamicRendering = true };
            VkPhysicalDeviceFeatures enabledVk10Features{ .largePoints = VK_TRUE, .samplerAnisotropy = VK_TRUE };

            VkDeviceCreateInfo createInfo {
                .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
                .pNext = &enabledVk13Features,
                .queueCreateInfoCount = static_cast<uint32_t>(queueCreateInfos.size()),
                .pQueueCreateInfos = queueCreateInfos.data(),
                .enabledExtensionCount = static_cast<uint32_t>(deviceExtensions.size()),
                .ppEnabledExtensionNames = deviceExtensions.data(),
                .pEnabledFeatures = &enabledVk10Features
            };

            if (vkCreateDevice(ctx_.physicalDevice, &createInfo, nullptr, &ctx_.device) != VK_SUCCESS) {
                throw std::runtime_error("failed to create logical device!");
            }
            vkGetDeviceQueue(ctx_.device, ctx_.queueIndices.graphicsFamily, 0, &ctx_.queueIndices.graphicsQueue);
            //vkGetDeviceQueue(device_, queueFamily_.presentFamily, 0, &queueFamily_.presentQueue);
        }

        void createResourceAllocator() {
            if(vulkResourceAllocator_) { return; }
            try {
                vulkResourceAllocator_ = std::make_unique<VulkResourceAllocator>(ctx_);
            } catch(const std::exception& e) {
                throw std::runtime_error(std::string("failed to create vulkan resource allocator: ") + e.what());
            }
        }
        
        void createSwapchain() {
            if(vulkSwapchain_) { return; }
            try {
                vulkSwapchain_ = std::make_unique<VulkSwapchain>(ctx_, width_, height_);
            } catch(const std::exception& e) {
                throw std::runtime_error(std::string("failed to create vulkan swapchain: ") + e.what());
            }
        }

        void recreateSwapchain() {
            int width = 0, height = 0;
            glfwGetFramebufferSize(vulkWindow_->getWindow(), &width, &height);
            while(width == 0 || height == 0) {
                glfwGetFramebufferSize(vulkWindow_->getWindow(), &width, &height);
                glfwWaitEvents();
            }

            width_ = width;
            height_ = height;

            vkDeviceWaitIdle(ctx_.device);
            destroySwapchain();
            createSwapchain();
        }

        void createGraphicsPipe() {
            if(vulkGraphicsPipe_) { return; }
            try {
                vulkGraphicsPipe_ = std::make_unique<VulkGraphicsPipeline>(ctx_.device);
                initSlang();
            } catch(const std::exception& e) {
                throw std::runtime_error(std::string("failed to create vulkan pipeline builder: ") + e.what());
            }        
        }

        void createComputePipe() {
            if(vulkComputePipe_) { return; }
            try {
                vulkComputePipe_ = std::make_unique<VulkComputePipeline>(ctx_.device);
                initSlang();
            } catch(const std::exception& e) {
                throw std::runtime_error(std::string("failed to create vulkan pipeline builder: ") + e.what());
            }       
        }

        void createSyncObject() {
            VkSemaphoreCreateInfo semaphoreInfo { 
                .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO 
            };
            VkFenceCreateInfo fenceInfo { 
                .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO, 
                .flags = VK_FENCE_CREATE_SIGNALED_BIT 
            };
            for(uint16_t i = 0; i < MAXFRAMESINFLIGHT_; i++) {
                if(vkCreateSemaphore(ctx_.device, &semaphoreInfo, nullptr, &imageAcquiredSemaphores_[i]) != VK_SUCCESS ||
                    vkCreateFence(ctx_.device, &fenceInfo, nullptr, &fences_[i]) != VK_SUCCESS) {
                    throw std::runtime_error("failed to create frames in flight semaphores or fence");
                }
            }
        }

        void createCommandBuffer() {
            if(vulkCommandBuffer_) { return; }
            try {
                // only need vkdevice and queue indices
                vulkCommandBuffer_ = std::make_unique<VulkCommandBuffer>(ctx_.device, ctx_.queueIndices, MAXFRAMESINFLIGHT_);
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

        void createStagingUploader() {
            if(vulkStagingUploader_) { return; }
            try {
                // only need vkdevice
                vulkStagingUploader_ = std::make_unique<VulkStagingUploader>(ctx_.device, ctx_.queueIndices);
            } catch(const std::exception& e) {
                throw std::runtime_error(std::string("failed to create vulkan command buffers: ") + e.what());
            } 
        }

        void setInputHandles() {
            // 1. Tell GLFW to store a pointer to this specific class instance
            glfwSetWindowUserPointer(vulkWindow_->getWindow(), this);

            // 2. Mouse Button Callback (Track Middle Click)
            glfwSetMouseButtonCallback(vulkWindow_->getWindow(), [](GLFWwindow* w, int button, int action, int mods) {
                auto app = reinterpret_cast<VulkEngine*>(glfwGetWindowUserPointer(w));
                if (button == GLFW_MOUSE_BUTTON_1) {
                    app->isMiddleMouseDown = (action == GLFW_PRESS);
                    
                    // Reset last mouse position on fresh click to prevent camera jumping
                    if (action == GLFW_PRESS) {
                        glfwGetCursorPos(w, &app->lastMouseX, &app->lastMouseY);
                    }
                }
            });

            // 3. Cursor Position Callback (Track Orbit/Pan)
            glfwSetCursorPosCallback(vulkWindow_->getWindow(), [](GLFWwindow* w, double xpos, double ypos) {
                auto app = reinterpret_cast<VulkEngine*>(glfwGetWindowUserPointer(w));
                bool isShiftDown = glfwGetKey(w, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS;
                app->handleMouseMove(xpos, ypos, isShiftDown);
            });

            // 4. Scroll Callback (Track Zoom)
            glfwSetScrollCallback(vulkWindow_->getWindow(), [](GLFWwindow* w, double xoffset, double yoffset) {
                auto app = reinterpret_cast<VulkEngine*>(glfwGetWindowUserPointer(w));
                app->camera_.zoom(static_cast<float>(yoffset * 4.0f));
            });
        }

        void handleMouseMove(double xpos, double ypos, bool isShiftDown) {
            if (isMiddleMouseDown) {
                float deltaX = static_cast<float>(xpos - lastMouseX);
                float deltaY = static_cast<float>(ypos - lastMouseY);

                if (isShiftDown) {
                    camera_.pan(deltaX, deltaY);
                } else {
                    camera_.orbit(deltaX, -deltaY);
                }
            }
            lastMouseX = xpos;
            lastMouseY = ypos;
        }
            
        void destroyWindow() {
            if(!vulkWindow_) {
                throw std::runtime_error("Tried destroying window that doesn't exist");
            }
            vulkWindow_ = nullptr;
        }

        void destroyVulkanCore() {
            destroyResourceAllocator();
            destroyDevice();
            destroySurface();
            destroyDebug();
            destroyInstance();
        }

        void destroyInstance() {
            if(!ctx_.instance) {
                throw std::runtime_error("failed destroying vulkan instance that doesn't exist");
            }
            vkDestroyInstance(ctx_.instance, nullptr);
            volkFinalize();
            ctx_.instance = nullptr;
        }

        void destroyDebug() {
            if(!vulkDebug_) {
                throw std::runtime_error("failed destroying vulkan debug handler that doesn't exist");
            }
            vulkDebug_ = nullptr;
        }

        void destroySurface() {
            if(!ctx_.surface) {
                throw std::runtime_error("failed destroying vulkan surface that doesn't exist");
            }
            vkDestroySurfaceKHR(ctx_.instance, ctx_.surface, nullptr);
        }

        void destroyDevice() {
            if(!ctx_.device) {
                throw std::runtime_error("failed destroying vulkan device that doesn't exist");
            }
            vkDestroyDevice(ctx_.device, nullptr);
        }

        void destroyResourceAllocator() {
            if(!vulkResourceAllocator_) {
                throw std::runtime_error("failed destroying vulkan resource allocator that doesn't exist");
            }
            vulkResourceAllocator_= nullptr;
        }

        void destroySwapchain() {
            if(!vulkSwapchain_) {
                throw std::runtime_error("failed destroying vulkan swapchain that doesn't exist");
            }
            vulkSwapchain_ = nullptr;
        }

        void destroyPipelineBuilder() {
            if(!vulkGraphicsPipe_){
                throw std::runtime_error("failed destroying vulkan pipeline builder that doesn't exist");
            }
            vulkGraphicsPipe_ = nullptr;
        }

        void destroySyncObject() {
            for(uint16_t i = 0; i < MAXFRAMESINFLIGHT_; i++) {
                vkDestroySemaphore(ctx_.device, imageAcquiredSemaphores_[i], nullptr);
                vkDestroyFence(ctx_.device, fences_[i], nullptr);
            }
        }

        void destroyCommandBuffer() {
            if(!vulkCommandBuffer_) {
                throw std::runtime_error("failed destroying command buffer that doesn't exist");
            }
            vulkCommandBuffer_ = nullptr;
        }







        bool checkValidationLayerSupport() {
            uint32_t layerCount;
            vkEnumerateInstanceLayerProperties(&layerCount, nullptr);

            std::vector<VkLayerProperties> availableLayers(layerCount);
            vkEnumerateInstanceLayerProperties(&layerCount, availableLayers.data());

            for (const char* layerName : validationLayers) {
                bool layerFound = false;

                for (const auto& layerProperties : availableLayers) {
                    if (strcmp(layerName, layerProperties.layerName) == 0) {
                        layerFound = true;
                        break;
                    }
                }

                if (!layerFound) {
                    return false;
                }
            }

            return true;
        }

        std::vector<const char*> getRequiredExtensions() {
            uint32_t glfwExtensionCount = 0;
            const char** glfwExtensions;
            glfwExtensions = glfwGetRequiredInstanceExtensions(&glfwExtensionCount);

            std::vector<const char*> extensions(glfwExtensions, glfwExtensions + glfwExtensionCount);

            if (enableValidationLayers) {
                extensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
            }
            return extensions;
        }

        bool isDeviceSuitable(VkPhysicalDevice physicalDevice) {
            QueueFamilyIndices indices = findQueueFamilies(physicalDevice);
            bool extensionsSupported = checkDeviceExtensionSupport(physicalDevice);

            bool swapChainAdequate = false;
            if (extensionsSupported) {
                SwapChainSupportDetails swapChainSupport = querySwapChainSupport(physicalDevice);
                swapChainAdequate = !swapChainSupport.formats.empty() && !swapChainSupport.presentModes.empty();
            }

            return indices.isComplete() && extensionsSupported && swapChainAdequate;
        }

        QueueFamilyIndices findQueueFamilies(VkPhysicalDevice physicalDevice) {
            QueueFamilyIndices indices;

            uint32_t queueFamilyCount = 0;
            vkGetPhysicalDeviceQueueFamilyProperties2(physicalDevice, &queueFamilyCount, nullptr);

            std::vector<VkQueueFamilyProperties2> queueFamilies(queueFamilyCount, { VK_STRUCTURE_TYPE_QUEUE_FAMILY_PROPERTIES_2 });
            vkGetPhysicalDeviceQueueFamilyProperties2(physicalDevice, &queueFamilyCount, queueFamilies.data());

            int i = 0;
            for (const auto& queueFamily : queueFamilies) {
                VkBool32 presentSupport = false;
                vkGetPhysicalDeviceSurfaceSupportKHR(physicalDevice, i, ctx_.surface, &presentSupport);

                if (queueFamily.queueFamilyProperties.queueFlags & VK_QUEUE_GRAPHICS_BIT) {
                    indices.graphicsFamily = i;
                }

                if (presentSupport) {
                    indices.presentFamily = i;
                }

                if (indices.isComplete()) {
                    break;
                }

                i++;
            }
            return indices;
        }

        bool checkDeviceExtensionSupport(VkPhysicalDevice physicalDevice) {
            uint32_t extensionCount;
            vkEnumerateDeviceExtensionProperties(physicalDevice, nullptr, &extensionCount, nullptr);

            std::vector<VkExtensionProperties> availableExtensions(extensionCount);
            vkEnumerateDeviceExtensionProperties(physicalDevice, nullptr, &extensionCount, availableExtensions.data());

            std::set<std::string> requiredExtensions(deviceExtensions.begin(), deviceExtensions.end());

            for (const auto& extension : availableExtensions) {
                requiredExtensions.erase(extension.extensionName);
            }

            return requiredExtensions.empty();
        }

        SwapChainSupportDetails querySwapChainSupport(VkPhysicalDevice physicalDevice) {
            SwapChainSupportDetails details;
            vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physicalDevice, ctx_.surface, &details.capabilities);

            uint32_t formatCount;
            vkGetPhysicalDeviceSurfaceFormatsKHR(physicalDevice, ctx_.surface, &formatCount, nullptr);

            if (formatCount != 0) {
                details.formats.resize(formatCount);
                vkGetPhysicalDeviceSurfaceFormatsKHR(physicalDevice, ctx_.surface, &formatCount, details.formats.data());
            }
            
            uint32_t presentModeCount;
            vkGetPhysicalDeviceSurfacePresentModesKHR(physicalDevice, ctx_.surface, &presentModeCount, nullptr);

            if (presentModeCount != 0) {
                details.presentModes.resize(presentModeCount);
                vkGetPhysicalDeviceSurfacePresentModesKHR(physicalDevice, ctx_.surface, &presentModeCount, details.presentModes.data());
            }

            return details;
        }

};