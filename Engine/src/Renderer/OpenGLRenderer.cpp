#include "OpenGLRenderer.h"
#include "BasicShaders.h"
#include "Core/Log.h"

#include <GL/gl.h>
#include <cmath>

namespace Hiro
{
OpenGLRenderer::~OpenGLRenderer()
{
    if (m_context)
    {
        if (wglGetCurrentContext() == m_context)
            wglMakeCurrent(nullptr, nullptr);
        wglDeleteContext(m_context);
    }
    if (m_dc)
        ReleaseDC(m_window, m_dc);
}

bool OpenGLRenderer::Initialize(HWND window)
{
    m_window = window;
    m_dc = GetDC(window);
    if (!m_dc)
    {
        LogWin32Error("GetDC (OpenGL)", GetLastError());
        return false;
    }

    PIXELFORMATDESCRIPTOR format{};
    format.nSize = sizeof(format);
    format.nVersion = 1;
    format.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    format.iPixelType = PFD_TYPE_RGBA;
    format.cColorBits = 24;
    const int index = ChoosePixelFormat(m_dc, &format);
    if (index == 0 || !SetPixelFormat(m_dc, index, &format))
    {
        LogWin32Error("Choose or set OpenGL pixel format", GetLastError());
        return false;
    }

    m_context = wglCreateContext(m_dc);
    if (!m_context)
    {
        LogWin32Error("wglCreateContext", GetLastError());
        return false;
    }

    RECT client{};
    if (!GetClientRect(window, &client))
    {
        LogWin32Error("GetClientRect (OpenGL)", GetLastError());
        return false;
    }
    return Resize(client.right, client.bottom);
}

bool OpenGLRenderer::Resize(UINT width, UINT height)
{
    m_width = width;
    m_height = height;
    return true;
}

bool OpenGLRenderer::Render(const SceneFrame& frame)
{
    if (m_width == 0 || m_height == 0)
        return true;
    if (wglGetCurrentContext() != m_context && !wglMakeCurrent(m_dc, m_context))
    {
        LogWin32Error("wglMakeCurrent", GetLastError());
        return false;
    }

    const auto scene = FitSceneViewport(m_width, m_height);
    glViewport(scene.left, static_cast<GLsizei>(m_height) - scene.bottom,
        scene.right - scene.left, scene.bottom - scene.top);
    glClearColor(frame.background[0], frame.background[1], frame.background[2], frame.background[3]);
    glClear(GL_COLOR_BUFFER_BIT);

    // The Windows compatibility context can draw the shared preview geometry without extensions.
    glBegin(GL_TRIANGLES);
    for (const auto& mesh : frame.meshes)
    {
        const auto range = GetMeshRange(mesh.shape);
        const float cosine = std::cos(mesh.meshRotation) * mesh.meshScale;
        const float sine = std::sin(mesh.meshRotation) * mesh.meshScale;
        for (UINT index = range.first; index < range.first + range.count; ++index)
        {
            const auto& vertex = PreviewVertices[index];
            glColor3f(vertex.color[0] * mesh.tint[0], vertex.color[1] * mesh.tint[1], vertex.color[2] * mesh.tint[2]);
            const float y = vertex.position[1] * mesh.verticalAspect;
            glVertex2f(cosine * vertex.position[0] - sine * y + mesh.meshPosition[0],
                sine * vertex.position[0] + cosine * y + mesh.meshPosition[1]);
        }
    }
    glEnd();

    if (const auto error = glGetError(); error != GL_NO_ERROR)
    {
        LogError(std::format("OpenGL draw error (0x{:04X}).", error).c_str());
        return false;
    }
    if (!SwapBuffers(m_dc))
    {
        LogWin32Error("SwapBuffers (OpenGL)", GetLastError());
        return false;
    }
    return true;
}
}
