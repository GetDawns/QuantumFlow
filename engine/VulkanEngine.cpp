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
    SDL_Init(SDL_INIT_VIDEO);

    window = SDL_CreateWindow(
        "QuantumFlow",
        SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,
        1280,
        720,
        SDL_WINDOW_VULKAN | SDL_WINDOW_SHOWN
    );

    if (!window)
    {
        throw std::runtime_error("Failed to create SDL window");
    }

    std::cout << "Window created\n";
}

void VulkanEngine::run()
{
    mainLoop();
}

void VulkanEngine::mainLoop()
{
    SDL_Event e;
    bool running = true;
    while (running)
    {
        while (SDL_PollEvent(&e))
        {
            if (e.type == SDL_QUIT)
                running = false;
            if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_ESCAPE)
                running = false;
        }
    }
}

void VulkanEngine::cleanup()
{
    if (isInitialized)
    {
        SDL_DestroyWindow(window);
        SDL_Quit();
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

  SDL_Vulkan_CreateSurface(window, instance, &surface);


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

  std::cout << "Vulkan started\n";
}

void VulkanEngine::initSwapchain()
{
    // next step
}
