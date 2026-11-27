#include "Renderer.h"

#include "Core/Log.h"
#include "D3D12Renderer.h"
#include "Graphics/D3D11Device.h"
#include "Graphics/Swapchain/SwapChain.h"

namespace Hiro
{
namespace
{
class D3D11Renderer final : public RenderBackend
{
public:
    bool Initialize(HWND window) override;
    bool Render(const ClearColor& color) override;

private:
    D3D11Device m_device;
    SwapChain m_swapChain;
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> m_backBufferView;
};

bool D3D11Renderer::Initialize(HWND window)
{
    if (!m_device.Initialize() || !m_swapChain.Initialize(window, m_device.GetDevice()))
        return false;

    Microsoft::WRL::ComPtr<ID3D11Texture2D> backBuffer;
    if (!CheckHResult("DX11 swap chain GetBuffer",
            m_swapChain.Get()->GetBuffer(0, IID_PPV_ARGS(&backBuffer))))
        return false;

    // The view gives Direct3D access to the back buffer that Present displays.
    return CheckHResult("ID3D11Device::CreateRenderTargetView", m_device.GetDevice()->CreateRenderTargetView(
        backBuffer.Get(), nullptr, &m_backBufferView));
}

bool D3D11Renderer::Render(const ClearColor& color)
{
    m_device.GetDeviceContext()->ClearRenderTargetView(m_backBufferView.Get(), color.data());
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
    }

    if (!renderer || !renderer->Initialize(window))
        return nullptr;
    return renderer;
}
}
