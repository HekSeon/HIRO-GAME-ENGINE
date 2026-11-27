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

    void Clear() { m_arrows.fill(false); }

private:
    std::array<bool, 4> m_arrows{};
};

inline thread_local KeyboardInput GameplayKeyboard;
}
