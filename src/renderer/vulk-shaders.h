#pragma once
#include "..\utils\vulkan-headers.h"
#include "..\utils\types.h"
#include "slang/slang.h"
#include "slang/slang-com-ptr.h"

namespace {
    Slang::ComPtr<slang::IGlobalSession> slangGlobalSession_;
    Slang::ComPtr<slang::ISession> slangSession_;
}

void initSlang() {
    slang::createGlobalSession(slangGlobalSession_.writeRef());
    auto slangTargets = std::to_array<slang::TargetDesc>({{
        .format = SLANG_SPIRV, 
        .profile = slangGlobalSession_->findProfile("spirv_1_4") 
    }});
    auto slangOptions = std::to_array<slang::CompilerOptionEntry>({{ 
        slang::CompilerOptionName::EmitSpirvDirectly, 
        {slang::CompilerOptionValueKind::Int, 1} 
    }});
    slang::SessionDesc slangSessionDesc = { 
        .targets = slangTargets.data(), 
        .targetCount = SlangInt(slangTargets.size()), 
        .defaultMatrixLayoutMode = SLANG_MATRIX_LAYOUT_COLUMN_MAJOR, 
        .compilerOptionEntries = slangOptions.data(), 
        .compilerOptionEntryCount = uint32_t(slangOptions.size()) 
    };
    slangGlobalSession_->createSession(slangSessionDesc, slangSession_.writeRef());
}

inline VkShaderModule createShaderModule(VkDevice device, const std::string& name, const std::string& filePath) {
	Slang::ComPtr<slang::IModule> slangModule { 
        slangSession_->loadModuleFromSource(name.c_str(), filePath.c_str(), nullptr, nullptr) 
    };
	Slang::ComPtr<ISlangBlob> spirv;
	slangModule->getTargetCode(0, spirv.writeRef());
    if(!spirv) {
        throw std::runtime_error("SPIR-V blob is null");
    }
	VkShaderModuleCreateInfo createInfo { 
        .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, 
        .codeSize = spirv->getBufferSize(), 
        .pCode = (uint32_t*)spirv->getBufferPointer() 
    };
    VkShaderModule shaderModule;
    if(vkCreateShaderModule(device, &createInfo, nullptr, &shaderModule) != VK_SUCCESS) {
        throw std::runtime_error("failed to create shader module: " + filePath);
    }
    return shaderModule;
}

inline void destroyShaderModule(VkDevice device, VkShaderModule module) {
    vkDestroyShaderModule(device, module, nullptr);
}