#pragma once

#include <windows.h>

#include <array>
#include <memory>
#include <vector>

namespace Hiro
{
using ClearColor = std::array<float, 4>;
enum class MeshShape { Triangle, Quad, EditorLine, EditorArrow, EditorOutline, ArtRectangle };
struct MeshDraw
{
    std::array<float, 2> meshPosition{};
    float meshScale = 1.0f;
    float meshRotation = 0.0f;
    MeshShape shape = MeshShape::Triangle;
    std::array<float, 3> tint{1.0f, 1.0f, 1.0f};
    float verticalAspect = 1.0f;
};
struct SceneFrame
{
    ClearColor background;
    std::vector<MeshDraw> meshes;
};
enum class GraphicsApi { Direct3D11, Direct3D12, OpenGL, Vulkan };

// Coordinates use a top-left origin on every backend and in editor hit testing.
inline RECT FitSceneViewport(LONG width, LONG height)
{
    if (width <= 0 || height <= 0)
        return {};
    const LONG fittedWidth = width * 9 > height * 16 ? height * 16 / 9 : width;
    const LONG fittedHeight = width * 9 < height * 16 ? width * 9 / 16 : height;
    const LONG left = (width - fittedWidth) / 2;
    const LONG top = (height - fittedHeight) / 2;
    return {left, top, left + fittedWidth, top + fittedHeight};
}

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
