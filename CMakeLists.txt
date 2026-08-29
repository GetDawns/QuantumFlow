cmake_minimum_required(VERSION 3.20)
project(QuantumFlow)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(MSVC)
    add_compile_options(/W4)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

find_package(Vulkan REQUIRED)
find_package(glfw3 REQUIRED)

add_subdirectory(third_party/vk-bootstrap)

set(IMGUI_DIR third_party/imgui)
set(IMGUI_SOURCES
    ${IMGUI_DIR}/imgui.cpp
    ${IMGUI_DIR}/imgui_draw.cpp
    ${IMGUI_DIR}/imgui_tables.cpp
    ${IMGUI_DIR}/imgui_widgets.cpp
    ${IMGUI_DIR}/backends/imgui_impl_glfw.cpp
    ${IMGUI_DIR}/backends/imgui_impl_vulkan.cpp
)

add_executable(quantumflow
    main.cpp
    quantum/QuantumRegister.cpp
    quantum/Gate.cpp
    algorithms/Grover.cpp
    engine/VulkanEngine.cpp
    engine/ParticleSystem.cpp
    ${IMGUI_SOURCES}
)

target_include_directories(quantumflow PRIVATE
    ${CMAKE_SOURCE_DIR}
    ${IMGUI_DIR}
    ${IMGUI_DIR}/backends
)

target_link_libraries(quantumflow PRIVATE
    Vulkan::Vulkan
    glfw
    vk-bootstrap::vk-bootstrap
)