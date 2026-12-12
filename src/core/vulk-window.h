#pragma once

#include "..\utils\vulkan-headers.h"
#include <stdexcept>

class VulkWindow {
    static void framebufferResizeCallback(GLFWwindow* window, int width, int height) {
        auto app = reinterpret_cast<VulkWindow*>(glfwGetWindowUserPointer(window));
        app->resized_ = true;
    }

    public:
        VulkWindow(uint32_t width, uint32_t height, const char* name);
        ~VulkWindow();

        bool shouldClose() { return !window_ || glfwWindowShouldClose(window_); }
        bool isResized() { return resized_; }
        GLFWwindow* getWindow() { return window_; }
        

    private:
        GLFWwindow* window_ = nullptr;
        bool resized_ = false;

        
};