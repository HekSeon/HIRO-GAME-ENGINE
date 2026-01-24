#pragma once

#include <windows.h>
#include <d3d11.h>
#include <dxgi.h>
#include <wrl.h>

class SwapChain
{
public:

	bool Initialize(HWND hwnd, ID3D11Device* device);
	void Present();

private:
	Microsoft::WRL::ComPtr<IDXGISwapChain> m_swapChain;
};
