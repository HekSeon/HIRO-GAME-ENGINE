#include "VulkanRenderer.h"
#include "BasicShaders.h"
#include "Core/Log.h"

#include <algorithm>
#include <cstring>
#include <limits>

namespace Hiro
{
namespace
{
bool CheckVulkan(const char* operation, VkResult result)
{
    if (result == VK_SUCCESS)
        return true;
    LogError(std::format("{} | VkResult = {}", operation, static_cast<int>(result)).c_str());
    return false;
}
}

VulkanRenderer::~VulkanRenderer()
{
    if (m_device)
    {
        vkDeviceWaitIdle(m_device);
        DestroySwapChain();
        vkDestroyPipelineLayout(m_device, m_layout, nullptr);
        vkDestroyBuffer(m_device, m_vertices, nullptr);
        vkFreeMemory(m_device, m_vertexMemory, nullptr);
        vkDestroyFence(m_device, m_fence, nullptr);
        vkDestroySemaphore(m_device, m_acquired, nullptr);
        vkDestroyCommandPool(m_device, m_pool, nullptr);
        vkDestroyDevice(m_device, nullptr);
    }
    if (m_instance)
    {
        vkDestroySurfaceKHR(m_instance, m_surface, nullptr);
        vkDestroyInstance(m_instance, nullptr);
    }
}

bool VulkanRenderer::Initialize(HWND window)
{
    const char* extensions[]{VK_KHR_SURFACE_EXTENSION_NAME, VK_KHR_WIN32_SURFACE_EXTENSION_NAME};
    VkApplicationInfo application{VK_STRUCTURE_TYPE_APPLICATION_INFO};
    application.pApplicationName = "Hiro";
    application.apiVersion = VK_API_VERSION_1_0;
    VkInstanceCreateInfo instance{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    instance.pApplicationInfo = &application;
    instance.enabledExtensionCount = static_cast<std::uint32_t>(std::size(extensions));
    instance.ppEnabledExtensionNames = extensions;
    if (!CheckVulkan("vkCreateInstance", vkCreateInstance(&instance, nullptr, &m_instance)))
        return false;

    VkWin32SurfaceCreateInfoKHR surface{VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR};
    surface.hinstance = GetModuleHandleW(nullptr);
    surface.hwnd = window;
    if (!CheckVulkan("vkCreateWin32SurfaceKHR", vkCreateWin32SurfaceKHR(m_instance, &surface, nullptr, &m_surface)) ||
        !CreateDevice() || !CreateCommands() || !CreateGeometry())
        return false;

    RECT client{};
    return GetClientRect(window, &client) && Resize(client.right, client.bottom);
}

bool VulkanRenderer::CreateDevice()
{
    std::uint32_t count = 0;
    if (!CheckVulkan("Count Vulkan adapters", vkEnumeratePhysicalDevices(m_instance, &count, nullptr)))
        return false;
    std::vector<VkPhysicalDevice> adapters(count);
    if (count != 0 && !CheckVulkan("List Vulkan adapters", vkEnumeratePhysicalDevices(m_instance, &count, adapters.data())))
        return false;

    for (const auto adapter : adapters)
    {
        std::uint32_t families = 0;
        vkGetPhysicalDeviceQueueFamilyProperties(adapter, &families, nullptr);
        std::vector<VkQueueFamilyProperties> properties(families);
        vkGetPhysicalDeviceQueueFamilyProperties(adapter, &families, properties.data());
        for (std::uint32_t family = 0; family < families; ++family)
        {
            VkBool32 present = VK_FALSE;
            if (properties[family].queueCount == 0 || !(properties[family].queueFlags & VK_QUEUE_GRAPHICS_BIT) ||
                vkGetPhysicalDeviceSurfaceSupportKHR(adapter, family, m_surface, &present) != VK_SUCCESS || !present)
                continue;

            const float priority = 1.0f;
            VkDeviceQueueCreateInfo queue{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
            queue.queueFamilyIndex = family;
            queue.queueCount = 1;
            queue.pQueuePriorities = &priority;
            const char* extension = VK_KHR_SWAPCHAIN_EXTENSION_NAME;
            VkDeviceCreateInfo device{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
            device.queueCreateInfoCount = 1;
            device.pQueueCreateInfos = &queue;
            device.enabledExtensionCount = 1;
            device.ppEnabledExtensionNames = &extension;
            if (vkCreateDevice(adapter, &device, nullptr, &m_device) != VK_SUCCESS)
                continue;

            m_adapter = adapter;
            m_family = family;
            vkGetDeviceQueue(m_device, family, 0, &m_queue);
            return true;
        }
    }
    LogError("No Vulkan adapter offers a graphics queue with Win32 presentation.");
    return false;
}

bool VulkanRenderer::CreateCommands()
{
    VkCommandPoolCreateInfo pool{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
    pool.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    pool.queueFamilyIndex = m_family;
    if (!CheckVulkan("vkCreateCommandPool", vkCreateCommandPool(m_device, &pool, nullptr, &m_pool)))
        return false;

    VkCommandBufferAllocateInfo allocate{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    allocate.commandPool = m_pool;
    allocate.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    allocate.commandBufferCount = 1;
    VkSemaphoreCreateInfo semaphore{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    VkFenceCreateInfo fence{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    fence.flags = VK_FENCE_CREATE_SIGNALED_BIT;
    return CheckVulkan("vkAllocateCommandBuffers", vkAllocateCommandBuffers(m_device, &allocate, &m_commands)) &&
        CheckVulkan("Create Vulkan acquire semaphore", vkCreateSemaphore(m_device, &semaphore, nullptr, &m_acquired)) &&
        CheckVulkan("vkCreateFence", vkCreateFence(m_device, &fence, nullptr, &m_fence));
}

namespace
{
constexpr std::uint32_t VertexCode[] =
#include "preview.vert.inc"
;
constexpr std::uint32_t FragmentCode[] =
#include "preview.frag.inc"
;

constexpr std::uint32_t DrawPropertyBytes = 8 * sizeof(float);
}

bool VulkanRenderer::CreateGeometry()
{
    VkBufferCreateInfo buffer{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
    buffer.size = sizeof(PreviewVertices);
    buffer.usage = VK_BUFFER_USAGE_VERTEX_BUFFER_BIT;
    buffer.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    if (!CheckVulkan("vkCreateBuffer (preview vertices)", vkCreateBuffer(m_device, &buffer, nullptr, &m_vertices)))
        return false;

    VkMemoryRequirements requirements{};
    vkGetBufferMemoryRequirements(m_device, m_vertices, &requirements);
    VkPhysicalDeviceMemoryProperties properties{};
    vkGetPhysicalDeviceMemoryProperties(m_adapter, &properties);
    constexpr auto flags = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    std::uint32_t type = 0;
    while (type < properties.memoryTypeCount &&
        (!(requirements.memoryTypeBits & (1u << type)) || (properties.memoryTypes[type].propertyFlags & flags) != flags))
        ++type;
    if (type == properties.memoryTypeCount)
    {
        LogError("Vulkan device has no coherent upload memory for preview geometry.");
        return false;
    }

    VkMemoryAllocateInfo allocation{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    allocation.allocationSize = requirements.size;
    allocation.memoryTypeIndex = type;
    void* mapped = nullptr;
    if (!CheckVulkan("vkAllocateMemory (preview vertices)", vkAllocateMemory(m_device, &allocation, nullptr, &m_vertexMemory)) ||
        !CheckVulkan("vkBindBufferMemory", vkBindBufferMemory(m_device, m_vertices, m_vertexMemory, 0)) ||
        !CheckVulkan("vkMapMemory", vkMapMemory(m_device, m_vertexMemory, 0, sizeof(PreviewVertices), 0, &mapped)))
        return false;
    std::memcpy(mapped, PreviewVertices, sizeof(PreviewVertices));
    vkUnmapMemory(m_device, m_vertexMemory);

    const VkPushConstantRange push{VK_SHADER_STAGE_VERTEX_BIT, 0, DrawPropertyBytes};
    VkPipelineLayoutCreateInfo layout{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    layout.pushConstantRangeCount = 1;
    layout.pPushConstantRanges = &push;
    return CheckVulkan("vkCreatePipelineLayout", vkCreatePipelineLayout(m_device, &layout, nullptr, &m_layout));
}

bool VulkanRenderer::CreatePipeline(VkFormat format)
{
    VkAttachmentDescription color{};
    color.format = format;
    color.samples = VK_SAMPLE_COUNT_1_BIT;
    color.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    color.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    color.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    color.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    color.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    color.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

    const VkAttachmentReference target{0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
    VkSubpassDescription subpass{};
    subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    subpass.colorAttachmentCount = 1;
    subpass.pColorAttachments = &target;
    VkSubpassDependency dependency{};
    dependency.srcSubpass = VK_SUBPASS_EXTERNAL;
    dependency.dstSubpass = 0;
    dependency.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dependency.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dependency.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    VkRenderPassCreateInfo pass{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
    pass.attachmentCount = 1;
    pass.pAttachments = &color;
    pass.subpassCount = 1;
    pass.pSubpasses = &subpass;
    pass.dependencyCount = 1;
    pass.pDependencies = &dependency;
    if (!CheckVulkan("vkCreateRenderPass", vkCreateRenderPass(m_device, &pass, nullptr, &m_renderPass)))
        return false;

    const auto createShader = [this](const std::uint32_t* words, size_t size, VkShaderModule& module)
    {
        VkShaderModuleCreateInfo code{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
        code.codeSize = size;
        code.pCode = words;
        return CheckVulkan("vkCreateShaderModule", vkCreateShaderModule(m_device, &code, nullptr, &module));
    };
    VkShaderModule vertex = VK_NULL_HANDLE;
    VkShaderModule fragment = VK_NULL_HANDLE;
    if (!createShader(VertexCode, sizeof(VertexCode), vertex) || !createShader(FragmentCode, sizeof(FragmentCode), fragment))
    {
        vkDestroyShaderModule(m_device, vertex, nullptr);
        return false;
    }
    const VkPipelineShaderStageCreateInfo stages[]{
        {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_VERTEX_BIT, vertex, "main"},
        {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_FRAGMENT_BIT, fragment, "main"}
    };
    const VkVertexInputBindingDescription binding{0, sizeof(PreviewVertex), VK_VERTEX_INPUT_RATE_VERTEX};
    const VkVertexInputAttributeDescription attributes[]{
        {0, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(PreviewVertex, position)},
        {1, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(PreviewVertex, color)}
    };
    VkPipelineVertexInputStateCreateInfo input{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    input.vertexBindingDescriptionCount = 1;
    input.pVertexBindingDescriptions = &binding;
    input.vertexAttributeDescriptionCount = static_cast<std::uint32_t>(std::size(attributes));
    input.pVertexAttributeDescriptions = attributes;
    VkPipelineInputAssemblyStateCreateInfo assembly{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
    assembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkPipelineViewportStateCreateInfo viewport{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
    viewport.viewportCount = 1;
    viewport.scissorCount = 1;
    VkPipelineRasterizationStateCreateInfo raster{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
    raster.polygonMode = VK_POLYGON_MODE_FILL;
    raster.cullMode = VK_CULL_MODE_NONE;
    raster.frontFace = VK_FRONT_FACE_CLOCKWISE;
    raster.lineWidth = 1.0f;
    VkPipelineMultisampleStateCreateInfo samples{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
    samples.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    VkPipelineColorBlendAttachmentState blendTarget{};
    blendTarget.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
        VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
    VkPipelineColorBlendStateCreateInfo blend{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
    blend.attachmentCount = 1;
    blend.pAttachments = &blendTarget;
    const VkDynamicState states[]{VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo dynamic{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
    dynamic.dynamicStateCount = static_cast<std::uint32_t>(std::size(states));
    dynamic.pDynamicStates = states;

    VkGraphicsPipelineCreateInfo pipeline{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
    pipeline.stageCount = static_cast<std::uint32_t>(std::size(stages));
    pipeline.pStages = stages;
    pipeline.pVertexInputState = &input;
    pipeline.pInputAssemblyState = &assembly;
    pipeline.pViewportState = &viewport;
    pipeline.pRasterizationState = &raster;
    pipeline.pMultisampleState = &samples;
    pipeline.pColorBlendState = &blend;
    pipeline.pDynamicState = &dynamic;
    pipeline.layout = m_layout;
    pipeline.renderPass = m_renderPass;
    const auto result = vkCreateGraphicsPipelines(m_device, VK_NULL_HANDLE, 1, &pipeline, nullptr, &m_pipeline);
    vkDestroyShaderModule(m_device, fragment, nullptr);
    vkDestroyShaderModule(m_device, vertex, nullptr);
    return CheckVulkan("vkCreateGraphicsPipelines", result);
}

bool VulkanRenderer::CreateTargets(VkFormat format, VkExtent2D extent)
{
    m_extent = extent;
    m_views.resize(m_images.size());
    m_targets.resize(m_images.size());
    for (size_t index = 0; index < m_images.size(); ++index)
    {
        VkImageViewCreateInfo view{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
        view.image = m_images[index];
        view.viewType = VK_IMAGE_VIEW_TYPE_2D;
        view.format = format;
        view.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        if (!CheckVulkan("vkCreateImageView", vkCreateImageView(m_device, &view, nullptr, &m_views[index])))
            return false;

        VkFramebufferCreateInfo framebuffer{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
        framebuffer.renderPass = m_renderPass;
        framebuffer.attachmentCount = 1;
        framebuffer.pAttachments = &m_views[index];
        framebuffer.width = extent.width;
        framebuffer.height = extent.height;
        framebuffer.layers = 1;
        if (!CheckVulkan("vkCreateFramebuffer", vkCreateFramebuffer(m_device, &framebuffer, nullptr, &m_targets[index])))
            return false;
    }
    return true;
}

void VulkanRenderer::DestroySwapChain()
{
    for (const auto target : m_targets)
        vkDestroyFramebuffer(m_device, target, nullptr);
    m_targets.clear();
    for (const auto view : m_views)
        vkDestroyImageView(m_device, view, nullptr);
    m_views.clear();
    vkDestroyPipeline(m_device, m_pipeline, nullptr);
    m_pipeline = VK_NULL_HANDLE;
    vkDestroyRenderPass(m_device, m_renderPass, nullptr);
    m_renderPass = VK_NULL_HANDLE;
    for (const auto semaphore : m_present)
        vkDestroySemaphore(m_device, semaphore, nullptr);
    m_present.clear();
    m_images.clear();
    vkDestroySwapchainKHR(m_device, m_swapChain, nullptr);
    m_swapChain = VK_NULL_HANDLE;
}

bool VulkanRenderer::CreateSwapChain()
{
    VkSurfaceCapabilitiesKHR caps{};
    std::uint32_t count = 0;
    if (!CheckVulkan("Get Vulkan surface capabilities", vkGetPhysicalDeviceSurfaceCapabilitiesKHR(m_adapter, m_surface, &caps)) ||
        !CheckVulkan("Count Vulkan surface formats", vkGetPhysicalDeviceSurfaceFormatsKHR(m_adapter, m_surface, &count, nullptr)))
        return false;
    if (count == 0 || !(caps.supportedUsageFlags & VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT))
    {
        LogError("The Vulkan surface cannot present color attachments.");
        return false;
    }
    std::vector<VkSurfaceFormatKHR> formats(count);
    if (!CheckVulkan("List Vulkan surface formats", vkGetPhysicalDeviceSurfaceFormatsKHR(m_adapter, m_surface, &count, formats.data())))
        return false;

    auto selected = formats.front();
    for (const auto& format : formats)
    {
        if (format.format == VK_FORMAT_B8G8R8A8_UNORM || format.format == VK_FORMAT_R8G8B8A8_UNORM)
        {
            selected = format;
            break;
        }
    }
    if (selected.format == VK_FORMAT_UNDEFINED)
        selected.format = VK_FORMAT_B8G8R8A8_UNORM;

    VkExtent2D extent = caps.currentExtent;
    if (extent.width == (std::numeric_limits<std::uint32_t>::max)())
    {
        extent.width = std::clamp(m_width, caps.minImageExtent.width, caps.maxImageExtent.width);
        extent.height = std::clamp(m_height, caps.minImageExtent.height, caps.maxImageExtent.height);
    }
    if (extent.width == 0 || extent.height == 0)
        return true;

    if (!CheckVulkan("Wait before replacing Vulkan swap chain", vkDeviceWaitIdle(m_device)))
        return false;
    DestroySwapChain();

    VkSwapchainCreateInfoKHR swap{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
    swap.surface = m_surface;
    swap.minImageCount = caps.minImageCount;
    if (caps.maxImageCount == 0 || swap.minImageCount < caps.maxImageCount)
        ++swap.minImageCount;
    swap.imageFormat = selected.format;
    swap.imageColorSpace = selected.colorSpace;
    swap.imageExtent = extent;
    swap.imageArrayLayers = 1;
    swap.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    swap.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
    swap.preTransform = caps.currentTransform;
    const auto alpha = caps.supportedCompositeAlpha;
    swap.compositeAlpha = static_cast<VkCompositeAlphaFlagBitsKHR>(alpha & (0u - alpha));
    swap.presentMode = VK_PRESENT_MODE_FIFO_KHR;
    swap.clipped = VK_TRUE;
    if (!CheckVulkan("vkCreateSwapchainKHR", vkCreateSwapchainKHR(m_device, &swap, nullptr, &m_swapChain)) ||
        !CheckVulkan("Count Vulkan swap chain images", vkGetSwapchainImagesKHR(m_device, m_swapChain, &count, nullptr)))
        return false;

    m_images.resize(count);
    if (!CheckVulkan("List Vulkan swap chain images", vkGetSwapchainImagesKHR(m_device, m_swapChain, &count, m_images.data())))
        return false;
    m_images.resize(count);
    m_present.resize(count);
    VkSemaphoreCreateInfo semaphore{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    // Index present semaphores by acquired image so reacquisition guarantees safe reuse.
    for (auto& handle : m_present)
        if (!CheckVulkan("Create Vulkan present semaphore", vkCreateSemaphore(m_device, &semaphore, nullptr, &handle)))
            return false;
    if (!CreatePipeline(selected.format) || !CreateTargets(selected.format, extent))
        return false;
    m_recreate = false;
    return true;
}

bool VulkanRenderer::Resize(UINT width, UINT height)
{
    if (width != m_width || height != m_height)
    {
        m_width = width;
        m_height = height;
        m_recreate = true;
    }
    return !m_recreate || width == 0 || height == 0 || CreateSwapChain();
}

bool VulkanRenderer::Render(const SceneFrame& frame)
{
    if (!Resize(m_width, m_height))
        return false;
    if (m_recreate || m_width == 0 || m_height == 0)
        return true;

    constexpr std::uint64_t timeout = 2'000'000'000;
    if (!CheckVulkan("Wait for Vulkan frame fence", vkWaitForFences(m_device, 1, &m_fence, VK_TRUE, timeout)))
        return false;

    std::uint32_t index = 0;
    auto result = vkAcquireNextImageKHR(m_device, m_swapChain, timeout, m_acquired, VK_NULL_HANDLE, &index);
    if (result == VK_TIMEOUT || result == VK_NOT_READY)
        return true;
    if (result == VK_ERROR_OUT_OF_DATE_KHR)
    {
        m_recreate = true;
        return true;
    }
    if (result != VK_SUBOPTIMAL_KHR && !CheckVulkan("vkAcquireNextImageKHR", result))
        return false;
    m_recreate = result == VK_SUBOPTIMAL_KHR;

    VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    if (!CheckVulkan("vkResetCommandBuffer", vkResetCommandBuffer(m_commands, 0)) ||
        !CheckVulkan("vkBeginCommandBuffer", vkBeginCommandBuffer(m_commands, &begin)))
        return false;

    const VkClearValue clear{{{frame.background[0], frame.background[1], frame.background[2], frame.background[3]}}};
    const VkRect2D scissor{{0, 0}, m_extent};
    VkRenderPassBeginInfo pass{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
    pass.renderPass = m_renderPass;
    pass.framebuffer = m_targets[index];
    pass.renderArea = scissor;
    pass.clearValueCount = 1;
    pass.pClearValues = &clear;
    vkCmdBeginRenderPass(m_commands, &pass, VK_SUBPASS_CONTENTS_INLINE);
    vkCmdBindPipeline(m_commands, VK_PIPELINE_BIND_POINT_GRAPHICS, m_pipeline);
    const auto scene = FitSceneViewport(m_extent.width, m_extent.height);
    const VkViewport viewport{static_cast<float>(scene.left), static_cast<float>(scene.top),
        static_cast<float>(scene.right - scene.left), static_cast<float>(scene.bottom - scene.top), 0, 1};
    vkCmdSetViewport(m_commands, 0, 1, &viewport);
    vkCmdSetScissor(m_commands, 0, 1, &scissor);
    constexpr VkDeviceSize vertexOffset = 0;
    vkCmdBindVertexBuffers(m_commands, 0, 1, &m_vertices, &vertexOffset);
    for (const auto& mesh : frame.meshes)
    {
        const float properties[]{mesh.meshPosition[0], mesh.meshPosition[1], mesh.meshScale, mesh.meshRotation,
            mesh.tint[0], mesh.tint[1], mesh.tint[2], mesh.verticalAspect};
        static_assert(sizeof(properties) == DrawPropertyBytes);
        vkCmdPushConstants(m_commands, m_layout, VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(properties), properties);
        const auto range = GetMeshRange(mesh.shape);
        vkCmdDraw(m_commands, range.count, 1, range.first, 0);
    }
    vkCmdEndRenderPass(m_commands);

    if (!CheckVulkan("vkEndCommandBuffer", vkEndCommandBuffer(m_commands)) ||
        !CheckVulkan("vkResetFences", vkResetFences(m_device, 1, &m_fence)))
        return false;

    const VkPipelineStageFlags waitStage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO};
    submit.waitSemaphoreCount = 1;
    submit.pWaitSemaphores = &m_acquired;
    submit.pWaitDstStageMask = &waitStage;
    submit.commandBufferCount = 1;
    submit.pCommandBuffers = &m_commands;
    submit.signalSemaphoreCount = 1;
    submit.pSignalSemaphores = &m_present[index];
    if (!CheckVulkan("vkQueueSubmit", vkQueueSubmit(m_queue, 1, &submit, m_fence)))
        return false;

    VkPresentInfoKHR present{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
    present.waitSemaphoreCount = 1;
    present.pWaitSemaphores = &m_present[index];
    present.swapchainCount = 1;
    present.pSwapchains = &m_swapChain;
    present.pImageIndices = &index;
    result = vkQueuePresentKHR(m_queue, &present);
    if (result == VK_SUBOPTIMAL_KHR || result == VK_ERROR_OUT_OF_DATE_KHR)
    {
        m_recreate = true;
        return true;
    }
    return CheckVulkan("vkQueuePresentKHR", result);
}
}
