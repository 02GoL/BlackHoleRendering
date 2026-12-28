#include "./vulk-renderer.h"

VulkRenderer::VulkRenderer(VulkContext& ctx, GLFWwindow* window) : ctx_(ctx), window_(window) {
    glfwGetFramebufferSize(window_, &width_, &height_);
    createInstance();
    createDebug();
    createSurface();
    createDevice();
    createVMA();
    createSwapchain();
    if(depthEnabled) { createDepthImage(); }
    createQueue();
}

VulkRenderer::~VulkRenderer() {
    waitIdle();
    destroyQueue();
    if(depthEnabled) { destroyDepthImage(); }
    destroySwapchain();
    destroyVMA();
    destroyDevice();
    destroySurface();
    destroyDebug();
    destroyInstance();
}

void VulkRenderer::transitionImageLayout(
    VulkImage& vulkImage,
    VkCommandBuffer commandBuffer,
    VkImageLayout oldLayout,
    VkImageLayout newLayout,
    VkPipelineStageFlags2 srcStageMask,
    VkPipelineStageFlags2 dstStageMask,
    VkImageAspectFlags aspectMask           
) {
    VulkCommandUtils::beginCommandBuffer(commandBuffer, 
        VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT);
    VulkCommandUtils::submitMemoryBarrier(commandBuffer, vulkImage.image, 
        oldLayout, newLayout, srcStageMask, dstStageMask, aspectMask);
    VulkCommandUtils::endCommandBuffer(commandBuffer);
    submitSync(commandBuffer);
    waitIdle();
    vulkImage.imageLayout = newLayout;
}

void VulkRenderer::copyBufferToImage(
    VulkBuffer& vulkBuffer, 
    VulkImage& vulkImage,
    VkCommandBuffer commandBuffer,
    VkImageLayout oldLayout, 
    VkImageLayout newLayout, 
    VkPipelineStageFlags2 srcStageMask,
    VkPipelineStageFlags2 dstStageMask,
    VkImageAspectFlags aspectMask   
) {
    VkBufferImageCopy copy {};
    copy.imageSubresource = {
        .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
        .layerCount = 1
    };
    copy.imageExtent = {
        static_cast<uint32_t>(vulkImage.extent.width),
        static_cast<uint32_t>(vulkImage.extent.height),
        1
    };

    VulkCommandUtils::beginCommandBuffer(commandBuffer, 
        VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT);
    vkCmdCopyBufferToImage(commandBuffer, vulkBuffer.buffer, vulkImage.image, 
        VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy);
    VulkCommandUtils::submitMemoryBarrier(commandBuffer, vulkImage.image, 
        oldLayout, newLayout, srcStageMask, dstStageMask, aspectMask);
    VulkCommandUtils::endCommandBuffer(commandBuffer);

    submitSync(commandBuffer);
    waitIdle();

    vulkImage.imageLayout = newLayout;
}

uint32_t VulkRenderer::aquireNextImage() {
    VkFence frameFence = inFlightFences_[frameIndex_];

    vkWaitForFences(ctx_.device, 1, &frameFence, VK_TRUE, UINT64_MAX);
    uint32_t imageAquireIndex_ = 0;
    VkResult res = vkAcquireNextImageKHR(ctx_.device, vulkSwapchain_->getSwapchain(), 
        UINT64_MAX, imageAvailableSemaphores_[frameIndex_], VK_NULL_HANDLE, &imageAquireIndex_);

    if(res < VK_SUCCESS) {
        if(res == VK_ERROR_OUT_OF_DATE_KHR || res == VK_SUBOPTIMAL_KHR ) {
            recreateSwapchain();
            return UINT32_MAX;
        }
        chk(res, "vkAcquireNextImageKHR");
    }

    VkFence imageFence = imagesInFlight_[imageAquireIndex_];
    if(imageFence != VK_NULL_HANDLE && imageFence != frameFence) {
        vkWaitForFences(ctx_.device, 1, &imageFence, VK_TRUE, UINT64_MAX);
    }
    imagesInFlight_[imageAquireIndex_] = frameFence;
    vkResetFences(ctx_.device, 1, &frameFence);
    return imageAquireIndex_;
}

void VulkRenderer::beginRendering(VkCommandBuffer commandBuffer, uint32_t imageIndex) {
    VkRenderingAttachmentInfo colorAttachmentInfo {
        .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
        .imageView = vulkSwapchain_->getSwapchainImageView(imageIndex),
        .imageLayout = VK_IMAGE_LAYOUT_ATTACHMENT_OPTIMAL,
        .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
        .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
        .clearValue{.color{ 0.0f, 0.0f, 0.0f, 1.0f }}
    };

    VkRenderingAttachmentInfo depthAttachmentInfo {
        .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
        .imageView = depthEnabled ? depthImages_[imageIndex].imageView : nullptr,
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
    vkCmdBeginRendering(commandBuffer, &renderingInfo);
}

void VulkRenderer::endRendering(VkCommandBuffer commandBuffer) {
    vkCmdEndRendering(commandBuffer);
}

void VulkRenderer::submitAsync(VkCommandBuffer commandBuffer, uint32_t imageIndex) {
    submitAsync(&commandBuffer, 1, imageIndex);
}

void VulkRenderer::submitAsync(std::vector<VkCommandBuffer>& commandBuffers, uint32_t imageIndex) {
    submitAsync(commandBuffers.data(), commandBuffers.size(), imageIndex);
}

void VulkRenderer::submitAsync(VkCommandBuffer* commandBuffers, int commandBufferCount, uint32_t imageIndex) {
    std::vector<VkCommandBufferSubmitInfo> commandBufferSubmitInfos;
    for(int i = 0; i < commandBufferCount; i++) {
        commandBufferSubmitInfos.push_back({
            .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO,
            .commandBuffer = commandBuffers[i]
        });
    }
    VkSemaphoreSubmitInfo waitSemaphoreInfo {
        .sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
        .semaphore = imageAvailableSemaphores_[frameIndex_],
        .stageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
    };
    VkSemaphoreSubmitInfo signalSemaphoreInfo {
        .sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
        .semaphore = renderFinishedSemaphores_[imageIndex],
        .stageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
    };
    VkSubmitInfo2 submitInfo {
        .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2,
        .waitSemaphoreInfoCount = 1,
        .pWaitSemaphoreInfos = &waitSemaphoreInfo,
        .commandBufferInfoCount = (uint32_t)commandBufferCount,
        .pCommandBufferInfos = commandBufferSubmitInfos.data(),
        .signalSemaphoreInfoCount = 1,
        .pSignalSemaphoreInfos = &signalSemaphoreInfo,
    };

    VkResult res = vkQueueSubmit2(ctx_.queueIndices.graphicsQueue, 
        1, &submitInfo, inFlightFences_[frameIndex_]);
    chk(res, "vkQueueSubmit2");
}

void VulkRenderer::submitSync(VkCommandBuffer commandBuffer) {
    VkCommandBufferSubmitInfo commandBufferSubmitInfo {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO,
        .commandBuffer = commandBuffer
    };
    
    VkSubmitInfo2 submitInfo {
        .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2,
        .waitSemaphoreInfoCount = 0,
        .pWaitSemaphoreInfos = nullptr,
        .commandBufferInfoCount = 1,
        .pCommandBufferInfos = &commandBufferSubmitInfo,
        .signalSemaphoreInfoCount = 0,
        .pSignalSemaphoreInfos = nullptr,
    };

    VkResult res = vkQueueSubmit2(ctx_.queueIndices.graphicsQueue, 
        1, &submitInfo, nullptr);
    chk(res, "vkQueueSubmit2");
    vkQueueWaitIdle(ctx_.queueIndices.graphicsQueue);
}

void VulkRenderer::present(uint32_t imageIndex) { 
    VkSwapchainKHR swapchain = vulkSwapchain_->getSwapchain();
    VkPresentInfoKHR presentInfo {
        .sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,
        .waitSemaphoreCount = 1,
        .pWaitSemaphores = &renderFinishedSemaphores_[imageIndex],
        .swapchainCount = 1,
        .pSwapchains = &swapchain,
        .pImageIndices = &imageIndex
    };
    VkResult res = vkQueuePresentKHR(ctx_.queueIndices.graphicsQueue, &presentInfo);
    if(res < VK_SUCCESS) {
        if(res == VK_ERROR_OUT_OF_DATE_KHR || res == VK_SUBOPTIMAL_KHR ) {
            recreateSwapchain();
            return;
        }
        chk(res, "vkQueuePresentKHR");
    }

    frameIndex_ = (frameIndex_ + 1) % swapchainImageCount_;
}

void VulkRenderer::waitIdle() {
    vkQueueWaitIdle(ctx_.queueIndices.graphicsQueue);
    vkDeviceWaitIdle(ctx_.device);
}

SystemResources VulkRenderer::getSystemResources() {
    vmaSetCurrentFrameIndex(ctx_.vmaAllocator, frameIndex_);

    const VkPhysicalDeviceMemoryProperties* props = nullptr;
    vmaGetMemoryProperties(ctx_.vmaAllocator, &props);

    VmaTotalStatistics stats{};
    vmaCalculateStatistics(ctx_.vmaAllocator, &stats);

    SystemResources systemResources{};
    constexpr uint64_t MiB = 1024 * 1024;
    uint64_t deviceLocalAllocationBytes = 0;
    uint64_t deviceLocalHeapBytes = 0;

    for (uint32_t i = 0; i < props->memoryHeapCount; ++i) {
        if (props->memoryHeaps[i].flags & VK_MEMORY_HEAP_DEVICE_LOCAL_BIT) {
            deviceLocalAllocationBytes +=
                stats.memoryHeap[i].statistics.allocationBytes;
            deviceLocalHeapBytes += props->memoryHeaps[i].size;
        }
    }

    systemResources.vram =
        static_cast<uint32_t>(deviceLocalAllocationBytes / MiB);
    systemResources.vramTotal =
        static_cast<uint32_t>(deviceLocalHeapBytes / MiB);

    PROCESS_MEMORY_COUNTERS_EX pmc{};
    pmc.cb = sizeof(pmc);

    if (GetProcessMemoryInfo(
            GetCurrentProcess(),
            reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&pmc),
            sizeof(pmc))) {
        systemResources.ram =
            static_cast<uint32_t>(pmc.PrivateUsage / MiB);
    }

    MEMORYSTATUSEX mem{};
    mem.dwLength = sizeof(mem);
    if (GlobalMemoryStatusEx(&mem)) {
        systemResources.ramTotal =
            static_cast<uint32_t>(mem.ullTotalPhys / MiB);
    }

    return systemResources;
}

void VulkRenderer::createInstance() {
    VkResult res = volkInitialize();
    chk(res, "volkInitialize");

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

    res = vkCreateInstance(&instanceCreateInfo, nullptr, &ctx_.instance);
    chk(res, "vkCreateInstance");
    volkLoadInstance(ctx_.instance);
    std::cout << "Vulkan instance created\n";
}

void VulkRenderer::createDebug() {
    if(!enableValidationLayers) { return; }
    if(vulkDebug_) { return; }
    try {
        vulkDebug_ = std::make_unique<VulkDebug>(ctx_);
    } catch(const std::exception& e) {
        throw std::runtime_error(std::string("failed to create vulkan debug handler: ") + e.what());
    }
} 

void VulkRenderer::createSurface() {
    VkResult res = glfwCreateWindowSurface(ctx_.instance, window_, nullptr, &ctx_.surface);
    chk(res, "glfwCreateWindowSurface");
    std::cout << "Vulkan surface created\n";
}

void VulkRenderer::createDevice() {
    if(vulkDevice_) { return; }
    try {
        vulkDevice_ = std::make_unique<VulkDevice>(ctx_);
        ctx_.queueIndices.graphicsFamily = vulkDevice_->selectDevice(VK_QUEUE_GRAPHICS_BIT, true);
        ctx_.physicalDeviceInfo = vulkDevice_->getDevice();

        float queuePriority = 1.0f;
        // this is for multiple queue families but it needs to be futher setup and implemented
        // std::vector<VkDeviceQueueCreateInfo> queueCreateInfos;
        // std::set<uint32_t> uniqueQueueFamilies = {
        //     queueFamily_, 
        // };
        // for (uint32_t queueFamily : uniqueQueueFamilies) {
        //     VkDeviceQueueCreateInfo queueCreateInfo{
        //         .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
        //         .queueFamilyIndex = queueFamily,
        //         .queueCount = 1,
        //         .pQueuePriorities = &queuePriority,
        //     };
        //     queueCreateInfos.push_back(queueCreateInfo);
        // }
        
        VkDeviceQueueCreateInfo queueCreateInfo{
            .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
            .queueFamilyIndex = ctx_.queueIndices.graphicsFamily,
            .queueCount = 1,
            .pQueuePriorities = &queuePriority,
        };

        VkPhysicalDeviceVulkan11Features enabledVk11Features{ .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES, .shaderDrawParameters = VK_TRUE };
        VkPhysicalDeviceVulkan12Features enabledVk12Features{ .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES, .pNext = &enabledVk11Features, .descriptorIndexing = true, .shaderSampledImageArrayNonUniformIndexing = true, .descriptorBindingVariableDescriptorCount = true, .runtimeDescriptorArray = true, .bufferDeviceAddress = true };
        VkPhysicalDeviceVulkan13Features enabledVk13Features{ .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES, .pNext = &enabledVk12Features, .synchronization2 = true, .dynamicRendering = true };
        VkPhysicalDeviceFeatures enabledVk10Features{ .largePoints = VK_TRUE, .samplerAnisotropy = VK_TRUE };

        VkDeviceCreateInfo createInfo {
            .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
            .pNext = &enabledVk13Features,
            .queueCreateInfoCount = 1,
            .pQueueCreateInfos = &queueCreateInfo,
            .enabledExtensionCount = static_cast<uint32_t>(deviceExtensions.size()),
            .ppEnabledExtensionNames = deviceExtensions.data(),
            .pEnabledFeatures = &enabledVk10Features
        };

        VkResult res = vkCreateDevice(ctx_.physicalDeviceInfo.physicalDevice, 
            &createInfo, nullptr, &ctx_.device);
        chk(res, "vkCreateDevice");
        volkLoadDevice(ctx_.device);
        std::cout << "Vulkan device created\n";

    } catch(const std::exception& e) {
        throw std::runtime_error(std::string("failed to create vulkan debug handler: ") + e.what());
    }
}

void VulkRenderer::createVMA() {
    VmaAllocatorCreateInfo vmaAllocInfo {
        .flags = VMA_ALLOCATOR_CREATE_BUFFER_DEVICE_ADDRESS_BIT | VMA_ALLOCATOR_CREATE_EXT_MEMORY_BUDGET_BIT,
        .physicalDevice = ctx_.physicalDeviceInfo.physicalDevice,
        .device = ctx_.device,
        .instance = ctx_.instance,
    };
    VmaVulkanFunctions vmaFuncInfo {};
    vmaImportVulkanFunctionsFromVolk(&vmaAllocInfo, &vmaFuncInfo);

    vmaAllocInfo.pVulkanFunctions = &vmaFuncInfo;

    VkResult res = vmaCreateAllocator(&vmaAllocInfo, &ctx_.vmaAllocator);
    chk(res, "Create Vulkan VMA");

    std::cout << "Vulkan vma created\n";
}

void VulkRenderer::createSwapchain() {
    if(vulkSwapchain_) { return; }
    try {
        vulkSwapchain_ = std::make_unique<VulkSwapchain>(ctx_, width_, height_);
        std::cout << "Vulkan swapchain created\n";
    } catch(const std::exception& e) {
        throw std::runtime_error(std::string("failed to create vulkan swapchain: ") + e.what());
    }
}

void VulkRenderer::recreateSwapchain() {
    int width = 0, height = 0;
    do {
        glfwGetFramebufferSize(window_, &width, &height);
        glfwWaitEvents();
    } while(width == 0 || height == 0);

    width_ = width;
    height_ = height;
    frameIndex_ = 0;

    waitIdle();
    if(depthEnabled) { destroyDepthImage(); }
    destroySwapchain();
    createSwapchain();
    if(depthEnabled) { createDepthImage(); }
}

void VulkRenderer::createQueue() {
    try {
        vkGetDeviceQueue(ctx_.device, ctx_.queueIndices.graphicsFamily, 
            0, &ctx_.queueIndices.graphicsQueue);
        
        VkResult res = vkGetSwapchainImagesKHR(ctx_.device, 
            vulkSwapchain_->getSwapchain(), &swapchainImageCount_, NULL);
        chk(res, "vkGetSwapchainImagesKHR");

        VkSemaphoreCreateInfo semaphoreInfo { 
            .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO 
        };
        VkFenceCreateInfo fenceInfo { 
            .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO, 
            .flags = VK_FENCE_CREATE_SIGNALED_BIT 
        };

        imageAvailableSemaphores_.resize(swapchainImageCount_);
        renderFinishedSemaphores_.resize(swapchainImageCount_);
        inFlightFences_.resize(swapchainImageCount_);

        for(uint32_t i = 0; i < swapchainImageCount_; i++) {
            VkResult res = vkCreateSemaphore(ctx_.device, &semaphoreInfo, 
                nullptr, &imageAvailableSemaphores_[i]);
            chk(res, "vkCreateSemaphore");
            res = vkCreateSemaphore(ctx_.device, &semaphoreInfo, 
                nullptr, &renderFinishedSemaphores_[i]);
            chk(res, "vkCreateSemaphore (2)");
            res = vkCreateFence(ctx_.device, &fenceInfo, 
                nullptr, &inFlightFences_[i]);
            chk(res, "vkCreateFence");
        }
        
        imagesInFlight_.resize(swapchainImageCount_);
        std::cout << "Vulkan queue created\n";
    } catch(const std::exception& e) {
        throw std::runtime_error(std::string("failed to create vulkan queue: ") + e.what());
    }   
}

void VulkRenderer::createDepthImage() {
    std::vector<VkFormat> depthFormatList{ VK_FORMAT_D32_SFLOAT_S8_UINT, VK_FORMAT_D24_UNORM_S8_UINT };
    for(VkFormat& format : depthFormatList) {
        VkFormatProperties2 formatProperties { 
            .sType = VK_STRUCTURE_TYPE_FORMAT_PROPERTIES_2 
        };
        vkGetPhysicalDeviceFormatProperties2(
            ctx_.physicalDeviceInfo.physicalDevice, format, &formatProperties);
        if (formatProperties.formatProperties.optimalTilingFeatures & 
            VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT) {
            ctx_.physicalDeviceInfo.depthFormat = format;
            break;
        }
    }

    uint32_t swapchainImageCount = vulkSwapchain_->getSwapchainImageCount();
    depthImages_.resize(swapchainImageCount);
    for(int i = 0; i < swapchainImageCount; i++) {
        depthImages_[i] = VulkResourceUtils::createVulkImage(ctx_.device, ctx_.vmaAllocator, width_, height_, 
            ctx_.physicalDeviceInfo.depthFormat, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, 1, 1,
            VMA_MEMORY_USAGE_AUTO, VK_IMAGE_VIEW_TYPE_2D, VK_IMAGE_ASPECT_DEPTH_BIT);
    }
}


        
void VulkRenderer::destroyInstance() {
    if(!ctx_.instance) {
        throw std::runtime_error("failed destroying vulkan instance that doesn't exist");
    }
    vkDestroyInstance(ctx_.instance, nullptr);
    volkFinalize();
    ctx_.instance = nullptr;
}

void VulkRenderer::destroyDebug() {
    if(!vulkDebug_) {
        throw std::runtime_error("failed destroying vulkan debug handler that doesn't exist");
    }
    vulkDebug_ = nullptr;
}

void VulkRenderer::destroySurface() {
    if(!ctx_.surface) {
        throw std::runtime_error("failed destroying vulkan surface that doesn't exist");
    }
    vkDestroySurfaceKHR(ctx_.instance, ctx_.surface, nullptr);
    ctx_.surface = nullptr;
}

void VulkRenderer::destroyDevice() {
    if(!ctx_.device) {
        throw std::runtime_error("failed destroying vulkan device that doesn't exist");
    }
    vkDestroyDevice(ctx_.device, nullptr);
}
     
void VulkRenderer::destroyVMA() {
    if(!ctx_.vmaAllocator) {
        throw std::runtime_error("failed destroying vulkan vma allocator that doesn't exist");
    }
    vmaDestroyAllocator(ctx_.vmaAllocator);
    ctx_.vmaAllocator = nullptr;
}

void VulkRenderer::destroySwapchain() {
    if(!vulkSwapchain_) {
        throw std::runtime_error("failed destroying vulkan swapchain that doesn't exist");
    }
    vulkSwapchain_= nullptr;
}

void VulkRenderer::destroyQueue() {
    for(uint16_t i = 0; i < swapchainImageCount_; i++) {
        vkDestroySemaphore(ctx_.device, imageAvailableSemaphores_[i], nullptr);
        vkDestroySemaphore(ctx_.device, renderFinishedSemaphores_[i], nullptr);
        vkDestroyFence(ctx_.device, inFlightFences_[i], nullptr);
    }
    imageAvailableSemaphores_.clear();
    renderFinishedSemaphores_.clear();
    inFlightFences_.clear();
    imagesInFlight_.clear();
    swapchainImageCount_ = 0;
}

void VulkRenderer::destroyDepthImage() {
    for(VulkImage& depthImage : depthImages_) {
        VulkResourceUtils::destroyVulkImage(depthImage, ctx_.device, ctx_.vmaAllocator);
    }
    depthImages_.clear();
}

bool VulkRenderer::checkValidationLayerSupport() {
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

std::vector<const char*> VulkRenderer::getRequiredExtensions() {
    uint32_t glfwExtensionCount = 0;
    const char** glfwExtensions;
    glfwExtensions = glfwGetRequiredInstanceExtensions(&glfwExtensionCount);

    std::vector<const char*> extensions(glfwExtensions, glfwExtensions + glfwExtensionCount);

    if (enableValidationLayers) {
        extensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
    }
    return extensions;
}