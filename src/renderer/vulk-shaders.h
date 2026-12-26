#pragma once
#include "..\utils\vulkan-headers.h"
#include "..\utils\types.h"
#include "slang/slang.h"
#include "slang/slang-com-ptr.h"

namespace {
    Slang::ComPtr<slang::IGlobalSession> slangGlobalSession_;
    Slang::ComPtr<slang::ISession> slangSession_;
}

void initSlang();

inline VkShaderModule createShaderModule(VkDevice device, const std::string& name, const std::string& filePath);

inline void destroyShaderModule(VkDevice device, VkShaderModule module);