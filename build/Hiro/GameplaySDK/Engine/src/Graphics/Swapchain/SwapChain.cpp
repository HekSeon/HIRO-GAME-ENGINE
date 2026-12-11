#include "SwapChain.h"
#include "Core/Log.h"

bool SwapChain::Initialize(HWND hwnd, ID3D11Device* device)
{
    Microsoft::WRL::ComPtr<IDXGIDevice> dxgiDevice;
    Microsoft::WRL::ComPtr<IDXGIAdapter> adapter;
    Microsoft::WRL::ComPtr<IDXGIFactory2> factory;
    if (!Hiro::CheckHResult("QueryInterface (IDXGIDevice)",
            device->QueryInterface(IID_PPV_ARGS(&dxgiDevice))) ||
        !Hiro::CheckHResult("IDXGIDevice::GetAdapter", dxgiDevice->GetAdapter(&adapter)) ||
        !Hiro::CheckHResult("IDXGIAdapter::GetParent", adapter->GetParent(IID_PPV_ARGS(&factory))))
        return false;

    // Use flip presentation so DWM can compose the viewport like the DirectX 12 back end.
    DXGI_SWAP_CHAIN_DESC1 description{};
    description.BufferCount = 2;
    description.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    description.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    description.SampleDesc.Count = 1;
    description.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    if (!Hiro::CheckHResult("IDXGIFactory2::CreateSwapChainForHwnd", factory->CreateSwapChainForHwnd(
            device, hwnd, &description, nullptr, nullptr, &m_swapChain)))
        return false;
    factory->MakeWindowAssociation(hwnd, DXGI_MWA_NO_ALT_ENTER);
    return true;
}

bool SwapChain::Present()
{
    return Hiro::CheckHResult("DX11 swap chain Present", m_swapChain->Present(1, 0));
}
