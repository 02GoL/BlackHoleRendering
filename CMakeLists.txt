
cmake_minimum_required(VERSION 3.24)
set(NAME main)
project(${NAME}
    VERSION 1.0
    LANGUAGES C CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Vulkan REQUIRED)

set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)

add_subdirectory(libs/glfw)
add_subdirectory(libs/glm)
add_subdirectory(libs/volk)

set(IMGUI_DIR ${CMAKE_CURRENT_SOURCE_DIR}/libs/imgui)
add_library(imgui STATIC
    ${IMGUI_DIR}/imgui.cpp
    ${IMGUI_DIR}/imgui_demo.cpp
    ${IMGUI_DIR}/imgui_draw.cpp
    ${IMGUI_DIR}/imgui_tables.cpp
    ${IMGUI_DIR}/imgui_widgets.cpp
    ${IMGUI_DIR}/backends/imgui_impl_glfw.cpp
    ${IMGUI_DIR}/backends/imgui_impl_vulkan.cpp
)

target_include_directories(imgui PUBLIC
    ${IMGUI_DIR}
    ${IMGUI_DIR}/backends
)

target_compile_definitions(imgui PRIVATE
    IMGUI_IMPL_VULKAN_USE_VOLK
    VK_NO_PROTOTYPES
)

target_link_libraries(imgui PUBLIC
    volk
    glfw
)

set(VMA_DIR ${CMAKE_CURRENT_SOURCE_DIR}/libs/vma)
add_library(VMA INTERFACE)
target_include_directories(VMA INTERFACE
    ${VMA_DIR}/include
)

find_library(Slang_LIBRARY NAMES slang slang-compiler HINTS "$ENV{VULKAN_SDK}/lib" REQUIRED)

add_executable(${PROJECT_NAME}
    src/core/vulk-debug.cpp
    src/core/vulk-window.cpp

    src/renderer/vulk-command-handler.cpp
    src/renderer/vulk-descriptor-allocator.cpp
    src/renderer/vulk-device.cpp
    src/renderer/vulk-renderer.cpp
    src/renderer/vulk-shaders.cpp
    src/renderer/vulk-swapchain.cpp

    src/utils/vulk-utils.cpp
    src/main.cpp
)

target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(${PROJECT_NAME} PRIVATE
    Vulkan::Vulkan
    volk
    glfw
    glm::glm
    VMA
    ${Slang_LIBRARY}
    imgui
)

target_compile_definitions(${PROJECT_NAME} PRIVATE
    GLM_FORCE_RADIANS
    GLM_FORCE_DEPTH_ZERO_TO_ONE
    VK_NO_PROTOTYPES
)
