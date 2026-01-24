#include "SwapChain.h"

using namespace Microsoft::WRL;

bool SwapChain::Initialize(HWND hwnd, ID3D11Device* device)
{
	ComPtr<IDXGIDevice> dxgiDevice;
	HRESULT hr = device->QueryInterface(__uuidof(IDXGIDevice), &dxgiDevice);
	if (FAILED(hr))	return false;

	ComPtr<IDXGIAdapter> adapter;
	hr = dxgiDevice->GetAdapter(&adapter);
	if (FAILED(hr)) return false;

	ComPtr<IDXGIFactory> factory;
	hr = adapter->GetParent(__uuidof(IDXGIFactory), &factory);
	if (FAILED(hr)) return false;

	DXGI_SWAP_CHAIN_DESC swapChainDesc{};
	swapChainDesc.BufferCount = 1;
	swapChainDesc.BufferDesc.Width = 0;
	swapChainDesc.BufferDesc.Height = 0;
	swapChainDesc.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	swapChainDesc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
	swapChainDesc.OutputWindow = hwnd;
	swapChainDesc.SampleDesc.Count = 1;
	swapChainDesc.Windowed = TRUE;
	swapChainDesc.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

	hr = factory->CreateSwapChain(
		device, &swapChainDesc, &m_swapChain);

	return SUCCEEDED(hr);
	
}

void SwapChain::Present()
{
	if (m_swapChain)
	{
		m_swapChain->Present(1, 0);
	}
}