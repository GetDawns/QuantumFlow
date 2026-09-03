#pragma once
#define GLFW_INCLUDE_VULKAN
#include <GLFW/glfw3.h>
#include <vulkan/vulkan.h>
#include <string>
#include <vector>
#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_vulkan.h"
#include "quantum/QuantumRegister.h"
#include "quantum/Gate.h"
#include "algorithms/Grover.h"
#include "engine/ParticleSystem.h"

class VulkanEngine
{
public:
    bool isInitialized = false;
    int frameNumber = 0;
    QuantumRegister* qreg = nullptr;
    int groverTarget = 6;
    int numQubits = 3;

    GLFWwindow* window = nullptr;
    VkInstance instance = VK_NULL_HANDLE;
    VkDebugUtilsMessengerEXT debugMessenger = VK_NULL_HANDLE;
    VkPhysicalDevice physicalDevice = VK_NULL_HANDLE;
    VkDevice device = VK_NULL_HANDLE;
    VkSurfaceKHR surface = VK_NULL_HANDLE;
    VkSwapchainKHR swapchain = VK_NULL_HANDLE;
    VkQueue graphicsQueue = VK_NULL_HANDLE;
    uint32_t graphicsQueueFamily = 0;
    VkRenderPass renderPass = VK_NULL_HANDLE;
    VkCommandPool commandPool = VK_NULL_HANDLE;
    VkCommandBuffer mainCommandBuffer = VK_NULL_HANDLE;
    VkSemaphore presentSemaphore = VK_NULL_HANDLE;
    std::vector<VkSemaphore> renderSemaphores; // one per swapchain image, see draw()
    VkFence renderFence = VK_NULL_HANDLE;
    std::vector<VkImage> swapchainImages;
    std::vector<VkImageView> swapchainImageViews;
    std::vector<VkFramebuffer> framebuffers;
    VkFormat swapchainImageFormat;
    VkExtent2D windowExtent{ 1920, 1080 }; // actual swapchain extent, not a request - see initSwapchain()
    bool framebufferResized = false;
    ParticleSystem particleSystem;
    float lastTime = 0.0f;
    bool showExplanation = false;

    void init();
    void run();
    void cleanup();

private:
    void initWindow();
    void initVulkan();
    void initSwapchain();
    void recreateSwapchain();
    void mainLoop();
    void initCommands();
    void initSyncStructures();
    void draw();
    void applyTheme();
    VkDescriptorPool imguiPool = VK_NULL_HANDLE;
    void initImGui();
    static void framebufferResizeCallback(GLFWwindow* win, int width, int height);
};