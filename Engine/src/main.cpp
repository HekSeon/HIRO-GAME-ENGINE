//============================
//
//============================

	
#include	<windows.h>
#include	<cstdio>
#include	"Graphics/D3D11Device.h"
#include	"Graphics/SwapChain.h"


#define SCREEN_WIGHT = 1280;
#define SCREEN_HIGHT = 720;

LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
	if (msg == WM_DESTROY)
	{
		PostQuitMessage(0);
		return 0;
	}
	return DefWindowProc(hwnd, msg, wParam, lParam);

}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR, int nCmdShow)
{
	//Debug Console
	AllocConsole();
	FILE* fp;
	freopen_s(&fp, "CONOUT$", "w", stdout);
	freopen_s(&fp, "CONOUT$", "w", stderr);

	printf("DX11 Engine booting\n");

	const wchar_t* CLASS_NAME = L"DX11Window";

	WNDCLASSEXW  wc{};
	wc.cbSize = sizeof(WNDCLASSEXW);
	wc.lpfnWndProc = WindowProc;
	wc.hInstance = hInstance;
	wc.lpszClassName = CLASS_NAME;

	RegisterClassExW(&wc);

	HWND hwnd = CreateWindowExW(
		0,
		CLASS_NAME,
		L"DirectX 11 Window",
		WS_OVERLAPPEDWINDOW,
		CW_USEDEFAULT, CW_USEDEFAULT,
		1280,
		720,
		nullptr,
		nullptr,
		hInstance,
		nullptr
	);

	D3D11Device device;
	device.Initialize();
	
	SwapChain swapchain;
	swapchain.Initialize(hwnd, device.GetDevice());

	ShowWindow(hwnd, nCmdShow);
	MSG msg{};
	while (msg.message != WM_QUIT)
	{
		if (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE))
		{
			TranslateMessage(&msg);
			DispatchMessage(&msg);
		}
		else
		{
			swapchain.Present();
			
		}
	}

	printf("Engine Shutdown");
	FreeConsole();
	return 0;

}
