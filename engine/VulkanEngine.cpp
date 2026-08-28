#include "VulkanEngine.h"
#include <stdexcept>
#include <iostream>
#include "VkBootstrap.h"

void VulkanEngine::init()
{
    initWindow();
    initVulkan();
    initSwapchain();
    isInitialized = true;
}

void VulkanEngine::initWindow()
{
    glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_WAYLAND);
    glfwInit();
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);
    glfwWindowHint(GLFW_VISIBLE, GLFW_TRUE);
    glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_WAYLAND);

    window = glfwCreateWindow(1280, 720, "QuantumFlow", nullptr, nullptr);

    if (!window)
        throw std::runtime_error("Failed to create GLFW window");

    std::cout << "Window created\n";
}

void VulkanEngine::run()
{
    mainLoop();
}

void VulkanEngine::mainLoop()
{
    int frames = 0;
    while (!glfwWindowShouldClose(window))
    {
        glfwPollEvents();
        frames++;
        if (frames % 100 == 0)
            std::cout << "Frame: " << frames << "\n";
    }
    std::cout << "Loop exited after " << frames << " frames\n";
}

void VulkanEngine::cleanup()
{
    if (isInitialized)
    {
        vkDestroySwapchainKHR(device, swapchain, nullptr);
        vkDestroyDevice(device, nullptr);
        vkDestroySurfaceKHR(instance, surface, nullptr);
        glfwDestroyWindow(window);
        glfwTerminate();
    }
}

void VulkanEngine::initVulkan()
{
    vkb::InstanceBuilder builder;
    auto inst_ret = builder
        .set_app_name("QuantumFlow")
        .request_validation_layers(true)
        .use_default_debug_messenger()
        .require_api_version(1, 3, 0)
        .build();

    vkb::Instance vkb_inst = inst_ret.value();
    instance = vkb_inst.instance;

    glfwCreateWindowSurface(instance, window, nullptr, &surface);

    vkb::PhysicalDeviceSelector selector{ vkb_inst };
    vkb::PhysicalDevice physDevice = selector
        .set_minimum_version(1, 3)
        .set_surface(surface)
        .select()
        .value();

    vkb::DeviceBuilder deviceBuilder{ physDevice };
    vkb::Device vkbDevice = deviceBuilder.build().value();

    device = vkbDevice.device;
    physicalDevice = physDevice.physical_device;
    graphicsQueue = vkbDevice.get_queue(vkb::QueueType::graphics).value();
    graphicsQueueFamily = vkbDevice.get_queue_index(vkb::QueueType::graphics).value();

    std::cout << "Vulkan initialized\n";
}

void VulkanEngine::initSwapchain()
{
    vkb::SwapchainBuilder swapchainBuilder{ physicalDevice, device, surface };
    vkb::Swapchain vkbSwapchain = swapchainBuilder
        .use_default_format_selection()
        .set_desired_present_mode(VK_PRESENT_MODE_FIFO_KHR)
        .set_desired_extent(1280, 720)
        .build()
        .value();

    swapchain = vkbSwapchain.swapchain;

    std::cout << "Swapchain created\n";
}
