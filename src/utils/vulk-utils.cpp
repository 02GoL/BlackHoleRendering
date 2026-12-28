#include "vulk-utils.h"

std::vector<char> readFile(const std::string& filename) {
    std::ifstream file(filename, std::ios::ate | std::ios::binary);

    if (!file.is_open()) {
        throw std::runtime_error("failed to open file!");
    }

    size_t fileSize = (size_t) file.tellg();
    std::vector<char> buffer(fileSize);
    file.seekg(0);
    file.read(buffer.data(), fileSize);
    file.close();

    return buffer;
}

void chk(VkResult result) {
    if(result != VK_SUCCESS) {
		if(result < 0) {
			exit(result);
		}
	}
}

void chk(VkResult result, const std::string& message) {
    if(result != VK_SUCCESS) {
		std::cerr << "[vulkan] Error: " << message << " (" << result << ")\n";
		if(result < 0) {
			exit(result);
		}
	}
}

bool hasStencilComponent(VkFormat Format) {
	return ((Format == VK_FORMAT_D32_SFLOAT_S8_UINT) || 
		    (Format == VK_FORMAT_D24_UNORM_S8_UINT));
}

namespace VulkCommandUtils {
	void beginCommandBuffer(VkCommandBuffer commandBuffer, VkCommandBufferUsageFlags flags) {
		VkCommandBufferBeginInfo commandBufferBeginInfo {
			.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
			.flags = flags
		};

		VkResult res = vkResetCommandBuffer(commandBuffer, 0);
		chk(res, "vkResetCommandBuffer");
		res = vkBeginCommandBuffer(commandBuffer, &commandBufferBeginInfo);
		chk(res, "vkBeginCommandBuffer");
	}

	void endCommandBuffer(VkCommandBuffer commandBuffer) {
		VkResult res = vkEndCommandBuffer(commandBuffer);
		chk(res, "vkEndCommandBuffer");
	}

	void submitMemoryBarrier(
		VkCommandBuffer commandBuffer, 
		VkImage image,
		VkImageLayout oldLayout,
		VkImageLayout newLayout,
		VkPipelineStageFlags2 srcStageMask,
		VkPipelineStageFlags2 dstStageMask,
		VkImageAspectFlags aspectMask
	) {
		VkAccessFlags srcAccessMask = VK_ACCESS_2_NONE;
		VkAccessFlags dstAccessMask = VK_ACCESS_2_NONE;


		if(srcStageMask & (VK_PIPELINE_STAGE_VERTEX_SHADER_BIT |
			VK_PIPELINE_STAGE_TESSELLATION_CONTROL_SHADER_BIT |
			VK_PIPELINE_STAGE_TESSELLATION_EVALUATION_SHADER_BIT |
			VK_PIPELINE_STAGE_GEOMETRY_SHADER_BIT |
			VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT |
			VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT |
			VK_PIPELINE_STAGE_RAY_TRACING_SHADER_BIT_KHR)
		) {
			srcAccessMask |= VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT;
		}

		if(srcStageMask & VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT) {
			srcAccessMask |= VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
		}
		if(srcStageMask & VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT) {
			srcAccessMask |= VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT |
			VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
		}
		if(srcStageMask & VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT) {
			srcAccessMask |= VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
		}
		if(srcStageMask & VK_PIPELINE_STAGE_TRANSFER_BIT) {
			srcAccessMask |= VK_ACCESS_TRANSFER_READ_BIT | VK_ACCESS_TRANSFER_WRITE_BIT;
		}

		if(dstStageMask & (VK_PIPELINE_STAGE_VERTEX_SHADER_BIT |
			VK_PIPELINE_STAGE_TESSELLATION_CONTROL_SHADER_BIT |
			VK_PIPELINE_STAGE_TESSELLATION_EVALUATION_SHADER_BIT |
			VK_PIPELINE_STAGE_GEOMETRY_SHADER_BIT |
			VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT |
			VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT |
			VK_PIPELINE_STAGE_RAY_TRACING_SHADER_BIT_KHR)
		) {
			dstAccessMask |= VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT;
		}

		if(dstStageMask & VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT) {
			dstAccessMask |= VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
		}
		if(dstStageMask & VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT) {
			dstAccessMask |= VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT |
			VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
		}
		if(dstStageMask & VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT) {
			dstAccessMask |= VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
		}
		if(dstStageMask & VK_PIPELINE_STAGE_TRANSFER_BIT) {
			dstAccessMask |= VK_ACCESS_TRANSFER_READ_BIT | VK_ACCESS_TRANSFER_WRITE_BIT;
		}

		VkImageMemoryBarrier2 barrier = {
			.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
			.srcStageMask = srcStageMask,
			.srcAccessMask = srcAccessMask,
			.dstStageMask = dstStageMask,
			.dstAccessMask = dstAccessMask,
			.oldLayout = oldLayout,
			.newLayout = newLayout,
			.image = image,
			.subresourceRange = {
				.aspectMask = aspectMask,
				.baseMipLevel = 0,
				.levelCount = VK_REMAINING_MIP_LEVELS,
				.baseArrayLayer = 0,
				.layerCount = VK_REMAINING_ARRAY_LAYERS
			}
		};

		VkDependencyInfo barrierDependencyInfo {
			.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
			.imageMemoryBarrierCount = 1,
			.pImageMemoryBarriers = &barrier
		};
		vkCmdPipelineBarrier2(commandBuffer, &barrierDependencyInfo);
	}
};

namespace VulkResourceUtils {
	VkSampler createSampler(
		VkDevice device,
		VkFilter magFilter,
		VkFilter minFilter,
		VkSamplerAddressMode addressMode, 
		VkSamplerMipmapMode mipmapMode, 
		uint32_t mipLevels
	) {
		VkSamplerCreateInfo samplerInfo {
			.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
			.magFilter = magFilter,
			.minFilter = minFilter,
			.mipmapMode = mipmapMode,
			.addressModeU = addressMode,
			.addressModeV = addressMode,
			.addressModeW = addressMode,
			.mipLodBias = 0.0f,
			.anisotropyEnable = VK_FALSE,
			.maxAnisotropy = 1.0f,
			.compareEnable = VK_FALSE,
			.compareOp = VK_COMPARE_OP_ALWAYS,
			.minLod = 0.0f,
			.maxLod = static_cast<float>(mipLevels - 1),
			.borderColor = VK_BORDER_COLOR_INT_OPAQUE_BLACK,
			.unnormalizedCoordinates = VK_FALSE,
		};

		VkSampler sampler = VK_NULL_HANDLE;
		VkResult res = vkCreateSampler(device, &samplerInfo, nullptr, &sampler);
		chk(res, "vkCreateSampler");

		return sampler;
	}

	VulkImage createVulkImage(
		VkDevice device,
		VmaAllocator vmaAllocator,
		uint32_t width, 
		uint32_t height, 
		VkFormat format,
		VkImageUsageFlags usage,
		uint32_t mipLevels, 
		uint32_t arrayLayers,
		VmaMemoryUsage vmaUsage,
		VkImageViewType viewType,
		VkImageAspectFlags aspectMask
	) {
		VulkImage newVulkImage;
		newVulkImage.extent = { width, height, 1 };
		newVulkImage.format = format;
		newVulkImage.mipLevels = mipLevels;
		newVulkImage.arrayLayers = arrayLayers;
		newVulkImage.imageViewType = viewType;

		VkImageCreateInfo imageInfo {
			.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
			.pNext = nullptr,
			.flags = 0,
			.imageType = VK_IMAGE_TYPE_2D,
			.format = format,
			.extent = { width, height, 1 },
			.mipLevels = mipLevels,
			.arrayLayers = arrayLayers,
			.samples = VK_SAMPLE_COUNT_1_BIT,
			.tiling = VK_IMAGE_TILING_OPTIMAL,
			.usage = usage,
			.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
		};

		if(viewType == VK_IMAGE_VIEW_TYPE_CUBE || viewType == VK_IMAGE_VIEW_TYPE_CUBE_ARRAY) {
			if(arrayLayers < 6 || arrayLayers % 6 != 0) {
				throw std::runtime_error("Cubemap array layers must be a multiple of 6");
			}
			imageInfo.flags |= VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT;
		}

		VmaAllocationCreateInfo vmaAllocInfo {
			.flags = VMA_ALLOCATION_CREATE_DEDICATED_MEMORY_BIT,
			.usage = vmaUsage
		};

		VkResult res = vmaCreateImage(vmaAllocator, &imageInfo, &vmaAllocInfo, 
			&newVulkImage.image, &newVulkImage.vmaAllocation, nullptr);
		chk(res, "vmaCreateImage");

		if(newVulkImage.format == VK_FORMAT_D32_SFLOAT || newVulkImage.format == VK_FORMAT_D16_UNORM ||
			newVulkImage.format == VK_FORMAT_X8_D24_UNORM_PACK32) {
			aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;
		} else if(newVulkImage.format == VK_FORMAT_D24_UNORM_S8_UINT || newVulkImage.format == VK_FORMAT_D32_SFLOAT_S8_UINT || 
			newVulkImage.format == VK_FORMAT_D16_UNORM_S8_UINT) {
			aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT;
		}

		VkImageViewCreateInfo imageViewInfo = {
			.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
			.image = newVulkImage.image,
			.viewType = viewType,
			.format = newVulkImage.format,
			.subresourceRange = {
				.aspectMask = aspectMask,
				.baseMipLevel = 0,
				.levelCount = newVulkImage.mipLevels,
				.baseArrayLayer = 0,
				.layerCount = newVulkImage.arrayLayers
			} 
		};

		res = vkCreateImageView(device, &imageViewInfo, nullptr, &newVulkImage.imageView);
		chk(res, "vkCreateImageView");

		return newVulkImage;
	}

	VulkTexture createVulkTexture(
		VkDevice device,
		VmaAllocator vmaAllocator,
		uint32_t width, 
		uint32_t height, 
		VkFormat format, 
		VkImageUsageFlags usage, 
		uint32_t mipLevels, 
		uint32_t arrayLayers, 
		VmaMemoryUsage vmaUsage,
		VkImageViewType viewType,
		VkImageAspectFlags aspectMask
	) {
		VulkTexture newVulkTexture;
		newVulkTexture.usageFlags = usage;
		newVulkTexture.vulkImage = VulkResourceUtils::createVulkImage(device, vmaAllocator, 
			width, height, format, usage, mipLevels, arrayLayers, vmaUsage, viewType, aspectMask);
		newVulkTexture.sampler = VulkResourceUtils::createSampler(device, VK_FILTER_LINEAR, 
			VK_FILTER_LINEAR, VK_SAMPLER_ADDRESS_MODE_REPEAT, VK_SAMPLER_MIPMAP_MODE_LINEAR, 0.0f);
		newVulkTexture.descriptorInfo.imageView = newVulkTexture.vulkImage.imageView;
		newVulkTexture.descriptorInfo.imageLayout = newVulkTexture.vulkImage.imageLayout; 
		newVulkTexture.descriptorInfo.sampler = newVulkTexture.sampler;

		return newVulkTexture;
	}

	VulkBuffer createVulkBuffer(
		VkDevice device,
		VmaAllocator vmaAllocator,
		uint32_t allocSize, 
		VkBufferUsageFlags usage, 
		VmaMemoryUsage memoryUsage
	) {
		VulkBuffer newBuffer;
            newBuffer.size = allocSize;
            newBuffer.usageFlags = usage;

            VkBufferCreateInfo bufferInfo {
                .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
                .size = allocSize,
                .usage = usage,
                .sharingMode = VK_SHARING_MODE_EXCLUSIVE
            };

            if(usage & VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT) {
                bufferInfo.usage |= VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;
            }

            VmaAllocationCreateInfo vmaAllocInfo {
                .flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | 
                        VMA_ALLOCATION_CREATE_HOST_ACCESS_ALLOW_TRANSFER_INSTEAD_BIT | 
                        VMA_ALLOCATION_CREATE_MAPPED_BIT,
                .usage = memoryUsage
            };

            VkResult res = vmaCreateBuffer(vmaAllocator, &bufferInfo, &vmaAllocInfo, &newBuffer.buffer, 
                                &newBuffer.allocation, &newBuffer.allocationInfo);
            chk(res, "vmaCreateBuffer");

            newBuffer.descriptor.buffer = newBuffer.buffer;
            newBuffer.descriptor.offset = 0;
            newBuffer.descriptor.range = allocSize;

            if(usage & VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT) {
                VkBufferDeviceAddressInfo deviceAddressInfo { 
                    .sType = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO,
                    .buffer = newBuffer.buffer
                };
                newBuffer.deviceAddress = vkGetBufferDeviceAddress(device, &deviceAddressInfo);
            }

            return newBuffer;
	}

	void destroySampler(VkSampler& sampler, VkDevice device) {
		vkDestroySampler(device, sampler, nullptr);
		sampler = nullptr;
	}

	void destroyVulkTexture(VulkTexture& vulkTexture, VkDevice device,  VmaAllocator vmaAllocator) {
		destroyVulkImage(vulkTexture.vulkImage, device, vmaAllocator);
		destroySampler(vulkTexture.sampler, device);
		vulkTexture = {};
	}

	void destroyVulkImage(VulkImage& vulkImage, VkDevice device, VmaAllocator vmaAllocator) {
		vkDestroyImageView(device, vulkImage.imageView, nullptr);
		vmaDestroyImage(vmaAllocator, vulkImage.image, vulkImage.vmaAllocation);
		vulkImage.imageView = nullptr;
		vulkImage = {};
	}

	void destroyVulkBuffer(VulkBuffer& vulkBuffer, VmaAllocator vmaAllocator) {
		vmaDestroyBuffer(vmaAllocator, vulkBuffer.buffer, vulkBuffer.allocation);
    	vulkBuffer = {};
	}

	void bindData(VulkBuffer& vulkBuffer, void* data, VkDeviceSize size, VkDeviceSize offset) {
        if(!data) { return; }
        memcpy(((char*)vulkBuffer.allocationInfo.pMappedData) + offset, data, size);
    }
};