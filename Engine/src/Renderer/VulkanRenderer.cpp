#include "VulkanRenderer.h"
#include "Core/Log.h"

#include <algorithm>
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
        !CreateDevice() || !CreateCommands())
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

void VulkanRenderer::DestroySwapChain()
{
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
    if (count == 0 || !(caps.supportedUsageFlags & VK_IMAGE_USAGE_TRANSFER_DST_BIT))
    {
        LogError("The Vulkan surface cannot present transfer-cleared images.");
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
    swap.imageUsage = VK_IMAGE_USAGE_TRANSFER_DST_BIT;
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

    // The previous contents are discarded; this milestone clears the complete swap chain image.
    VkImageMemoryBarrier barrier{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
    barrier.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    barrier.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    barrier.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.image = m_images[index];
    barrier.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    vkCmdPipelineBarrier(m_commands, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
        0, 0, nullptr, 0, nullptr, 1, &barrier);

    const VkClearColorValue color{{frame.background[0], frame.background[1], frame.background[2], frame.background[3]}};
    vkCmdClearColorImage(m_commands, barrier.image, barrier.newLayout, &color, 1, &barrier.subresourceRange);
    barrier.oldLayout = barrier.newLayout;
    barrier.newLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
    barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    barrier.dstAccessMask = 0;
    vkCmdPipelineBarrier(m_commands, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,
        0, 0, nullptr, 0, nullptr, 1, &barrier);
    if (!CheckVulkan("vkEndCommandBuffer", vkEndCommandBuffer(m_commands)) ||
        !CheckVulkan("vkResetFences", vkResetFences(m_device, 1, &m_fence)))
        return false;

    const VkPipelineStageFlags waitStage = VK_PIPELINE_STAGE_TRANSFER_BIT;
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
