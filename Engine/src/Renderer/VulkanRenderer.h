#pragma once

#include "Renderer.h"
#include <vulkan/vulkan.h>

namespace Hiro
{
class VulkanRenderer final : public RenderBackend
{
public:
    VulkanRenderer() = default;
    ~VulkanRenderer() override;
    VulkanRenderer(const VulkanRenderer&) = delete;
    VulkanRenderer& operator=(const VulkanRenderer&) = delete;

    bool Initialize(HWND window) override;
    bool Resize(UINT width, UINT height) override;
    bool Render(const SceneFrame& frame) override;

private:
    bool CreateDevice();
    bool CreateCommands();
    bool CreateSwapChain();
    void DestroySwapChain();

    VkInstance m_instance = VK_NULL_HANDLE;
    VkSurfaceKHR m_surface = VK_NULL_HANDLE;
    VkPhysicalDevice m_adapter = VK_NULL_HANDLE;
    VkDevice m_device = VK_NULL_HANDLE;
    VkQueue m_queue = VK_NULL_HANDLE;
    std::uint32_t m_family = 0;
    VkCommandPool m_pool = VK_NULL_HANDLE;
    VkCommandBuffer m_commands = VK_NULL_HANDLE;
    VkSemaphore m_acquired = VK_NULL_HANDLE;
    VkFence m_fence = VK_NULL_HANDLE;
    VkSwapchainKHR m_swapChain = VK_NULL_HANDLE;
    std::vector<VkImage> m_images;
    std::vector<VkSemaphore> m_present;
    UINT m_width = 0;
    UINT m_height = 0;
    bool m_recreate = true;
};
}
