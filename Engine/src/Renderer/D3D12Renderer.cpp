#include "D3D12Renderer.h"
#include "BasicShaders.h"
#include "Core/Log.h"

#include <cstring>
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
    if (!CheckHResult("CreateDXGIFactory2", CreateDXGIFactory2(0, IID_PPV_ARGS(&factory))) ||
        !CheckHResult("D3D12CreateDevice",
            D3D12CreateDevice(nullptr, D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&m_device))))
        return false;

    D3D12_COMMAND_QUEUE_DESC queueDescription{};
    queueDescription.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
    if (!CheckHResult("ID3D12Device::CreateCommandQueue",
            m_device->CreateCommandQueue(&queueDescription, IID_PPV_ARGS(&m_queue))))
        return false;

    DXGI_SWAP_CHAIN_DESC1 swapDescription{};
    swapDescription.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    swapDescription.SampleDesc.Count = 1;
    swapDescription.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    swapDescription.BufferCount = BufferCount;
    swapDescription.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    ComPtr<IDXGISwapChain1> swapChain;
    if (!CheckHResult("IDXGIFactory::CreateSwapChainForHwnd", factory->CreateSwapChainForHwnd(
            m_queue.Get(), window, &swapDescription, nullptr, nullptr, &swapChain)) ||
        !CheckHResult("QueryInterface (IDXGISwapChain3)", swapChain.As(&m_swapChain)))
        return false;
    factory->MakeWindowAssociation(window, DXGI_MWA_NO_ALT_ENTER);

    D3D12_DESCRIPTOR_HEAP_DESC heapDescription{};
    heapDescription.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
    heapDescription.NumDescriptors = BufferCount;
    if (!CheckHResult("ID3D12Device::CreateDescriptorHeap",
            m_device->CreateDescriptorHeap(&heapDescription, IID_PPV_ARGS(&m_targets))))
        return false;

    m_descriptorSize = m_device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
    if (!CreateBackBufferViews() || !CreatePreviewPipeline())
        return false;

    if (!CheckHResult("ID3D12Device::CreateCommandAllocator",
            m_device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&m_allocator))) ||
        !CheckHResult("ID3D12Device::CreateCommandList",
            m_device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, m_allocator.Get(),
            nullptr, IID_PPV_ARGS(&m_commands))) ||
        !CheckHResult("ID3D12GraphicsCommandList::Close", m_commands->Close()) ||
        !CheckHResult("ID3D12Device::CreateFence",
            m_device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&m_fence))))
        return false;

    m_fenceEvent = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (!m_fenceEvent)
    {
        LogWin32Error("CreateEventW (DX12 fence)", GetLastError());
        return false;
    }
    return true;
}

bool D3D12Renderer::CreateBackBufferViews()
{
    auto target = m_targets->GetCPUDescriptorHandleForHeapStart();
    for (UINT index = 0; index < BufferCount; ++index)
    {
        if (!CheckHResult("DX12 swap chain GetBuffer",
                m_swapChain->GetBuffer(index, IID_PPV_ARGS(&m_buffers[index]))))
            return false;
        m_device->CreateRenderTargetView(m_buffers[index].Get(), nullptr, target);
        target.ptr += m_descriptorSize;
    }
    const auto size = m_buffers[0]->GetDesc();
    m_scissor = {0, 0, static_cast<LONG>(size.Width), static_cast<LONG>(size.Height)};
    const auto scene = FitSceneViewport(m_scissor.right, m_scissor.bottom);
    m_viewport = {static_cast<float>(scene.left), static_cast<float>(scene.top),
        static_cast<float>(scene.right - scene.left), static_cast<float>(scene.bottom - scene.top), 0, 1};
    return true;
}

bool D3D12Renderer::Resize(UINT width, UINT height)
{
    if (width == 0 || height == 0 ||
        (static_cast<UINT>(m_scissor.right) == width && static_cast<UINT>(m_scissor.bottom) == height))
        return true;

    // Render waits for the GPU before returning, so the old buffers are no longer in use.
    for (auto& buffer : m_buffers)
        buffer.Reset();
    return CheckHResult("DX12 swap chain ResizeBuffers",
        m_swapChain->ResizeBuffers(0, width, height, DXGI_FORMAT_UNKNOWN, 0)) && CreateBackBufferViews();
}

bool D3D12Renderer::CreatePreviewPipeline()
{
    ComPtr<ID3DBlob> vertex, pixel, signature;
    D3D12_ROOT_PARAMETER transform{};
    transform.ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
    transform.Constants.Num32BitValues = 8;
    transform.ShaderVisibility = D3D12_SHADER_VISIBILITY_VERTEX;
    D3D12_ROOT_SIGNATURE_DESC root{};
    root.NumParameters = 1;
    root.pParameters = &transform;
    root.Flags = D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;
    if (!CompileBasicShaders(vertex, pixel) ||
        !CheckHResult("D3D12SerializeRootSignature", D3D12SerializeRootSignature(
            &root, D3D_ROOT_SIGNATURE_VERSION_1, &signature, nullptr)) ||
        !CheckHResult("ID3D12Device::CreateRootSignature", m_device->CreateRootSignature(
            0, signature->GetBufferPointer(), signature->GetBufferSize(), IID_PPV_ARGS(&m_rootSignature))))
        return false;

    constexpr D3D12_INPUT_ELEMENT_DESC elements[]{
        {"POSITION", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
        {"COLOR", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, offsetof(PreviewVertex, color),
            D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0}
    };
    D3D12_GRAPHICS_PIPELINE_STATE_DESC pipeline{};
    pipeline.pRootSignature = m_rootSignature.Get();
    pipeline.VS = {vertex->GetBufferPointer(), vertex->GetBufferSize()};
    pipeline.PS = {pixel->GetBufferPointer(), pixel->GetBufferSize()};
    pipeline.InputLayout = {elements, 2};
    pipeline.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
    pipeline.RasterizerState.CullMode = D3D12_CULL_MODE_BACK;
    pipeline.RasterizerState.DepthClipEnable = TRUE;
    pipeline.BlendState.RenderTarget[0] = {FALSE, FALSE, D3D12_BLEND_ONE, D3D12_BLEND_ZERO,
        D3D12_BLEND_OP_ADD, D3D12_BLEND_ONE, D3D12_BLEND_ZERO, D3D12_BLEND_OP_ADD,
        D3D12_LOGIC_OP_NOOP, D3D12_COLOR_WRITE_ENABLE_ALL};
    pipeline.DepthStencilState.DepthFunc = D3D12_COMPARISON_FUNC_ALWAYS;
    pipeline.SampleMask = UINT_MAX;
    pipeline.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    pipeline.NumRenderTargets = 1;
    pipeline.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM;
    pipeline.SampleDesc.Count = 1;
    if (!CheckHResult("ID3D12Device::CreateGraphicsPipelineState",
            m_device->CreateGraphicsPipelineState(&pipeline, IID_PPV_ARGS(&m_pipeline))))
        return false;

    // The preview geometry is small and static, so its vertex buffer can stay in an upload heap.
    D3D12_HEAP_PROPERTIES heap{};
    heap.Type = D3D12_HEAP_TYPE_UPLOAD;
    heap.CreationNodeMask = 1;
    heap.VisibleNodeMask = 1;
    D3D12_RESOURCE_DESC resource{};
    resource.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    resource.Width = sizeof(PreviewVertices);
    resource.Height = 1;
    resource.DepthOrArraySize = 1;
    resource.MipLevels = 1;
    resource.SampleDesc.Count = 1;
    resource.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    if (!CheckHResult("ID3D12Device::CreateCommittedResource (vertices)", m_device->CreateCommittedResource(
            &heap, D3D12_HEAP_FLAG_NONE, &resource, D3D12_RESOURCE_STATE_GENERIC_READ,
            nullptr, IID_PPV_ARGS(&m_vertices))))
        return false;

    constexpr D3D12_RANGE noCpuReads{0, 0};
    void* mapped = nullptr;
    if (!CheckHResult("Map vertex buffer", m_vertices->Map(0, &noCpuReads, &mapped)))
        return false;
    std::memcpy(mapped, PreviewVertices, sizeof(PreviewVertices));
    m_vertices->Unmap(0, nullptr);
    m_vertexView = {m_vertices->GetGPUVirtualAddress(), sizeof(PreviewVertices), sizeof(PreviewVertex)};
    return true;
}

bool D3D12Renderer::Render(const SceneFrame& frame)
{
    if (!CheckHResult("ID3D12CommandAllocator::Reset", m_allocator->Reset()) ||
        !CheckHResult("ID3D12GraphicsCommandList::Reset", m_commands->Reset(m_allocator.Get(), m_pipeline.Get())))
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
    m_commands->ClearRenderTargetView(target, frame.background.data(), 0, nullptr);
    m_commands->SetGraphicsRootSignature(m_rootSignature.Get());
    m_commands->OMSetRenderTargets(1, &target, FALSE, nullptr);
    m_commands->RSSetViewports(1, &m_viewport);
    m_commands->RSSetScissorRects(1, &m_scissor);
    m_commands->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    m_commands->IASetVertexBuffers(0, 1, &m_vertexView);
    for (const auto& mesh : frame.meshes)
    {
        const float properties[8]{mesh.meshPosition[0], mesh.meshPosition[1], mesh.meshScale, mesh.meshRotation,
            mesh.tint[0], mesh.tint[1], mesh.tint[2], mesh.verticalAspect};
        m_commands->SetGraphicsRoot32BitConstants(0, 8, properties, 0);
        const auto range = GetMeshRange(mesh.shape);
        m_commands->DrawInstanced(range.count, 1, range.first, 0);
    }
    std::swap(transition.Transition.StateBefore, transition.Transition.StateAfter);
    m_commands->ResourceBarrier(1, &transition);
    if (!CheckHResult("ID3D12GraphicsCommandList::Close", m_commands->Close()))
        return false;

    ID3D12CommandList* commands[]{m_commands.Get()};
    m_queue->ExecuteCommandLists(1, commands);
    const bool presented = CheckHResult("DX12 swap chain Present", m_swapChain->Present(1, 0));
    // A single allocator is reused each frame, so wait until its commands have finished.
    return WaitForGpu() && presented;
}

bool D3D12Renderer::WaitForGpu()
{
    ++m_fenceValue;
    if (!CheckHResult("ID3D12CommandQueue::Signal", m_queue->Signal(m_fence.Get(), m_fenceValue)) ||
        !CheckHResult("ID3D12Fence::SetEventOnCompletion",
            m_fence->SetEventOnCompletion(m_fenceValue, m_fenceEvent)))
        return false;
    if (WaitForSingleObject(m_fenceEvent, INFINITE) == WAIT_FAILED)
    {
        LogWin32Error("WaitForSingleObject (DX12 fence)", GetLastError());
        return false;
    }
    return CheckHResult("ID3D12Device::GetDeviceRemovedReason", m_device->GetDeviceRemovedReason());
}
}
