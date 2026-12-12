#include "vulk-window.h"

VulkWindow::VulkWindow(uint32_t width, uint32_t height, const char* name) {
    glfwInit();
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    //glfwWindowHint(GLFW_RESIZABLE, GLFW_FALSE);
    window_ = glfwCreateWindow(width, height, name, nullptr, nullptr);
    glfwSetWindowUserPointer(window_, this);
    glfwSetFramebufferSizeCallback(window_, framebufferResizeCallback);

    if(!window_) {
        throw std::runtime_error("failed to create window");
    }
}

VulkWindow::~VulkWindow() {
    glfwDestroyWindow(window_);
    glfwTerminate();
}
