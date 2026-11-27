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
        if (message.wParam < VK_LEFT || message.wParam > VK_DOWN)
            return false;

        m_arrows[message.wParam - VK_LEFT] = message.message == WM_KEYDOWN;
        return true;
    }

    std::array<float, 2> Direction() const
    {
        const auto down = [&](unsigned key) { return static_cast<float>(m_arrows[key - VK_LEFT]); };
        return {down(VK_RIGHT) - down(VK_LEFT), down(VK_UP) - down(VK_DOWN)};
    }

    bool TakeRestart()
    {
        const bool requested = m_restart;
        m_restart = false;
        return requested;
    }

    void Clear()
    {
        m_arrows.fill(false);
        m_restart = false;
    }

private:
    std::array<bool, 4> m_arrows{};
    bool m_restart = false;
};

inline thread_local KeyboardInput GameplayKeyboard;
}
