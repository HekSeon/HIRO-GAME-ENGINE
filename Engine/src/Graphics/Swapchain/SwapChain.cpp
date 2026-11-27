#include "SwapChain.h"
#include "Core/Log.h"



bool SwapChain::Initialize(HWND hwnd, ID3D11Device* device)
{
	HRESULT hr = device->QueryInterface(__uuidof(IDXGIDevice), &dxgiDevice);
	if (!Hiro::CheckHResult("QueryInterface (IDXGIDevice)", hr))
		return false;

	hr = dxgiDevice->GetAdapter(&adapter);
	if (!Hiro::CheckHResult("IDXGIDevice::GetAdapter", hr))
		return false;

	hr = adapter->GetParent(__uuidof(IDXGIFactory), &factory);
	if (!Hiro::CheckHResult("IDXGIAdapter::GetParent", hr))
		return false;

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

	return Hiro::CheckHResult("IDXGIFactory::CreateSwapChain", hr);
	
}

bool SwapChain::Present()
{
    return Hiro::CheckHResult("DX11 swap chain Present", m_swapChain->Present(1, 0));
}
