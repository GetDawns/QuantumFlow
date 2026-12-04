cmake_minimum_required(VERSION 3.20)
project(QuantumFlow CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(MSVC)
    add_compile_options(/W4 /utf-8)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# simulator core, no graphics, shared by the app and the tests
add_library(qf_core STATIC
    quantum/QuantumRegister.cpp
    quantum/Simulator.cpp
    algorithms/Algorithms.cpp
)
target_include_directories(qf_core PUBLIC ${CMAKE_SOURCE_DIR})

enable_testing()
add_executable(qf_tests tests/test_quantum.cpp)
target_link_libraries(qf_tests PRIVATE qf_core)
add_test(NAME quantum COMMAND qf_tests)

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
    engine/VulkanEngine.cpp
    engine/ParticleSystem.cpp
    ui/App.cpp
    ui/Theme.cpp
    ${IMGUI_SOURCES}
)

target_include_directories(quantumflow PRIVATE
    ${IMGUI_DIR}
    ${IMGUI_DIR}/backends
)

target_link_libraries(quantumflow PRIVATE
    qf_core
    Vulkan::Vulkan
    glfw
    vk-bootstrap::vk-bootstrap
)

# no console window behind the app on Windows
if(WIN32)
    set_target_properties(quantumflow PROPERTIES WIN32_EXECUTABLE $<CONFIG:Release>)
    if(MSVC)
        target_link_options(quantumflow PRIVATE $<$<CONFIG:Release>:/ENTRY:mainCRTStartup>)
    endif()
endif()
