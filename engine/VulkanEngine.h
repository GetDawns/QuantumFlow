#pragma once
#define GLFW_INCLUDE_VULKAN
#include <GLFW/glfw3.h>
#include <vulkan/vulkan.h>
#include <string>
#include <vector>
#include "ui/App.h"

class VulkanEngine
{
public:
    std::string demo; // optional example state to open with, see App::loadDemo
    int qubits = 3;

    void init();
    void run();
    void cleanup();

private:
    void initWindow();
    void initVulkan();
    void initSwapchain();
    void recreateSwapchain();
    void initCommands();
    void initSyncStructures();
    void initImGui();
    void draw();
    static void framebufferResizeCallback(GLFWwindow* win, int width, int height);

    bool isInitialized = false;
    App app;
    float lastTime = 0.0f;

    GLFWwindow* window = nullptr;
    VkInstance instance = VK_NULL_HANDLE;
    VkDebugUtilsMessengerEXT debugMessenger = VK_NULL_HANDLE;
    VkPhysicalDevice physicalDevice = VK_NULL_HANDLE;
    VkDevice device = VK_NULL_HANDLE;
    VkSurfaceKHR surface = VK_NULL_HANDLE;
    VkSwapchainKHR swapchain = VK_NULL_HANDLE;
    VkQueue graphicsQueue = VK_NULL_HANDLE;
    uint32_t graphicsQueueFamily = 0;
    VkCommandPool commandPool = VK_NULL_HANDLE;
    VkCommandBuffer mainCommandBuffer = VK_NULL_HANDLE;
    VkSemaphore presentSemaphore = VK_NULL_HANDLE;
    std::vector<VkSemaphore> renderSemaphores; // one per swapchain image, see initSyncStructures()
    VkFence renderFence = VK_NULL_HANDLE;
    std::vector<VkImage> swapchainImages;
    std::vector<VkImageView> swapchainImageViews;
    VkFormat swapchainImageFormat = VK_FORMAT_UNDEFINED;
    VkExtent2D windowExtent{ 0, 0 }; // actual swapchain extent, see initSwapchain()
    bool framebufferResized = false;
    VkDescriptorPool imguiPool = VK_NULL_HANDLE;
};
