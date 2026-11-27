#pragma once

#include <d3d11.h>
#include <dxgi.h>
#include <wrl/client.h>

class SwapChain
{
public:
    bool Initialize(HWND hwnd, ID3D11Device* device);
    IDXGISwapChain* Get() const { return m_swapChain.Get(); }
    bool Present();

private:
    Microsoft::WRL::ComPtr<IDXGIDevice> dxgiDevice;
    Microsoft::WRL::ComPtr<IDXGIAdapter> adapter;
    Microsoft::WRL::ComPtr<IDXGIFactory> factory;
    Microsoft::WRL::ComPtr<IDXGISwapChain> m_swapChain;
};
