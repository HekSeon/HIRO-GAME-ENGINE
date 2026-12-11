#include "Renderer.h"

#include "BasicShaders.h"
#include "Core/Log.h"
#include "D3D12Renderer.h"
#include "OpenGLRenderer.h"
#ifdef HIRO_ENABLE_VULKAN
#include "VulkanRenderer.h"
#endif
#include "Graphics/D3D11Device.h"
#include "Graphics/Swapchain/SwapChain.h"

#include <algorithm>
#include <cmath>

namespace Hiro
{
namespace
{
class D3D11Renderer final : public RenderBackend
{
public:
    bool Initialize(HWND window) override;
    bool Resize(UINT width, UINT height) override;
    bool Render(const SceneFrame& frame) override;

private:
    bool CreateBackBufferView();
    D3D11Device m_device;
    SwapChain m_swapChain;
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> m_backBufferView;
    Microsoft::WRL::ComPtr<ID3D11Buffer> m_vertices;
    Microsoft::WRL::ComPtr<ID3D11Buffer> m_transform;
    Microsoft::WRL::ComPtr<ID3D11VertexShader> m_vertexShader;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> m_pixelShader;
    Microsoft::WRL::ComPtr<ID3D11InputLayout> m_layout;
    D3D11_VIEWPORT m_viewport{};
    UINT m_vertexCapacity = 0;
    UINT m_width = 0;
    UINT m_height = 0;
};

bool D3D11Renderer::CreateBackBufferView()
{
    Microsoft::WRL::ComPtr<ID3D11Texture2D> backBuffer;
    if (!CheckHResult("DX11 swap chain GetBuffer",
            m_swapChain.Get()->GetBuffer(0, IID_PPV_ARGS(&backBuffer))))
        return false;

    D3D11_TEXTURE2D_DESC size{};
    backBuffer->GetDesc(&size);
    m_width = size.Width;
    m_height = size.Height;
    const auto scene = FitSceneViewport(m_width, m_height);
    m_viewport = {static_cast<float>(scene.left), static_cast<float>(scene.top),
        static_cast<float>(scene.right - scene.left), static_cast<float>(scene.bottom - scene.top), 0, 1};

    return CheckHResult("ID3D11Device::CreateRenderTargetView",
        m_device.GetDevice()->CreateRenderTargetView(backBuffer.Get(), nullptr, &m_backBufferView));
}

bool D3D11Renderer::Resize(UINT width, UINT height)
{
    if (width == 0 || height == 0 || (m_width == width && m_height == height))
        return true;

    // DXGI requires the view to be unbound and released before resizing the buffers.
    m_device.GetDeviceContext()->OMSetRenderTargets(0, nullptr, nullptr);
    m_backBufferView.Reset();
    return CheckHResult("DX11 swap chain ResizeBuffers",
        m_swapChain.Get()->ResizeBuffers(0, width, height, DXGI_FORMAT_UNKNOWN, 0)) && CreateBackBufferView();
}

bool D3D11Renderer::Initialize(HWND window)
{
    if (!m_device.Initialize() || !m_swapChain.Initialize(window, m_device.GetDevice()) || !CreateBackBufferView())
        return false;

    auto* device = m_device.GetDevice();
    Microsoft::WRL::ComPtr<ID3DBlob> vertex, pixel;
    if (!CompileBasicShaders(vertex, pixel))
        return false;

    constexpr D3D11_INPUT_ELEMENT_DESC elements[]{
        {"POSITION", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"COLOR", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, offsetof(PreviewVertex, color), D3D11_INPUT_PER_VERTEX_DATA, 0}
    };
    D3D11_BUFFER_DESC transform{};
    transform.ByteWidth = sizeof(float) * 8;
    transform.Usage = D3D11_USAGE_IMMUTABLE;
    transform.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    constexpr float identity[]{0, 0, 1, 0, 1, 1, 1, 1};
    const D3D11_SUBRESOURCE_DATA initial{identity, 0, 0};
    return CheckHResult("ID3D11Device::CreateVertexShader", device->CreateVertexShader(
            vertex->GetBufferPointer(), vertex->GetBufferSize(), nullptr, &m_vertexShader)) &&
        CheckHResult("ID3D11Device::CreatePixelShader", device->CreatePixelShader(
            pixel->GetBufferPointer(), pixel->GetBufferSize(), nullptr, &m_pixelShader)) &&
        CheckHResult("ID3D11Device::CreateInputLayout", device->CreateInputLayout(
            elements, 2, vertex->GetBufferPointer(), vertex->GetBufferSize(), &m_layout)) &&
        CheckHResult("ID3D11Device::CreateBuffer (transform)", device->CreateBuffer(&transform, &initial, &m_transform));
}

bool D3D11Renderer::Render(const SceneFrame& frame)
{
    auto* context = m_device.GetDeviceContext();
    auto* target = m_backBufferView.Get();
    UINT vertexCount = 0;
    for (const auto& mesh : frame.meshes)
        vertexCount += GetMeshRange(mesh.shape).count;
    if (vertexCount > m_vertexCapacity)
    {
        const UINT capacity = (std::max)(vertexCount, (std::max)(1024u, m_vertexCapacity * 2));
        D3D11_BUFFER_DESC buffer{};
        buffer.ByteWidth = capacity * sizeof(PreviewVertex);
        buffer.Usage = D3D11_USAGE_DYNAMIC;
        buffer.BindFlags = D3D11_BIND_VERTEX_BUFFER;
        buffer.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        if (!CheckHResult("ID3D11Device::CreateBuffer (scene vertices)",
            m_device.GetDevice()->CreateBuffer(&buffer, nullptr, m_vertices.ReleaseAndGetAddressOf())))
            return false;
        m_vertexCapacity = capacity;
    }
    if (vertexCount)
    {
        // Submit the pixel art and overlays in one ordered batch.
        D3D11_MAPPED_SUBRESOURCE mapped{};
        if (!CheckHResult("ID3D11DeviceContext::Map (scene vertices)",
            context->Map(m_vertices.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)))
            return false;
        auto* destination = static_cast<PreviewVertex*>(mapped.pData);
        for (const auto& mesh : frame.meshes)
        {
            const auto range = GetMeshRange(mesh.shape);
            const float cosine = std::cos(mesh.meshRotation) * mesh.meshScale;
            const float sine = std::sin(mesh.meshRotation) * mesh.meshScale;
            for (UINT index = range.first; index < range.first + range.count; ++index)
            {
                const auto& vertex = PreviewVertices[index];
                const float y = vertex.position[1] * mesh.verticalAspect;
                *destination++ = {{cosine * vertex.position[0] - sine * y + mesh.meshPosition[0],
                    sine * vertex.position[0] + cosine * y + mesh.meshPosition[1]},
                    {vertex.color[0] * mesh.tint[0], vertex.color[1] * mesh.tint[1], vertex.color[2] * mesh.tint[2]}};
            }
        }
        context->Unmap(m_vertices.Get(), 0);
    }
    auto* vertices = m_vertices.Get();
    constexpr UINT stride = sizeof(PreviewVertex);
    constexpr UINT offset = 0;
    auto* transform = m_transform.Get();
    // Direct3D 11 constant-buffer storage is aligned to a full 16-byte register.
    context->VSSetConstantBuffers(0, 1, &transform);
    context->ClearRenderTargetView(target, frame.background.data());
    context->OMSetRenderTargets(1, &target, nullptr);
    context->RSSetViewports(1, &m_viewport);
    context->IASetInputLayout(m_layout.Get());
    context->IASetVertexBuffers(0, 1, &vertices, &stride, &offset);
    context->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    context->VSSetShader(m_vertexShader.Get(), nullptr, 0);
    context->PSSetShader(m_pixelShader.Get(), nullptr, 0);
    if (vertexCount)
        context->Draw(vertexCount, 0);
    return m_swapChain.Present();
}
}

std::unique_ptr<RenderBackend> CreateRenderer(GraphicsApi api, HWND window)
{
    std::unique_ptr<RenderBackend> renderer;
    switch (api)
    {
    case GraphicsApi::Direct3D11:
        renderer = std::make_unique<D3D11Renderer>();
        break;
    case GraphicsApi::Direct3D12:
        renderer = std::make_unique<D3D12Renderer>();
        break;
    case GraphicsApi::OpenGL:
        renderer = std::make_unique<OpenGLRenderer>();
        break;
    case GraphicsApi::Vulkan:
#ifdef HIRO_ENABLE_VULKAN
        renderer = std::make_unique<VulkanRenderer>();
#else
        LogError("This build has Vulkan disabled. Configure with HIRO_ENABLE_VULKAN=ON.");
#endif
        break;
    }

    if (!renderer || !renderer->Initialize(window))
        return nullptr;
    return renderer;
}
}
