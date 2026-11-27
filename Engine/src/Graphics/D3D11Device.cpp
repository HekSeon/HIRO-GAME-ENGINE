#include "D3D11Device.h"
#include "Core/Log.h"

bool D3D11Device::Initialize()
{
	UINT createDeviceFlags = 0;

	D3D_FEATURE_LEVEL featureLevels[] =
	{
		D3D_FEATURE_LEVEL_11_0
	};

	D3D_FEATURE_LEVEL featureLevel;

	HRESULT hr = D3D11CreateDevice(
		NULL,
		D3D_DRIVER_TYPE_HARDWARE,
		NULL,
		createDeviceFlags,
		featureLevels,
		1,
		D3D11_SDK_VERSION,
		&m_device,
		&featureLevel,
		&m_deviceContext
	);

	return Hiro::CheckHResult("D3D11CreateDevice", hr);
}
