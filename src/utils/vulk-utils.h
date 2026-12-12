#pragma once
#include "vulkan-headers.h"

#include <vector>
#include <stdexcept>
#include <fstream>
#include <iostream>

std::vector<char> readFile(const std::string& filename);

inline void chk(bool result) {
    if (result != VK_SUCCESS) {
		std::cerr << "Vulkan call returned an error (" << result << ")\n";
		exit(result);
	}
}