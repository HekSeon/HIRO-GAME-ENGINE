#pragma once

#include <windows.h>
#include <array>

namespace Hiro
{
// The game and editor each run a single input loop on their window thread.
class KeyboardInput
{
public:
    bool Handle(const MSG& message)
    {
        if (message.message != WM_KEYDOWN && message.message != WM_KEYUP)
            return false;
        if (message.wParam == 'R')
        {
            // Ignore key repeats so holding R does not continuously reset the scene.
            if (message.message == WM_KEYDOWN && (message.lParam & (1L << 30)) == 0)
                m_restart = true;
            return true;
        }
        if (message.wParam >= m_keys.size())
            return false;
        if ((message.wParam >= 'A' && message.wParam <= 'Z') ||
            (message.wParam >= '0' && message.wParam <= '9'))
        {
            m_keys[message.wParam] = message.message == WM_KEYDOWN;
            return true;
        }
        switch (message.wParam)
        {
        case VK_LEFT: case VK_RIGHT: case VK_UP: case VK_DOWN:
        case VK_SPACE:
            m_keys[message.wParam] = message.message == WM_KEYDOWN;
            return true;
        default:
            return false;
        }
    }

    std::array<float, 2> Direction() const
    {
        return {static_cast<float>(m_keys[VK_RIGHT] || m_keys['D']) - (m_keys[VK_LEFT] || m_keys['A']),
            static_cast<float>(m_keys[VK_UP] || m_keys['W']) - (m_keys[VK_DOWN] || m_keys['S'])};
    }

    bool JumpPressed() const { return m_keys[VK_UP] || m_keys['W'] || m_keys[VK_SPACE]; }
    bool IsDown(int key) const { return m_keys[static_cast<size_t>(key)]; }

    bool TakeRestart()
    {
        const bool requested = m_restart;
        m_restart = false;
        return requested;
    }

    void Clear()
    {
        m_keys.fill(false);
        m_restart = false;
    }

private:
    std::array<bool, 256> m_keys{};
    bool m_restart = false;
};

inline thread_local KeyboardInput GameplayKeyboard;
}
