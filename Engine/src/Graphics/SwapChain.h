#pragma once

#include "main.h"

using namespace Microsoft::WRL;

class SwapChain
{
public:

	bool Initialize(HWND hwnd, ID3D11Device* device);
	void Present();

private:
	ComPtr<IDXGIDevice> dxgiDevice;
	ComPtr<IDXGIAdapter> adapter;
	ComPtr<IDXGIFactory> factory;
	Microsoft::WRL::ComPtr<IDXGISwapChain> m_swapChain;
};
