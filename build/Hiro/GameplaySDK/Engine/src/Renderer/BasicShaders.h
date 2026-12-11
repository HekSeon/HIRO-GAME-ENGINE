#pragma once

#include "Renderer.h"
#include <d3dcompiler.h>
#include <wrl/client.h>

namespace Hiro
{
struct PreviewVertex
{
    float position[2];
    float color[3];
};

inline constexpr PreviewVertex PreviewVertices[]{
    {{ 0.00f,  0.60f}, {1.00f, 0.64f, 0.15f}},
    {{ 0.43f, -0.45f}, {0.96f, 0.30f, 0.24f}},
    {{-0.43f, -0.45f}, {0.22f, 0.72f, 0.96f}},
    {{-0.32f,  0.44f}, {0.25f, 0.87f, 0.69f}},
    {{ 0.32f,  0.44f}, {0.26f, 0.65f, 0.94f}},
    {{ 0.32f, -0.44f}, {0.51f, 0.41f, 0.92f}},
    {{-0.32f,  0.44f}, {0.25f, 0.87f, 0.69f}},
    {{ 0.32f, -0.44f}, {0.51f, 0.41f, 0.92f}},
    {{-0.32f, -0.44f}, {0.39f, 0.86f, 0.59f}},
    {{-1.0f,  0.002f}, {1.0f, 1.0f, 1.0f}},
    {{ 1.0f,  0.002f}, {1.0f, 1.0f, 1.0f}},
    {{ 1.0f, -0.002f}, {1.0f, 1.0f, 1.0f}},
    {{-1.0f,  0.002f}, {1.0f, 1.0f, 1.0f}},
    {{ 1.0f, -0.002f}, {1.0f, 1.0f, 1.0f}},
    {{-1.0f, -0.002f}, {1.0f, 1.0f, 1.0f}},
    {{0.0f,  0.028f}, {1.0f, 1.0f, 1.0f}},
    {{0.8f,  0.028f}, {1.0f, 1.0f, 1.0f}},
    {{0.8f, -0.028f}, {1.0f, 1.0f, 1.0f}},
    {{0.0f,  0.028f}, {1.0f, 1.0f, 1.0f}},
    {{0.8f, -0.028f}, {1.0f, 1.0f, 1.0f}},
    {{0.0f, -0.028f}, {1.0f, 1.0f, 1.0f}},
    {{0.76f,  0.14f}, {1.0f, 1.0f, 1.0f}},
    {{1.00f,  0.00f}, {1.0f, 1.0f, 1.0f}},
    {{0.76f, -0.14f}, {1.0f, 1.0f, 1.0f}},
    {{-1.0f,  0.024f}, {1.0f, 1.0f, 1.0f}},
    {{ 1.0f,  0.024f}, {1.0f, 1.0f, 1.0f}},
    {{ 1.0f, -0.024f}, {1.0f, 1.0f, 1.0f}},
    {{-1.0f,  0.024f}, {1.0f, 1.0f, 1.0f}},
    {{ 1.0f, -0.024f}, {1.0f, 1.0f, 1.0f}},
    {{-1.0f, -0.024f}, {1.0f, 1.0f, 1.0f}},
    {{-1.0f,  1.0f}, {1.0f, 1.0f, 1.0f}},
    {{ 1.0f,  1.0f}, {1.0f, 1.0f, 1.0f}},
    {{ 1.0f, -1.0f}, {1.0f, 1.0f, 1.0f}},
    {{-1.0f,  1.0f}, {1.0f, 1.0f, 1.0f}},
    {{ 1.0f, -1.0f}, {1.0f, 1.0f, 1.0f}},
    {{-1.0f, -1.0f}, {1.0f, 1.0f, 1.0f}}
};

struct MeshRange { UINT first; UINT count; };
inline constexpr MeshRange GetMeshRange(MeshShape shape)
{
    switch (shape)
    {
    case MeshShape::Quad: return {3, 6};
    case MeshShape::EditorLine: return {9, 6};
    case MeshShape::EditorArrow: return {15, 9};
    case MeshShape::EditorOutline: return {24, 6};
    case MeshShape::ArtRectangle: return {30, 6};
    default: return {0, 3};
    }
}

bool CompileBasicShaders(Microsoft::WRL::ComPtr<ID3DBlob>& vertex,
    Microsoft::WRL::ComPtr<ID3DBlob>& pixel);
}
