#pragma once

#include "Renderer.h"

#include <d3d12.h>
#include <dxgi1_4.h>
#include <wrl/client.h>

namespace Hiro
{
class D3D12Renderer final : public RenderBackend
{
public:
    D3D12Renderer() = default;
    ~D3D12Renderer() override;

    D3D12Renderer(const D3D12Renderer&) = delete;
    D3D12Renderer& operator=(const D3D12Renderer&) = delete;

    bool Initialize(HWND window) override;
    bool Resize(UINT width, UINT height) override;
    bool Render(const SceneFrame& frame) override;

private:
    static constexpr UINT BufferCount = 2;
    bool WaitForGpu();
    bool CreateBackBufferViews();
    bool CreatePreviewPipeline();

    Microsoft::WRL::ComPtr<ID3D12Device> m_device;
    Microsoft::WRL::ComPtr<ID3D12CommandQueue> m_queue;
    Microsoft::WRL::ComPtr<ID3D12CommandAllocator> m_allocator;
    Microsoft::WRL::ComPtr<ID3D12GraphicsCommandList> m_commands;
    Microsoft::WRL::ComPtr<IDXGISwapChain3> m_swapChain;
    Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> m_targets;
    Microsoft::WRL::ComPtr<ID3D12Resource> m_buffers[BufferCount];
    Microsoft::WRL::ComPtr<ID3D12Fence> m_fence;
    Microsoft::WRL::ComPtr<ID3D12RootSignature> m_rootSignature;
    Microsoft::WRL::ComPtr<ID3D12PipelineState> m_pipeline;
    Microsoft::WRL::ComPtr<ID3D12Resource> m_vertices;
    D3D12_VERTEX_BUFFER_VIEW m_vertexView{};
    D3D12_VIEWPORT m_viewport{};
    D3D12_RECT m_scissor{};
    HANDLE m_fenceEvent = nullptr;
    UINT64 m_fenceValue = 0;
    UINT m_descriptorSize = 0;
};
}
