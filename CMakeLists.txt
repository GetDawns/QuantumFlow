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

add_executable(quantumflow
    main.cpp
    quantum/QuantumRegister.cpp
    quantum/Gate.cpp
    algorithms/Grover.cpp
    engine/VulkanEngine.cpp
)

target_include_directories(quantumflow PRIVATE 
    ${CMAKE_SOURCE_DIR}
)

target_link_libraries(quantumflow PRIVATE
    Vulkan::Vulkan
    glfw
    vk-bootstrap::vk-bootstrap
)
