#include "VulkanEngine.h"
#include <stdexcept>
#include <iostream>
#include <cmath>
#include "VkBootstrap.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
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
    qreg = new QuantumRegister(numQubits);
    particleSystem.init();
    lastTime = (float)glfwGetTime();
}

void VulkanEngine::initWindow()
{
    glfwInit();
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);
    glfwWindowHint(GLFW_VISIBLE, GLFW_TRUE);

    window = glfwCreateWindow(1920, 1080, "QuantumFlow", nullptr, nullptr);

    if (!window)
    {
        const char* description;
        glfwGetError(&description);
        throw std::runtime_error(std::string("Failed to create GLFW window: ") + description);
    }

    // tiling window managers (Hyprland, i3, sway...) routinely ignore the
    // requested size above and give us whatever fits their layout instead,
    // and can resize it again at any point - so everything downstream reads
    // the real framebuffer size rather than assuming 1920x1080
    glfwSetWindowUserPointer(window, this);
    glfwSetFramebufferSizeCallback(window, framebufferResizeCallback);

    std::cout << "Window created\n";
}

void VulkanEngine::framebufferResizeCallback(GLFWwindow* win, int width, int height)
{
    (void)width;
    (void)height;
    auto engine = reinterpret_cast<VulkanEngine*>(glfwGetWindowUserPointer(win));
    engine->framebufferResized = true;
}

void VulkanEngine::run()
{
    mainLoop();
}

void VulkanEngine::mainLoop()
{
    while (!glfwWindowShouldClose(window))
    {
        glfwPollEvents();
        float currentTime = (float)glfwGetTime();
        float dt = currentTime - lastTime;
        lastTime = currentTime;
        particleSystem.update(dt, qreg, numQubits, (float)windowExtent.width, (float)windowExtent.height);
        draw();
    }
}

void VulkanEngine::cleanup()
{
    if (isInitialized)
    {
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
    debugMessenger = vkb_inst.debug_messenger;

    glfwCreateWindowSurface(instance, window, nullptr, &surface);

    VkPhysicalDeviceVulkan13Features features13{};
    features13.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES;
    features13.dynamicRendering = VK_TRUE;

    vkb::PhysicalDeviceSelector selector{ vkb_inst };
    vkb::PhysicalDevice physDevice = selector
        .set_minimum_version(1, 3)
        .set_required_features_13(features13)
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
    int w, h;
    glfwGetFramebufferSize(window, &w, &h);

    vkb::SwapchainBuilder swapchainBuilder{ physicalDevice, device, surface };
    vkb::Swapchain vkbSwapchain = swapchainBuilder
        .use_default_format_selection()
        .set_desired_present_mode(VK_PRESENT_MODE_FIFO_KHR)
        .set_desired_extent((uint32_t)w, (uint32_t)h)
        .build()
        .value();

    swapchain = vkbSwapchain.swapchain;
    swapchainImages = vkbSwapchain.get_images().value();
    swapchainImageViews = vkbSwapchain.get_image_views().value();
    swapchainImageFormat = vkbSwapchain.image_format;
    windowExtent = vkbSwapchain.extent; // what we actually got, may differ from w/h

    std::cout << "Swapchain created with " << swapchainImages.size() << " images ("
        << windowExtent.width << "x" << windowExtent.height << ")\n";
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

    std::cout << "Commands initialized\n";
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

    std::cout << "Sync structures initialized\n";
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
    applyTheme();
    ImGui::StyleColorsDark();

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

    std::cout << "ImGui initialized\n";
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
    colorAttachment.imageView = swapchainImageViews[swapchainImageIndex];
    colorAttachment.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    colorAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    colorAttachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    colorAttachment.clearValue.color = { 0.02f, 0.02f, 0.03f, 1.0f };

    VkRenderingInfo renderingInfo{};
    renderingInfo.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
    renderingInfo.renderArea = { {0, 0}, windowExtent };
    renderingInfo.layerCount = 1;
    renderingInfo.colorAttachmentCount = 1;
    renderingInfo.pColorAttachments = &colorAttachment;

    vkCmdBeginRendering(mainCommandBuffer, &renderingInfo);

    ImGui_ImplVulkan_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();

    // draw particles on canvas
    ImDrawList* drawList = ImGui::GetForegroundDrawList();
    for (const auto& p : particleSystem.particles)
    {
        float alpha = p.lifetime / p.maxLifetime;
        ImU32 color = ImGui::ColorConvertFloat4ToU32(
            ImVec4(p.r, p.g, p.b, alpha));
        drawList->AddCircleFilled(ImVec2(p.x, p.y), 2.0f, color);
    }

    float displayW = (float)windowExtent.width;
    float displayH = (float)windowExtent.height;

    // left panel
    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(ImVec2(280, displayH));
    ImGui::Begin("##left", nullptr,
        ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoTitleBar);

    if (ImGui::Button(showExplanation ? "Hide Explanation" : "What am I looking at?", ImVec2(260, 28)))
        showExplanation = !showExplanation;
    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    ImGui::TextColored(ImVec4(0.0f, 0.83f, 1.0f, 1.0f), "QUBIT STATE");
    ImGui::Separator();
    ImGui::Spacing();

    ImGui::Text("Register");  ImGui::SameLine(100); ImGui::Text("%d qubits", numQubits);
    ImGui::Text("Algorithm"); ImGui::SameLine(100); ImGui::Text("Grover");
    ImGui::Text("Target");    ImGui::SameLine(100); ImGui::Text("|%d>", groverTarget);
    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    ImGui::TextColored(ImVec4(0.0f, 0.83f, 1.0f, 1.0f), "AMPLITUDES");
    ImGui::Spacing();

    int stateCount = 1 << numQubits;
    std::vector<float> probs(stateCount);
    for (int i = 0; i < stateCount; i++)
        probs[i] = (float)std::norm(qreg->amplitudes[i]);

    for (int i = 0; i < stateCount; i++)
    {
        char label[16];
        snprintf(label, sizeof(label), "|%d>", i);
        ImGui::Text("%-4s", label);
        ImGui::SameLine(50);
        ImGui::ProgressBar(probs[i], ImVec2(160, 12), "");
        ImGui::SameLine();
        ImGui::Text("%.4f", probs[i]);
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();
    ImGui::TextColored(ImVec4(0.0f, 0.83f, 1.0f, 1.0f), "METRICS");
    ImGui::Spacing();
    ImGui::Text("Fidelity");  ImGui::SameLine(100); ImGui::Text("1.0000");
    ImGui::Text("Entropy");   ImGui::SameLine(100); ImGui::Text("3.0000");
    ImGui::Text("Coherence"); ImGui::SameLine(100); ImGui::Text("100%%");

    ImGui::End();

    // right panel
    ImGui::SetNextWindowPos(ImVec2(displayW - 300, 0));
    ImGui::SetNextWindowSize(ImVec2(300, displayH));
    ImGui::Begin("##right", nullptr,
        ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoTitleBar);

    ImGui::TextColored(ImVec4(0.0f, 0.83f, 1.0f, 1.0f), "CONTROLS");
    ImGui::Separator();
    ImGui::Spacing();

    ImGui::TextColored(ImVec4(0.0f, 0.83f, 1.0f, 1.0f), "GATES");
    ImGui::Spacing();

    if (ImGui::Button("Hadamard (H)", ImVec2(260, 28)))
    {
        for (int i = 0; i < numQubits; i++)
            qreg->applyGate(Gate::tensorProduct(Gate::H(), i, numQubits));
    }
    ImGui::Spacing();

    if (ImGui::Button("Pauli-X", ImVec2(260, 28)))
        qreg->applyGate(Gate::tensorProduct(Gate::X(), 0, numQubits));
    ImGui::Spacing();

    if (ImGui::Button("Pauli-Z", ImVec2(260, 28)))
        qreg->applyGate(Gate::tensorProduct(Gate::Z(), 0, numQubits));
    ImGui::Spacing();

    if (ImGui::Button("CNOT", ImVec2(260, 28)))
        qreg->applyGate(Gate::CNOT(numQubits, 0, 1));
    ImGui::Spacing();

    ImGui::Separator();
    ImGui::Spacing();

    ImGui::TextColored(ImVec4(0.0f, 0.83f, 1.0f, 1.0f), "MEASUREMENT");
    ImGui::Spacing();

    if (ImGui::Button("Measure", ImVec2(260, 28)))
        qreg->measure();
    ImGui::Spacing();

    ImGui::Separator();
    ImGui::Spacing();

    ImGui::TextColored(ImVec4(0.0f, 0.83f, 1.0f, 1.0f), "ALGORITHM");
    ImGui::Spacing();

    if (ImGui::Button("Run Grover Search", ImVec2(260, 32)))
    {
        delete qreg;
        qreg = new QuantumRegister(numQubits);
        int size = 1 << numQubits;
        for (int i = 0; i < numQubits; i++)
            qreg->applyGate(Gate::tensorProduct(Gate::H(), i, numQubits));
        int iterations = (int)std::round(M_PI / 4.0 * std::sqrt(size));
        for (int i = 0; i < iterations; i++)
        {
            qreg->applyGate(Gate::oracle(groverTarget, size));
            qreg->applyGate(Gate::diffusion(size));
        }
    }
    ImGui::Spacing();

    if (ImGui::Button("Reset Register", ImVec2(260, 28)))
    {
        delete qreg;
        qreg = new QuantumRegister(numQubits);
    }
    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    ImGui::TextColored(ImVec4(0.0f, 0.83f, 1.0f, 1.0f), "NOISE");
    ImGui::Spacing();
    static float noise = 0.0f;
    static float decoherence = 0.0f;
    ImGui::Text("Noise");
    ImGui::SliderFloat("##noise", &noise, 0.0f, 1.0f);
    ImGui::Text("Decoherence");
    ImGui::SliderFloat("##decoherence", &decoherence, 0.0f, 1.0f);

    ImGui::End();

    if (showExplanation)
    {
        ImGui::SetNextWindowPos(ImVec2(displayW * 0.5f - 240.0f, displayH * 0.5f - 260.0f), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize(ImVec2(480, 520), ImGuiCond_FirstUseEver);
        ImGui::Begin("What am I looking at?", &showExplanation);

        ImGui::TextWrapped(
            "Each cluster of particles is one possible outcome for the qubit "
            "register, labeled |0>, |1>, |2> and so on.");
        ImGui::TextWrapped(
            "How many particles show up in a cluster is proportional to that "
            "outcome's probability - more particles, more likely. Each "
            "particle's color comes from that outcome's phase, an extra piece "
            "of quantum information beyond plain probability.");
        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        ImGui::TextColored(ImVec4(0.0f, 0.83f, 1.0f, 1.0f), "Superposition - press Hadamard (H)");
        ImGui::TextWrapped(
            "A classical bit is 0 or 1. A qubit in superposition is a mix of "
            "both until it's measured. Here that shows up as probability "
            "spreading across more than one cluster instead of sitting in "
            "just one.");
        ImGui::Spacing();

        ImGui::TextColored(ImVec4(0.0f, 0.83f, 1.0f, 1.0f), "Entanglement - press CNOT");
        ImGui::TextWrapped(
            "Two qubits become linked so that measuring one determines the "
            "other, even though neither had a fixed value on its own. "
            "Probability concentrates on the outcomes where those two qubits "
            "agree.");
        ImGui::Spacing();

        ImGui::TextColored(ImVec4(0.0f, 0.83f, 1.0f, 1.0f), "Measurement - press Measure");
        ImGui::TextWrapped(
            "Right now the register can hold many possible outcomes at once. "
            "Measuring forces it to land on exactly one - every particle "
            "snaps into a single cluster. That's the collapse: it isn't "
            "decided until you look.");
        ImGui::Spacing();

        ImGui::TextColored(ImVec4(0.0f, 0.83f, 1.0f, 1.0f), "Grover's Search - press Run Grover Search");
        ImGui::TextWrapped(
            "A real quantum search algorithm. Instead of checking answers one "
            "at a time, it amplifies the probability of the correct one with "
            "every pass, so after a few rounds that outcome dominates. Press "
            "Measure afterward to watch it collapse to the answer.");

        ImGui::End();
    }

    ImGui::Render();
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

    frameNumber++;
}

void VulkanEngine::applyTheme()
{
    ImGuiStyle& style = ImGui::GetStyle();
    ImVec4* colors = style.Colors;

    // base colors
    colors[ImGuiCol_WindowBg] = ImVec4(0.08f, 0.08f, 0.10f, 1.00f);
    colors[ImGuiCol_ChildBg] = ImVec4(0.06f, 0.06f, 0.08f, 1.00f);
    colors[ImGuiCol_PopupBg] = ImVec4(0.08f, 0.08f, 0.10f, 1.00f);
    colors[ImGuiCol_Border] = ImVec4(0.15f, 0.15f, 0.20f, 1.00f);
    colors[ImGuiCol_FrameBg] = ImVec4(0.10f, 0.10f, 0.14f, 1.00f);
    colors[ImGuiCol_FrameBgHovered] = ImVec4(0.14f, 0.14f, 0.18f, 1.00f);
    colors[ImGuiCol_FrameBgActive] = ImVec4(0.16f, 0.16f, 0.22f, 1.00f);

    // title bar - dark, accent line via border
    colors[ImGuiCol_TitleBg] = ImVec4(0.06f, 0.06f, 0.08f, 1.00f);
    colors[ImGuiCol_TitleBgActive] = ImVec4(0.06f, 0.06f, 0.08f, 1.00f);
    colors[ImGuiCol_TitleBgCollapsed] = ImVec4(0.06f, 0.06f, 0.08f, 1.00f);
    colors[ImGuiCol_PlotHistogram] = ImVec4(0.00f, 0.83f, 1.0f, 1.00f);

    // cyan accent
    colors[ImGuiCol_CheckMark] = ImVec4(0.00f, 0.83f, 1.00f, 1.00f);
    colors[ImGuiCol_SliderGrab] = ImVec4(0.00f, 0.83f, 1.00f, 1.00f);
    colors[ImGuiCol_SliderGrabActive] = ImVec4(0.00f, 0.70f, 0.90f, 1.00f);
    colors[ImGuiCol_Button] = ImVec4(0.10f, 0.10f, 0.14f, 1.00f);
    colors[ImGuiCol_ButtonHovered] = ImVec4(0.00f, 0.83f, 1.00f, 0.20f);
    colors[ImGuiCol_ButtonActive] = ImVec4(0.00f, 0.83f, 1.00f, 0.40f);
    colors[ImGuiCol_Header] = ImVec4(0.00f, 0.83f, 1.00f, 0.15f);
    colors[ImGuiCol_HeaderHovered] = ImVec4(0.00f, 0.83f, 1.00f, 0.25f);
    colors[ImGuiCol_HeaderActive] = ImVec4(0.00f, 0.83f, 1.00f, 0.35f);
    colors[ImGuiCol_SeparatorActive] = ImVec4(0.00f, 0.83f, 1.00f, 1.00f);
    colors[ImGuiCol_SeparatorHovered] = ImVec4(0.00f, 0.83f, 1.00f, 0.50f);

    // text
    colors[ImGuiCol_Text] = ImVec4(0.88f, 0.88f, 0.88f, 1.00f);
    colors[ImGuiCol_TextDisabled] = ImVec4(0.40f, 0.40f, 0.45f, 1.00f);

    // scrollbar
    colors[ImGuiCol_ScrollbarBg] = ImVec4(0.06f, 0.06f, 0.08f, 1.00f);
    colors[ImGuiCol_ScrollbarGrab] = ImVec4(0.15f, 0.15f, 0.20f, 1.00f);
    colors[ImGuiCol_ScrollbarGrabHovered] = ImVec4(0.20f, 0.20f, 0.26f, 1.00f);

    // tab
    colors[ImGuiCol_Tab] = ImVec4(0.08f, 0.08f, 0.10f, 1.00f);
    colors[ImGuiCol_TabHovered] = ImVec4(0.00f, 0.83f, 1.00f, 0.20f);
    colors[ImGuiCol_TabSelected] = ImVec4(0.10f, 0.10f, 0.14f, 1.00f);

    // style
    style.WindowRounding = 0.0f;
    style.ChildRounding = 0.0f;
    style.FrameRounding = 2.0f;
    style.GrabRounding = 2.0f;
    style.TabRounding = 0.0f;
    style.ScrollbarRounding = 0.0f;
    style.WindowBorderSize = 1.0f;
    style.FrameBorderSize = 0.0f;
    style.ItemSpacing = ImVec2(8.0f, 6.0f);
    style.ItemInnerSpacing = ImVec2(6.0f, 4.0f);
    style.FramePadding = ImVec2(8.0f, 4.0f);
    style.WindowPadding = ImVec2(10.0f, 10.0f);
    style.IndentSpacing = 16.0f;
    style.ScrollbarSize = 10.0f;
    style.GrabMinSize = 8.0f;
}