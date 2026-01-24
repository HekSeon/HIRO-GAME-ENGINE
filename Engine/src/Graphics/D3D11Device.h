#pragma once

#include <d3d11.h>
#include <wrl.h>

class D3D11Device
{
public:
	bool Initialize();

	ID3D11Device* GetDevice() const { return m_device.Get(); }
	ID3D11DeviceContext* GetDeviceContext() const { return m_deviceContext.Get(); }
private:
	Microsoft::WRL::ComPtr<ID3D11Device> m_device;
	Microsoft::WRL::ComPtr<ID3D11DeviceContext> m_deviceContext;
};