cmake_minimum_required(VERSION 3.20)
project(QuantumFlow)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_compile_options(-Wall -Wextra -Wpedantic)

find_package(Vulkan REQUIRED)
find_package(SDL2 REQUIRED)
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
    ${SDL2_INCLUDE_DIRS}
)

target_link_libraries(quantumflow PRIVATE
    Vulkan::Vulkan
    ${SDL2_LIBRARIES}
    vk-bootstrap::vk-bootstrap
)
