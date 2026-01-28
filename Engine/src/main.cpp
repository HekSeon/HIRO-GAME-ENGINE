//============================
//
//============================

	
#include	<windows.h>
#include	<cstdio>
#include	"Graphics/D3D11Device.h"
#include	"Graphics/Swapchain/SwapChain.h"
#include	"main.h"


#define ENGINE_NAME L"HIRO ENGINE"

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

	printf("HIRO Engine booting\n");

	const wchar_t* CLASS_NAME = L"HIRO ENGINE";

	WNDCLASSEXW  wc{};
	wc.cbSize = sizeof(WNDCLASSEXW);
	wc.lpfnWndProc = WindowProc;
	wc.hInstance = hInstance;
	wc.lpszClassName = CLASS_NAME;

	RegisterClassExW(&wc);

	HWND hwnd = CreateWindowExW(
		0,
		CLASS_NAME,
		ENGINE_NAME,
		WS_OVERLAPPEDWINDOW,
		CW_USEDEFAULT, CW_USEDEFAULT,
		SCREEN_WIDTH,
		SCREEN_HEIGHT,
		NULL,
		NULL,
		hInstance,
		NULL
	);

	D3D11Device device;
	device.Initialize();
	
	SwapChain swapchain;
	swapchain.Initialize(hwnd, device.GetDevice());

	ShowWindow(hwnd, nCmdShow);
	MSG msg{};
	while (msg.message != WM_QUIT)
	{
		if (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE))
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
