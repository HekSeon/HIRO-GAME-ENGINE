#pragma once

#include <windows.h>

#include <array>
#include <memory>
#include <vector>

namespace Hiro
{
using ClearColor = std::array<float, 4>;
enum class MeshShape { Triangle, Quad };
struct MeshDraw
{
    std::array<float, 2> meshPosition{};
    float meshScale = 1.0f;
    float meshRotation = 0.0f;
    MeshShape shape = MeshShape::Triangle;
    std::array<float, 3> tint{1.0f, 1.0f, 1.0f};
};
struct SceneFrame
{
    ClearColor background;
    std::vector<MeshDraw> meshes;
};
enum class GraphicsApi { Direct3D11, Direct3D12, OpenGL, Vulkan };

class RenderBackend
{
public:
    virtual ~RenderBackend() = default;
    virtual bool Initialize(HWND window) = 0;
    virtual bool Resize(UINT width, UINT height) = 0;
    virtual bool Render(const SceneFrame& frame) = 0;
};

// Backends own their device, swap chain and synchronization.
std::unique_ptr<RenderBackend> CreateRenderer(GraphicsApi api, HWND window);
}
