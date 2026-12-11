#pragma once

#include <d3d11.h>
#include <dxgi1_2.h>
#include <wrl/client.h>

class SwapChain
{
public:
    bool Initialize(HWND hwnd, ID3D11Device* device);
    IDXGISwapChain1* Get() const { return m_swapChain.Get(); }
    bool Present();

private:
    Microsoft::WRL::ComPtr<IDXGISwapChain1> m_swapChain;
};
