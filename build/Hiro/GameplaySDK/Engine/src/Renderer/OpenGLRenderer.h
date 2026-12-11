#pragma once

#include "Renderer.h"

namespace Hiro
{
class OpenGLRenderer final : public RenderBackend
{
public:
    OpenGLRenderer() = default;
    ~OpenGLRenderer() override;
    OpenGLRenderer(const OpenGLRenderer&) = delete;
    OpenGLRenderer& operator=(const OpenGLRenderer&) = delete;

    bool Initialize(HWND window) override;
    bool Resize(UINT width, UINT height) override;
    bool Render(const SceneFrame& frame) override;

private:
    HWND m_window = nullptr;
    HDC m_dc = nullptr;
    HGLRC m_context = nullptr;
    UINT m_width = 0;
    UINT m_height = 0;
};
}
