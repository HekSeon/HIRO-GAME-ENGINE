#include "D3D12Renderer.h"

#include <utility>

using Microsoft::WRL::ComPtr;

namespace Hiro
{
D3D12Renderer::~D3D12Renderer()
{
    if (m_fenceEvent)
        CloseHandle(m_fenceEvent);
}

bool D3D12Renderer::Initialize(HWND window)
{
    ComPtr<IDXGIFactory4> factory;
    if (FAILED(CreateDXGIFactory2(0, IID_PPV_ARGS(&factory))) ||
        FAILED(D3D12CreateDevice(nullptr, D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&m_device))))
        return false;

    D3D12_COMMAND_QUEUE_DESC queueDescription{};
    queueDescription.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
    if (FAILED(m_device->CreateCommandQueue(&queueDescription, IID_PPV_ARGS(&m_queue))))
        return false;

    DXGI_SWAP_CHAIN_DESC1 swapDescription{};
    swapDescription.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    swapDescription.SampleDesc.Count = 1;
    swapDescription.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    swapDescription.BufferCount = BufferCount;
    swapDescription.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    ComPtr<IDXGISwapChain1> swapChain;
    if (FAILED(factory->CreateSwapChainForHwnd(
            m_queue.Get(), window, &swapDescription, nullptr, nullptr, &swapChain)) ||
        FAILED(swapChain.As(&m_swapChain)))
        return false;
    factory->MakeWindowAssociation(window, DXGI_MWA_NO_ALT_ENTER);

    D3D12_DESCRIPTOR_HEAP_DESC heapDescription{};
    heapDescription.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
    heapDescription.NumDescriptors = BufferCount;
    if (FAILED(m_device->CreateDescriptorHeap(&heapDescription, IID_PPV_ARGS(&m_targets))))
        return false;

    m_descriptorSize = m_device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
    auto target = m_targets->GetCPUDescriptorHandleForHeapStart();
    for (UINT index = 0; index < BufferCount; ++index)
    {
        if (FAILED(m_swapChain->GetBuffer(index, IID_PPV_ARGS(&m_buffers[index]))))
            return false;
        m_device->CreateRenderTargetView(m_buffers[index].Get(), nullptr, target);
        target.ptr += m_descriptorSize;
    }

    if (FAILED(m_device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&m_allocator))) ||
        FAILED(m_device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, m_allocator.Get(),
            nullptr, IID_PPV_ARGS(&m_commands))) ||
        FAILED(m_commands->Close()) ||
        FAILED(m_device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&m_fence))))
        return false;

    m_fenceEvent = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    return m_fenceEvent != nullptr;
}

bool D3D12Renderer::Render(const ClearColor& color)
{
    if (FAILED(m_allocator->Reset()) || FAILED(m_commands->Reset(m_allocator.Get(), nullptr)))
        return false;

    const UINT index = m_swapChain->GetCurrentBackBufferIndex();
    auto target = m_targets->GetCPUDescriptorHandleForHeapStart();
    target.ptr += static_cast<SIZE_T>(index) * m_descriptorSize;

    // The swap chain expects PRESENT state when a buffer is handed back to DXGI.
    D3D12_RESOURCE_BARRIER transition{};
    transition.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    transition.Transition.pResource = m_buffers[index].Get();
    transition.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    transition.Transition.StateBefore = D3D12_RESOURCE_STATE_PRESENT;
    transition.Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
    m_commands->ResourceBarrier(1, &transition);
    m_commands->ClearRenderTargetView(target, color.data(), 0, nullptr);
    std::swap(transition.Transition.StateBefore, transition.Transition.StateAfter);
    m_commands->ResourceBarrier(1, &transition);
    if (FAILED(m_commands->Close()))
        return false;

    ID3D12CommandList* commands[]{m_commands.Get()};
    m_queue->ExecuteCommandLists(1, commands);
    const HRESULT presentResult = m_swapChain->Present(1, 0);
    // A single allocator is reused each frame, so wait until its commands have finished.
    return WaitForGpu() && SUCCEEDED(presentResult);
}

bool D3D12Renderer::WaitForGpu()
{
    ++m_fenceValue;
    if (FAILED(m_queue->Signal(m_fence.Get(), m_fenceValue)) ||
        FAILED(m_fence->SetEventOnCompletion(m_fenceValue, m_fenceEvent)))
        return false;
    return WaitForSingleObject(m_fenceEvent, INFINITE) == WAIT_OBJECT_0 &&
        SUCCEEDED(m_device->GetDeviceRemovedReason());
}
}
