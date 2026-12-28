#pragma once

#define STB_IMAGE_IMPLEMENTATION
#include "../utils/stb_image.h"
#include "../utils/vulkan-headers.h"
#include "../utils/types.h"
#include "vulk-window.h"

#include "./vulk-camera.h"
#include "../renderer/vulk-renderer.h"
#include "../renderer/vulk-command-handler.h"
#include "../renderer/pipelines/vulk-graphics-pipeline.h"
#include "../renderer/pipelines/vulk-compute-pipeline.h"
#include "../renderer/vulk-descriptor-allocator.h"
#include "../renderer/vulk-descriptor-allocator.h"

#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_vulkan.h"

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
                createPipelineBuilder();
                createDescriptorBuilder();
                
            } catch(const std::exception& e) {
                std::cerr << e.what() << std::endl;
            }
        }

        ~VulkApp() {
            vulkRenderer_->waitIdle();
            destroyDescriptorBuilder();
            destroyPipelineBuilder();
            destroyCommandHandler();
            destroyRenderer();
            destroyWindow();
        }

        void init() {
            setInputHandles();
            initGUI();
            initCamera();
            initSkybox();
            initGeodesic();
            initGeodesicPipeline();
        }

        void destroy() {
            vkDeviceWaitIdle(ctx_.device);

            ImGui_ImplVulkan_Shutdown();
            ImGui_ImplGlfw_Shutdown();
            ImGui::DestroyContext();
            vkDestroyDescriptorPool(ctx_.device, pool, nullptr);

            VulkResourceUtils::destroyVulkTexture(skyboxTexture_, ctx_.device, ctx_.vmaAllocator);
            vulkDescriptorBuilder_->destroy(skyboxDescriptor_);
            {
                vulkComputePipe_->destroy(geodesicPipeline_);
                vulkGraphicsPipe_->destroyPipeline(geodesicRenderPipeline_);
                for(VulkTexture texture : geodesicTextures_) {
                    VulkResourceUtils::destroyVulkTexture(texture, ctx_.device, ctx_.vmaAllocator);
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
                    VulkResourceUtils::destroyVulkBuffer(buffer, ctx_.vmaAllocator);
                }
                for(VulkDescriptor descriptor : camDescriptor_) {
                    vulkDescriptorBuilder_->destroy(descriptor);
                }
            }
        }

        void run() {
            init();
            double lastTime = glfwGetTime();
            while(!vulkWindow_->shouldClose()) {
                glfwPollEvents();
                float currentTime = (float)glfwGetTime();
                float deltaTime = static_cast<float>(currentTime - lastTime);

                buildGUI();
                drawFrame(deltaTime);
                lastTime = currentTime;
            }
            destroy();
        }

    private:
        int width_ = 800;
        int height_ = 600;
        uint32_t imageIndex_ = 0;
        uint32_t frameIndex_ = 0;

        VulkContext ctx_;
        std::unique_ptr<VulkWindow> vulkWindow_ = nullptr;
        std::unique_ptr<VulkRenderer> vulkRenderer_ = nullptr;
        std::unique_ptr<VulkCommandHandler> vulkCommandHandler_ = nullptr;
        std::unique_ptr<VulkGraphicsPipeline> vulkGraphicsPipe_ = nullptr;
        std::unique_ptr<VulkComputePipeline> vulkComputePipe_ = nullptr;
        std::unique_ptr<VulkDescriptorBuilder> vulkDescriptorBuilder_ = nullptr;

        Camera camera_;
        std::vector<VulkBuffer> camBuffer_;
        std::vector<VulkDescriptor> camDescriptor_;

        bool isMiddleMouseDown = false;
        double lastMouseX = 0.0;
        double lastMouseY = 0.0;

        bool showDemoWindow_ = false;
        VkDescriptorPool pool;
        VkPipelineCache pipelineCache = nullptr;
        
        VulkPipelineState geodesicPipeline_;
        std::vector<VulkTexture> geodesicTextures_;
        std::vector<VulkDescriptor> geodesicDescriptors_;

        VulkPipelineState geodesicRenderPipeline_;
        std::vector<VulkDescriptor> geodesicRenderDescriptors_;

        VulkTexture skyboxTexture_;
        VulkDescriptor skyboxDescriptor_;

        void buildGUI() {
            ImGui_ImplVulkan_NewFrame();
            ImGui_ImplGlfw_NewFrame();
            ImGuiIO& io = ImGui::GetIO();
            ImGui::NewFrame();
            
            ImGui::Begin("Resource Usage");   
            if(showDemoWindow_) { ImGui::ShowDemoWindow(&showDemoWindow_); }
            SystemResources systemResources = vulkRenderer_->getSystemResources();

            ImGui::Text("FPS: %.1f (%.3f ms/frame)", io.Framerate, 1000.0f / io.Framerate);
            ImGui::Text("GPU: %u%%", systemResources.gpu);
            ImGui::Text("VRAM: %u/%u", systemResources.vram, systemResources.vramTotal);
            ImGui::Text("RAM: %u/%u", systemResources.ram, systemResources.ramTotal);

            ImGui::End();
            ImGui::Render();
        }

        // issue with resizing related to the images
        void drawFrame(float deltaTime) {
            imageIndex_ = vulkRenderer_->aquireNextImage();
            frameIndex_ = vulkRenderer_->aquireNextFrame();
            if(imageIndex_ == UINT32_MAX) { return; }
            
            std::vector<VulkCommand>& commandBuffer = vulkCommandHandler_->getVulkCommands();
            recordCommandBuffer(commandBuffer[frameIndex_].commandBuffer[0], deltaTime);
            vulkRenderer_->submitAsync(commandBuffer[frameIndex_].commandBuffer[0], imageIndex_);
            vulkRenderer_->present(imageIndex_);            
        }

        void recordCommandBuffer(VkCommandBuffer commandBuffer, float deltaTime) {
            VulkCommandUtils::beginCommandBuffer(
                commandBuffer, VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT);
            
            {
                vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_COMPUTE, 
                    geodesicPipeline_.pipeline);
                std::array<VkDescriptorSet, 3> geodesicSets{
                    camDescriptor_[frameIndex_].descriptorSet,       // set 0: camera
                    geodesicDescriptors_[frameIndex_].descriptorSet, // set 1: output image
                    skyboxDescriptor_.descriptorSet
                };
                vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_COMPUTE, 
                    geodesicPipeline_.pipelineLayout, 0, static_cast<uint32_t>(geodesicSets.size()), 
                    geodesicSets.data(), 0, nullptr);

                ComputeGeodesicPC computePush {
                    .resolution = glm::vec2(width_, height_),
                    .deltaTime = deltaTime,
                };
                vkCmdPushConstants(commandBuffer, geodesicPipeline_.pipelineLayout, 
                    VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(ComputeGeodesicPC), &computePush);
                
                VulkCommandUtils::submitMemoryBarrier(commandBuffer, 
                    geodesicTextures_[frameIndex_].vulkImage.image, 
                    VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL, 
                    VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, 
                    VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
                    VK_IMAGE_ASPECT_COLOR_BIT);
                    
                const uint32_t groupCountX = (static_cast<uint32_t>(width_) + 15) / 16;
                const uint32_t groupCountY = (static_cast<uint32_t>(height_) + 15) / 16;
                vkCmdDispatch(commandBuffer, groupCountX, groupCountY, 1);

                VulkCommandUtils::submitMemoryBarrier(commandBuffer, 
                    geodesicTextures_[frameIndex_].vulkImage.image, 
                    VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, 
                    VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, 
                    VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
                    VK_IMAGE_ASPECT_COLOR_BIT);
            }
            
            VkImage swapchainImage = vulkRenderer_->getSwapchainImage(imageIndex_);
            VulkCommandUtils::submitMemoryBarrier(commandBuffer, swapchainImage, 
                VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_ATTACHMENT_OPTIMAL, 
                VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, 
                VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                VK_IMAGE_ASPECT_COLOR_BIT);

            VkImage depthImage = vulkRenderer_->getDepthImage(imageIndex_);
            VulkCommandUtils::submitMemoryBarrier(commandBuffer, depthImage, 
                VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_ATTACHMENT_OPTIMAL, 
                VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT, 
                VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT,
                VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT);

            vulkRenderer_->beginRendering(commandBuffer, imageIndex_);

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
                VulkResourceUtils::bindData(camBuffer_[frameIndex_], 
                    &cameraUBO, sizeof(cameraUBO));

                CameraPushConstants skyboxPush{};
                skyboxPush.viewProj = glm::inverse(proj); 
                skyboxPush.model = glm::inverse(view);

                vkCmdBindPipeline(commandBuffer,VK_PIPELINE_BIND_POINT_GRAPHICS,
                    geodesicRenderPipeline_.pipeline);
                vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, 
                    geodesicRenderPipeline_.pipelineLayout, 0, 1, 
                    &geodesicRenderDescriptors_[frameIndex_].descriptorSet, 0, nullptr);
                vkCmdDraw(commandBuffer, 3, 1, 0, 0);
            }

            {
                ImDrawData* drawData = ImGui::GetDrawData();
                if(drawData != nullptr && drawData->CmdListsCount > 0)
                {
                    ImGui_ImplVulkan_RenderDrawData(drawData, commandBuffer);
                }
            }

            vulkRenderer_->endRendering(commandBuffer);

            VulkCommandUtils::submitMemoryBarrier(commandBuffer, swapchainImage, 
                VK_IMAGE_LAYOUT_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, 
                VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, 
                VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                VK_IMAGE_ASPECT_COLOR_BIT);

            VulkCommandUtils::endCommandBuffer(commandBuffer);
        }

        void initGUI() {
            VkDescriptorPoolSize poolSizes[] = {
                { VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, IMGUI_IMPL_VULKAN_MINIMUM_SAMPLED_IMAGE_POOL_SIZE },
                { VK_DESCRIPTOR_TYPE_SAMPLER, IMGUI_IMPL_VULKAN_MINIMUM_SAMPLER_POOL_SIZE }
            };

            VkDescriptorPoolCreateInfo poolCreateInfo = {};
            poolCreateInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
            poolCreateInfo.flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT;
            poolCreateInfo.maxSets = 0;

            for(VkDescriptorPoolSize& poolSize : poolSizes)
                poolCreateInfo.maxSets += poolSize.descriptorCount;
            poolCreateInfo.poolSizeCount = (uint32_t)IM_ARRAYSIZE(poolSizes);
            poolCreateInfo.pPoolSizes = poolSizes;

            
            VkResult res = vkCreateDescriptorPool(ctx_.device, &poolCreateInfo, 
                nullptr, &pool);
            chk(res, "vkCreateDescriptorPool");

            IMGUI_CHECKVERSION();
            ImGui::CreateContext();
            ImGuiIO& io = ImGui::GetIO(); (void)io;
            io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;     // Enable Keyboard Controls
            io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;      // Enable Gamepad Controls

            // Setup Dear ImGui style
            ImGuiStyle& style = ImGui::GetStyle();
            ImGui::GetIO().FontGlobalScale = 1.5f;
            ImGui::StyleColorsDark();

            // style.FontSizeBase = 16.0f;           // Default to 13.0f when unspecified, which allows crisp legacy font for non-4K screens.
            style.FrameRounding = 3.0f;
            style.GrabRounding = 3.0f;

            // Setup scaling
            float main_scale = ImGui_ImplGlfw_GetContentScaleForMonitor(glfwGetPrimaryMonitor());
            style.ScaleAllSizes(main_scale);        // Bake a fixed style scale. (until we have a solution for dynamic style scaling, changing this requires resetting Style + calling this again)
            style.FontScaleDpi = main_scale;        // Set initial font scale. (in docking branch: using io.ConfigDpiScaleFonts=true automatically overrides this for every window depending on the current monitor)

            // Setup Platform/Renderer backends
            ImGui_ImplGlfw_InitForVulkan(vulkWindow_->getWindow(), true);
            VkFormat swapchainFormat = vulkRenderer_->getSwapchainFormat().format;
            VkFormat depthFormat = vulkRenderer_->getDepthImageFormat();
            VkPipelineRenderingCreateInfo pipelineRenderingInfo = {
                .sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO_KHR,
                .colorAttachmentCount = 1,
                .pColorAttachmentFormats = &swapchainFormat,
                .depthAttachmentFormat = depthFormat,
                .stencilAttachmentFormat = VK_FORMAT_UNDEFINED
            };

            ImGui_ImplVulkan_InitInfo init_info = {};
            init_info.ApiVersion = VK_API_VERSION_1_3;              // Pass in your value of VkApplicationInfo::apiVersion, otherwise will default to header version.
            init_info.Instance = ctx_.instance;
            init_info.PhysicalDevice = ctx_.physicalDeviceInfo.physicalDevice;
            init_info.Device = ctx_.device;
            init_info.QueueFamily = ctx_.queueIndices.graphicsFamily;
            init_info.Queue = ctx_.queueIndices.graphicsQueue;
            init_info.PipelineCache = nullptr;
            init_info.DescriptorPool = pool;
            init_info.MinImageCount = MAXFRAMESINFLIGHT_;
            init_info.ImageCount = MAXFRAMESINFLIGHT_;
            init_info.Allocator = nullptr;
            init_info.UseDynamicRendering = true;
            init_info.PipelineInfoMain.PipelineRenderingCreateInfo = pipelineRenderingInfo;
            init_info.PipelineInfoMain.MSAASamples = VK_SAMPLE_COUNT_1_BIT;
            init_info.CheckVkResultFn = chk;

            ImGui_ImplVulkan_Init(&init_info);
        }

        void initCamera() {
            camBuffer_.resize(MAXFRAMESINFLIGHT_);
            for(VulkBuffer& buffer : camBuffer_) {
                buffer = VulkResourceUtils::createVulkBuffer(ctx_.device, ctx_.vmaAllocator,
                    sizeof(CameraUBO), VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, VMA_MEMORY_USAGE_AUTO);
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

            stbi_uc* pixels = stbi_load("assets/bgedit.jpg", &width, &height, &channels, STBI_rgb_alpha);
            if(!pixels) {
                throw std::runtime_error("Failed to load skybox image");
            }

            VkDeviceSize bytes = width * height * 4;

            VulkBuffer skyboxBuffer_ = VulkResourceUtils::createVulkBuffer(ctx_.device, 
                ctx_.vmaAllocator, static_cast<uint32_t>(bytes), VK_BUFFER_USAGE_TRANSFER_SRC_BIT, 
                VMA_MEMORY_USAGE_CPU_TO_GPU);

            VulkResourceUtils::bindData(skyboxBuffer_, pixels, bytes);
            stbi_image_free(pixels);

            skyboxTexture_ = VulkResourceUtils::createVulkTexture(ctx_.device, 
                ctx_.vmaAllocator, width, height, VK_FORMAT_R8G8B8A8_SRGB, 
                VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT);

            vulkDescriptorBuilder_->addBinding(0, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 
                VK_SHADER_STAGE_COMPUTE_BIT);
            vulkDescriptorBuilder_->addBinding(1, VK_DESCRIPTOR_TYPE_SAMPLER, 
                VK_SHADER_STAGE_COMPUTE_BIT);

            skyboxDescriptor_ = vulkDescriptorBuilder_->build();

            vulkDescriptorBuilder_->writeImage(skyboxDescriptor_, 0, 
                skyboxTexture_.vulkImage.imageView, VK_NULL_HANDLE, 
                VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);

            vulkDescriptorBuilder_->writeSampler(skyboxDescriptor_, 
                1, skyboxTexture_.sampler);

            vulkDescriptorBuilder_->clearDescriptor();    
                
            
            VulkCommand immCommandBuffer = vulkCommandHandler_->getImmVulkCommand();

            vulkRenderer_->transitionImageLayout(skyboxTexture_.vulkImage, 
                immCommandBuffer.commandBuffer[0], skyboxTexture_.vulkImage.imageLayout, 
                VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, 1, VK_IMAGE_ASPECT_COLOR_BIT);

            vulkRenderer_->copyBufferToImage(skyboxBuffer_, skyboxTexture_.vulkImage, 
                immCommandBuffer.commandBuffer[0], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 
                VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_PIPELINE_STAGE_2_TRANSFER_BIT, 
                VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, VK_IMAGE_ASPECT_COLOR_BIT);

            VulkResourceUtils::destroyVulkBuffer(skyboxBuffer_, ctx_.vmaAllocator);
        }

        void initGeodesic() {
            geodesicTextures_.resize(MAXFRAMESINFLIGHT_);
            geodesicDescriptors_.resize(MAXFRAMESINFLIGHT_);
            geodesicRenderDescriptors_.resize(MAXFRAMESINFLIGHT_);

            for(uint32_t i = 0; i < MAXFRAMESINFLIGHT_; ++i) {
                geodesicTextures_[i] = VulkResourceUtils::createVulkTexture(ctx_.device, 
                    ctx_.vmaAllocator, width_, height_, VK_FORMAT_R32G32B32A32_SFLOAT, 
                    VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT);

                vulkDescriptorBuilder_->addBinding(0,
                    VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, VK_SHADER_STAGE_COMPUTE_BIT);

                geodesicDescriptors_[i] = vulkDescriptorBuilder_->build();

                vulkDescriptorBuilder_->writeImage(geodesicDescriptors_[i], 0, 
                    geodesicTextures_[i].vulkImage.imageView, VK_NULL_HANDLE, 
                    VK_IMAGE_LAYOUT_GENERAL);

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
            VkFormat colorFormat[] = { vulkRenderer_->getSwapchainFormat().format };
            
            vulkGraphicsPipe_->setDepthFormat(vulkRenderer_->getDepthImageFormat());
            vulkGraphicsPipe_->setColorFormat(colorFormat, 1);

            vulkGraphicsPipe_->createShaderStage(VK_SHADER_STAGE_VERTEX_BIT, smShader, "vertexMain");
            vulkGraphicsPipe_->createShaderStage(VK_SHADER_STAGE_FRAGMENT_BIT, smShader, "fragmentMain");
            vulkGraphicsPipe_->addDescriptorSet({ 
                geodesicRenderDescriptors_[0].descriptorSetLayout
            });
            
            geodesicRenderPipeline_ = vulkGraphicsPipe_->buildPipeline();
            destroyShaderModule(ctx_.device, smShader);
        }



        void setInputHandles() {
            // 1. Tell GLFW to store a pointer to this specific class instance
            glfwSetWindowUserPointer(vulkWindow_->getWindow(), this);

            // 2. Mouse Button Callback (Track Middle Click)
            glfwSetMouseButtonCallback(vulkWindow_->getWindow(), [](GLFWwindow* w, int button, int action, int mods) {
                auto app = reinterpret_cast<VulkApp*>(glfwGetWindowUserPointer(w));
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
                auto app = reinterpret_cast<VulkApp*>(glfwGetWindowUserPointer(w));
                bool isShiftDown = glfwGetKey(w, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS;
                app->handleMouseMove(xpos, ypos, isShiftDown);
            });

            // 4. Scroll Callback (Track Zoom)
            glfwSetScrollCallback(vulkWindow_->getWindow(), [](GLFWwindow* w, double xoffset, double yoffset) {
                auto app = reinterpret_cast<VulkApp*>(glfwGetWindowUserPointer(w));
                app->camera_.zoom(static_cast<float>(yoffset * 4.0f));
            });
        }

        void handleMouseMove(double xpos, double ypos, bool isShiftDown) {
            if(isMiddleMouseDown) {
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

        void createPipelineBuilder() {
            if(vulkGraphicsPipe_ || vulkComputePipe_) { return; }
            try {
                vulkGraphicsPipe_ = std::make_unique<VulkGraphicsPipeline>(ctx_.device);
                vulkComputePipe_ = std::make_unique<VulkComputePipeline>(ctx_.device);

                initSlang();
            } catch(const std::exception& e) {
                throw std::runtime_error(std::string("failed to create vulkan pipeline builder: ") + e.what());
            }        
        }

        void createCommandHandler() {
            if(vulkCommandHandler_) { return; }
            try {
                vulkCommandHandler_ = std::make_unique<VulkCommandHandler>(ctx_.device, 
                    ctx_.queueIndices.graphicsFamily, MAXFRAMESINFLIGHT_);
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
            if(!vulkRenderer_ || !vulkComputePipe_) {
                throw std::runtime_error("Tried destroying vulkan renderer that doesn't exist");
            }
            vulkRenderer_ = nullptr;
            vulkComputePipe_ = nullptr;
        }

        void destroyPipelineBuilder() {
            if(!vulkGraphicsPipe_){
                throw std::runtime_error("failed destroying vulkan pipeline builder that doesn't exist");
            }
            vulkGraphicsPipe_ = nullptr;
        }

        void destroyCommandHandler() {
            if(!vulkCommandHandler_) {
                throw std::runtime_error("failed destroying vulkan command handler that doesn't exist");
            }
            vulkCommandHandler_= nullptr;
        }

        void destroyDescriptorBuilder() {
            if(!vulkDescriptorBuilder_) { 
                throw std::runtime_error("failed destroying vulkan descriptor builder that doesn't exist");
            }
            vulkDescriptorBuilder_ = nullptr;
        }

};