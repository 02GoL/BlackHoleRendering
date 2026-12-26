#pragma once
#include "vulkan-headers.h"
#include <vector>
#include <glm/glm.hpp>

constexpr uint32_t MAXFRAMESINFLIGHT_ = 2;
constexpr uint32_t MAXCOLORFORMATSATTACHMENTS = 1;


struct SwapchainSupportDetails {
    VkSurfaceCapabilitiesKHR capabilities;
    std::vector<VkSurfaceFormatKHR> surfaceFormats;
    std::vector<VkPresentModeKHR> presentModes;
};

struct VulkDeviceInfo {
    VkPhysicalDevice physicalDevice = nullptr;
    VkPhysicalDeviceProperties2 devProperties;
    std::vector<VkQueueFamilyProperties2> queueFamilyProps;
	std::vector<VkBool32> queueSupportsPresent;
    SwapchainSupportDetails swapchainDetails;
    VkFormat depthFormat = VK_FORMAT_UNDEFINED; // remove or setup later
};

struct QueueFamilyIndices {
    uint32_t graphicsFamily = 0;
    VkQueue graphicsQueue = VK_NULL_HANDLE;
};

struct VulkContext {
    VkInstance instance = nullptr;
    VkDebugUtilsMessengerEXT debugMessenger = nullptr;
    VkSurfaceKHR surface = nullptr;

    VulkDeviceInfo physicalDeviceInfo;
    VkDevice device = nullptr;

    QueueFamilyIndices queueIndices;

    VmaAllocator vmaAllocator = nullptr;
};

struct VulkImage {
    VkImage image = nullptr;
    VkImageView imageView = nullptr;
    VkExtent3D extent = { 0, 0, 0 };
    VmaAllocation vmaAllocation = nullptr;
    
    VkFormat format = VK_FORMAT_UNDEFINED;
    VkImageLayout imageLayout = VK_IMAGE_LAYOUT_UNDEFINED;

    uint32_t mipLevels = 1;
    uint32_t arrayLayers = 1;
    VkImageViewType imageViewType = VK_IMAGE_VIEW_TYPE_2D;
};

struct VulkTexture {
    VulkImage vulkImage;
    VkSampler sampler = nullptr;

    VkDescriptorImageInfo descriptorInfo;

    VkImageUsageFlags usageFlags = 0;
};

struct VulkBuffer {
    VkBuffer buffer = nullptr;
    VmaAllocation allocation = nullptr;
    VmaAllocationInfo allocationInfo;
    VkDescriptorBufferInfo descriptor;
    VkDeviceAddress deviceAddress = 0;
    VkDeviceSize size = 0;
    VkBufferUsageFlags usageFlags = 0;

    // void bindData(void* data, VkDeviceSize size, VkDeviceSize offset=0) {
    //     if(!data) { return; }
    //     memcpy(((char*)allocationInfo.pMappedData) + offset, data, size);
    // }
};


struct Vertex {
    glm::vec3 position;
    glm::vec3 normal;
    glm::vec2 uv;
    glm::vec3 color;
};

struct Sphere {
    float radius;
    glm::vec3 pos;
    glm::vec3 colour;
};

struct Mesh {
    std::vector<Vertex> vertices;
    std::vector<uint16_t> indices;
    VkDeviceSize indexCount = 0;
    VkDeviceSize vertSize = 0;
    VkDeviceSize indSize = 0;
};

struct ShaderData {
    glm::mat4 projection;
    glm::mat4 view;
    glm::mat4 model;
    glm::vec4 lightPos { 0.0f, -10.0f, 10.0f, 0.0f };
    uint32_t selected{1};
};

struct Particle {
    glm::vec2 position;
    glm::vec2 velocity;
    glm::vec4 color;
};

struct ComputePushConstants {
    float deltaTime;
    uint32_t particleCount;
};

struct ComputeGeodesicPC {
    glm::vec2 resolution;
    float deltaTime;
};

struct CameraUBO {
    glm::mat4 model;
    glm::mat4 view;
    glm::mat4 proj;
    glm::vec4 pos;
};

struct CameraPushConstants {
    glm::mat4 viewProj; // Combined Projection * View
    glm::mat4 model;
};

struct RenderPipeDesc {
    VkShaderModule smShader = nullptr;

    const char* entryPointVert = "vertexMain";
    const char* entryPointTesc = "main";
    const char* entryPointTese = "main";
    const char* entryPointGeom = "main";
    const char* entryPointTask = "main";
    const char* entryPointMesh = "main";
    const char* entryPointFrag = "fragmentMain";

    uint32_t numColorAttachmentFormat = 0;
    VkFormat colorAttachmentFormat[MAXCOLORFORMATSATTACHMENTS] = {};
    VkFormat depthAttachmentFormat = VK_FORMAT_UNDEFINED;
    VkFormat stencilAttachmentFormat = VK_FORMAT_UNDEFINED;
};

struct RenderPipelineState {
    RenderPipeDesc desc;

    VkPipelineLayout pipelineLayout = VK_NULL_HANDLE;
    VkPipeline pipeline = VK_NULL_HANDLE;
};

struct VulkPipelineState {
    VkPipeline pipeline = nullptr;
    VkPipelineLayout pipelineLayout = nullptr;
};