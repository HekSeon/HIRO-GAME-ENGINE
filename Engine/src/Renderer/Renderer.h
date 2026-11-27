#pragma once

#include <windows.h>

#include <array>
#include <memory>

namespace Hiro
{
using ClearColor = std::array<float, 4>;
enum class GraphicsApi { Direct3D11, Direct3D12 };

class RenderBackend
{
public:
    virtual ~RenderBackend() = default;
    virtual bool Initialize(HWND window) = 0;
    virtual bool Render(const ClearColor& color) = 0;
};

// Backends own their device, swap chain and synchronization.
std::unique_ptr<RenderBackend> CreateRenderer(GraphicsApi api, HWND window);
}
