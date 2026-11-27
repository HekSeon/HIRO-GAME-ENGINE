#pragma once

#include <d3dcompiler.h>
#include <wrl/client.h>

namespace Hiro
{
struct PreviewVertex
{
    float position[2];
    float color[3];
};

inline constexpr PreviewVertex PreviewTriangle[]{
    {{ 0.00f,  0.60f}, {1.00f, 0.64f, 0.15f}},
    {{ 0.43f, -0.45f}, {0.96f, 0.30f, 0.24f}},
    {{-0.43f, -0.45f}, {0.22f, 0.72f, 0.96f}}
};

bool CompileBasicShaders(Microsoft::WRL::ComPtr<ID3DBlob>& vertex,
    Microsoft::WRL::ComPtr<ID3DBlob>& pixel);
}
