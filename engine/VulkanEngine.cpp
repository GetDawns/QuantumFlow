#include "VulkanEngine.h"
#include <algorithm>
#include <iterator>
#include <stdexcept>
#include <string>
#include "VkBootstrap.h"
#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_vulkan.h"
#include "ui/Theme.h"

#ifdef NDEBUG
static constexpr bool kValidation = false;
#else
static constexpr bool kValidation = true;
#endif

void VulkanEngine::init()
{
    initWindow();
    initVulkan();
    initSwapchain();
    initCommands();
    initSyncStructures();
    initImGui();
    isInitialized = true;
    lastTime = (float)glfwGetTime();
}

void VulkanEngine::initWindow()
{
    if (!glfwInit())
        throw std::runtime_error("Failed to initialize GLFW");
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);

    // start at most of the monitor's work area instead of a fixed 1920x1080,
    // which overflows smaller laptop screens
    int wx = 0, wy = 0, ww = 1600, wh = 900;
    if (GLFWmonitor* monitor = glfwGetPrimaryMonitor())
        glfwGetMonitorWorkarea(monitor, &wx, &wy, &ww, &wh);
    const int width = std::min(ww, std::max(1100, int(ww * 0.86)));
    const int height = std::min(wh, std::max(700, int(wh * 0.86)));

    window = glfwCreateWindow(width, height, "QuantumFlow", nullptr, nullptr);
    if (!window)
    {
        const char* description = nullptr;
        glfwGetError(&description);
        throw std::runtime_error(std::string("Failed to create GLFW window: ") + (description ? description : "unknown error"));
    }
#ifdef _WIN32
    glfwSetWindowPos(window, wx + (ww - width) / 2, wy + (wh - height) / 2);
#endif

    // tiling window managers (Hyprland, i3, sway...) routinely ignore the
    // requested size above and give us whatever fits their layout instead,
    // and can resize it again at any point - so everything downstream reads
    // the real framebuffer size rather than assuming the requested one
    glfwSetWindowUserPointer(window, this);
    glfwSetFramebufferSizeCallback(window, framebufferResizeCallback);
}

void VulkanEngine::framebufferResizeCallback(GLFWwindow* win, int, int)
{
    auto engine = reinterpret_cast<VulkanEngine*>(glfwGetWindowUserPointer(win));
    engine->framebufferResized = true;
}

void VulkanEngine::run()
{
    while (!glfwWindowShouldClose(window))
    {
        glfwPollEvents();
        draw();
    }
}

void VulkanEngine::cleanup()
{
    if (!isInitialized)
        return;
    vkDeviceWaitIdle(device);
    ImGui_ImplVulkan_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    vkDestroyDescriptorPool(device, imguiPool, nullptr);
    vkDestroyFence(device, renderFence, nullptr);
    vkDestroySemaphore(device, presentSemaphore, nullptr);
    for (auto sem : renderSemaphores)
        vkDestroySemaphore(device, sem, nullptr);
    vkDestroyCommandPool(device, commandPool, nullptr);
    for (auto view : swapchainImageViews)
        vkDestroyImageView(device, view, nullptr);
    vkDestroySwapchainKHR(device, swapchain, nullptr);
    vkDestroyDevice(device, nullptr);
    vkDestroySurfaceKHR(instance, surface, nullptr);
    vkb::destroy_debug_utils_messenger(instance, debugMessenger);
    vkDestroyInstance(instance, nullptr);
    glfwDestroyWindow(window);
    glfwTerminate();
    isInitialized = false;
}

void VulkanEngine::initVulkan()
{
    vkb::InstanceBuilder builder;
    auto inst_ret = builder
        .set_app_name("QuantumFlow")
        .request_validation_layers(kValidation)
        .use_default_debug_messenger()
        .require_api_version(1, 3, 0)
        .build();
    if (!inst_ret)
        throw std::runtime_error("Could not create a Vulkan 1.3 instance: " + inst_ret.error().message());

    vkb::Instance vkb_inst = inst_ret.value();
    instance = vkb_inst.instance;
    debugMessenger = vkb_inst.debug_messenger;

    if (glfwCreateWindowSurface(instance, window, nullptr, &surface) != VK_SUCCESS)
        throw std::runtime_error("Could not create a window surface");

    VkPhysicalDeviceVulkan13Features features13{};
    features13.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES;
    features13.dynamicRendering = VK_TRUE;

    vkb::PhysicalDeviceSelector selector{ vkb_inst };
    auto phys_ret = selector
        .set_minimum_version(1, 3)
        .set_required_features_13(features13)
        .set_surface(surface)
        .select();
    if (!phys_ret)
        throw std::runtime_error("No GPU with Vulkan 1.3 dynamic rendering found: " + phys_ret.error().message());

    vkb::DeviceBuilder deviceBuilder{ phys_ret.value() };
    auto dev_ret = deviceBuilder.build();
    if (!dev_ret)
        throw std::runtime_error("Could not create the Vulkan device: " + dev_ret.error().message());
    vkb::Device vkbDevice = dev_ret.value();

    device = vkbDevice.device;
    physicalDevice = phys_ret.value().physical_device;
    graphicsQueue = vkbDevice.get_queue(vkb::QueueType::graphics).value();
    graphicsQueueFamily = vkbDevice.get_queue_index(vkb::QueueType::graphics).value();
}

void VulkanEngine::initSwapchain()
{
    int w, h;
    glfwGetFramebufferSize(window, &w, &h);

    // UNORM, not the SRGB default: ImGui colours are already gamma-encoded,
    // and an SRGB target encodes them a second time, washing everything out
    vkb::SwapchainBuilder swapchainBuilder{ physicalDevice, device, surface };
    auto sc_ret = swapchainBuilder
        .set_desired_format({ VK_FORMAT_B8G8R8A8_UNORM, VK_COLOR_SPACE_SRGB_NONLINEAR_KHR })
        .add_fallback_format({ VK_FORMAT_R8G8B8A8_UNORM, VK_COLOR_SPACE_SRGB_NONLINEAR_KHR })
        .set_desired_present_mode(VK_PRESENT_MODE_FIFO_KHR)
        .set_desired_extent((uint32_t)w, (uint32_t)h)
        .build();
    if (!sc_ret)
        throw std::runtime_error("Could not create the swapchain: " + sc_ret.error().message());
    vkb::Swapchain vkbSwapchain = sc_ret.value();

    swapchain = vkbSwapchain.swapchain;
    swapchainImages = vkbSwapchain.get_images().value();
    swapchainImageViews = vkbSwapchain.get_image_views().value();
    swapchainImageFormat = vkbSwapchain.image_format;
    windowExtent = vkbSwapchain.extent; // what we actually got, may differ from w/h
}

void VulkanEngine::recreateSwapchain()
{
    // minimized window reports a 0x0 framebuffer - wait until it's usable again
    int w = 0, h = 0;
    glfwGetFramebufferSize(window, &w, &h);
    while (w == 0 || h == 0)
    {
        glfwGetFramebufferSize(window, &w, &h);
        glfwWaitEvents();
    }

    vkDeviceWaitIdle(device);

    for (auto sem : renderSemaphores)
        vkDestroySemaphore(device, sem, nullptr);
    renderSemaphores.clear();

    for (auto view : swapchainImageViews)
        vkDestroyImageView(device, view, nullptr);
    vkDestroySwapchainKHR(device, swapchain, nullptr);

    initSwapchain();

    VkSemaphoreCreateInfo semaphoreInfo{};
    semaphoreInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
    renderSemaphores.resize(swapchainImages.size());
    for (auto& sem : renderSemaphores)
        vkCreateSemaphore(device, &semaphoreInfo, nullptr, &sem);
}

void VulkanEngine::initCommands()
{
    VkCommandPoolCreateInfo commandPoolInfo{};
    commandPoolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    commandPoolInfo.queueFamilyIndex = graphicsQueueFamily;
    commandPoolInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    vkCreateCommandPool(device, &commandPoolInfo, nullptr, &commandPool);

    VkCommandBufferAllocateInfo cmdAllocInfo{};
    cmdAllocInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    cmdAllocInfo.commandPool = commandPool;
    cmdAllocInfo.commandBufferCount = 1;
    cmdAllocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    vkAllocateCommandBuffers(device, &cmdAllocInfo, &mainCommandBuffer);
}

void VulkanEngine::initSyncStructures()
{
    VkFenceCreateInfo fenceInfo{};
    fenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
    fenceInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT;
    vkCreateFence(device, &fenceInfo, nullptr, &renderFence);

    VkSemaphoreCreateInfo semaphoreInfo{};
    semaphoreInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
    vkCreateSemaphore(device, &semaphoreInfo, nullptr, &presentSemaphore);

    // renderSemaphore has to be per swapchain image, not shared - the present
    // engine can still be waiting on last frame's semaphore when we go to
    // signal it again for a different image, which the validation layer
    // (rightly) flags as a spec violation
    renderSemaphores.resize(swapchainImages.size());
    for (auto& sem : renderSemaphores)
        vkCreateSemaphore(device, &semaphoreInfo, nullptr, &sem);
}

void VulkanEngine::initImGui()
{
    VkDescriptorPoolSize poolSizes[] = {
        { VK_DESCRIPTOR_TYPE_SAMPLER, 1000 },
        { VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 1000 },
        { VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1000 },
    };

    VkDescriptorPoolCreateInfo poolInfo{};
    poolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    poolInfo.flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT;
    poolInfo.maxSets = 1000;
    poolInfo.poolSizeCount = (uint32_t)std::size(poolSizes);
    poolInfo.pPoolSizes = poolSizes;
    vkCreateDescriptorPool(device, &poolInfo, nullptr, &imguiPool);

    ImGui::CreateContext();

    // Windows reports DPI through the content scale and leaves the framebuffer
    // at window size, so the UI has to scale itself. Wayland and macOS scale
    // the framebuffer instead, and scaling again would double everything.
    float xscale = 1.0f, yscale = 1.0f;
    glfwGetWindowContentScale(window, &xscale, &yscale);
    int fbw, fbh, ww, wh;
    glfwGetFramebufferSize(window, &fbw, &fbh);
    glfwGetWindowSize(window, &ww, &wh);
    app.init(fbw == ww ? std::max(1.0f, xscale) : 1.0f, qubits);
    if (!demo.empty() && !app.loadDemo(demo))
        throw std::runtime_error("Unknown demo '" + demo + "'. Try grover, bell, qft or noise.");

    ImGui_ImplGlfw_InitForVulkan(window, true);

    ImGui_ImplVulkan_InitInfo initInfo{};
    initInfo.ApiVersion = VK_API_VERSION_1_3;
    initInfo.Instance = instance;
    initInfo.PhysicalDevice = physicalDevice;
    initInfo.Device = device;
    initInfo.QueueFamily = graphicsQueueFamily;
    initInfo.Queue = graphicsQueue;
    initInfo.DescriptorPool = imguiPool;
    initInfo.MinImageCount = 2;
    initInfo.ImageCount = (uint32_t)swapchainImages.size();
    initInfo.UseDynamicRendering = true;

    initInfo.PipelineInfoMain.PipelineRenderingCreateInfo.sType =
        VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO_KHR;
    initInfo.PipelineInfoMain.PipelineRenderingCreateInfo.colorAttachmentCount = 1;
    initInfo.PipelineInfoMain.PipelineRenderingCreateInfo.pColorAttachmentFormats =
        &swapchainImageFormat;

    ImGui_ImplVulkan_Init(&initInfo);
}

void VulkanEngine::draw()
{
    vkWaitForFences(device, 1, &renderFence, true, 1000000000);

    uint32_t swapchainImageIndex;
    VkResult acquireResult = vkAcquireNextImageKHR(device, swapchain, 1000000000, presentSemaphore, nullptr, &swapchainImageIndex);
    if (acquireResult == VK_ERROR_OUT_OF_DATE_KHR)
    {
        // fence is still signaled from last frame (never reset it below), so
        // next frame's wait above won't stall on it
        recreateSwapchain();
        return;
    }

    ImGui_ImplVulkan_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();
    const float now = (float)glfwGetTime();
    app.frame(now - lastTime);
    lastTime = now;
    ImGui::Render();

    vkResetFences(device, 1, &renderFence);
    vkResetCommandBuffer(mainCommandBuffer, 0);

    VkCommandBufferBeginInfo cmdBeginInfo{};
    cmdBeginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    cmdBeginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    vkBeginCommandBuffer(mainCommandBuffer, &cmdBeginInfo);

    VkImageMemoryBarrier imageBarrier{};
    imageBarrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    imageBarrier.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    imageBarrier.newLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    imageBarrier.image = swapchainImages[swapchainImageIndex];
    imageBarrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    imageBarrier.subresourceRange.levelCount = 1;
    imageBarrier.subresourceRange.layerCount = 1;
    imageBarrier.srcAccessMask = 0;
    imageBarrier.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;

    vkCmdPipelineBarrier(mainCommandBuffer,
        VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
        VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
        0, 0, nullptr, 0, nullptr, 1, &imageBarrier);

    VkRenderingAttachmentInfo colorAttachment{};
    colorAttachment.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
    colorAttachment.imageView = swapchainImageViews[swapchainImageIndex];
    colorAttachment.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    colorAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    colorAttachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    colorAttachment.clearValue.color = { { theme::Canvas.x, theme::Canvas.y, theme::Canvas.z, 1.0f } };

    VkRenderingInfo renderingInfo{};
    renderingInfo.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
    renderingInfo.renderArea = { { 0, 0 }, windowExtent };
    renderingInfo.layerCount = 1;
    renderingInfo.colorAttachmentCount = 1;
    renderingInfo.pColorAttachments = &colorAttachment;

    vkCmdBeginRendering(mainCommandBuffer, &renderingInfo);
    ImGui_ImplVulkan_RenderDrawData(ImGui::GetDrawData(), mainCommandBuffer);
    vkCmdEndRendering(mainCommandBuffer);

    imageBarrier.oldLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    imageBarrier.newLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
    imageBarrier.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    imageBarrier.dstAccessMask = 0;

    vkCmdPipelineBarrier(mainCommandBuffer,
        VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
        VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,
        0, 0, nullptr, 0, nullptr, 1, &imageBarrier);

    vkEndCommandBuffer(mainCommandBuffer);

    VkSubmitInfo submit{};
    submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    VkPipelineStageFlags waitStage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    submit.pWaitDstStageMask = &waitStage;
    submit.waitSemaphoreCount = 1;
    submit.pWaitSemaphores = &presentSemaphore;
    submit.signalSemaphoreCount = 1;
    submit.pSignalSemaphores = &renderSemaphores[swapchainImageIndex];
    submit.commandBufferCount = 1;
    submit.pCommandBuffers = &mainCommandBuffer;

    vkQueueSubmit(graphicsQueue, 1, &submit, renderFence);

    VkPresentInfoKHR presentInfo{};
    presentInfo.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
    presentInfo.swapchainCount = 1;
    presentInfo.pSwapchains = &swapchain;
    presentInfo.waitSemaphoreCount = 1;
    presentInfo.pWaitSemaphores = &renderSemaphores[swapchainImageIndex];
    presentInfo.pImageIndices = &swapchainImageIndex;

    VkResult presentResult = vkQueuePresentKHR(graphicsQueue, &presentInfo);
    if (presentResult == VK_ERROR_OUT_OF_DATE_KHR || presentResult == VK_SUBOPTIMAL_KHR || framebufferResized)
    {
        framebufferResized = false;
        recreateSwapchain();
    }
}
