#pragma once
#include "vulkan-headers.h"
#include <vector>
#include <glm/glm.hpp>

static constexpr uint32_t MAXFRAMESINFLIGHT_ = 2;
static constexpr uint32_t MAXCOLORFORMATSATTACHMENTS = 1;

struct QueueFamilyIndices {
    const static uint32_t INVALID = 0xFFFFFFFF;
    uint32_t graphicsFamily = INVALID;
    uint32_t presentFamily = INVALID;

    VkQueue graphicsQueue = VK_NULL_HANDLE;
    VkQueue presentQueue = VK_NULL_HANDLE;

    bool isComplete() {
        return graphicsFamily != INVALID && presentFamily != INVALID;
    }
};

struct VulkContext {
    VkInstance instance = nullptr;
    VkDebugUtilsMessengerEXT debugMessenger = nullptr;
    VkSurfaceKHR surface = nullptr;

    VkPhysicalDevice physicalDevice = nullptr;
    VkDevice device = nullptr;

    QueueFamilyIndices queueIndices;

    VmaAllocator vmaAllocator = nullptr;
};

struct SwapChainSupportDetails {
    VkSurfaceCapabilitiesKHR capabilities;
    std::vector<VkSurfaceFormatKHR> formats;
    std::vector<VkPresentModeKHR> presentModes;
};


// struct VulkTexture {
//     VkImage image = nullptr;
// 	VkImageView imageView = nullptr;
// 	VmaAllocation vmaAllocation = nullptr;
// 	VkSampler sampler = nullptr;
//     VkFormat imageFormat = VK_FORMAT_UNDEFINED;
//     VkExtent2D extent = { 0, 0 };
// };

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