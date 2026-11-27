#pragma once

class ManagedGame
{
public:
    bool Initialize();
    float Update(float elapsedSeconds) const { return m_update(elapsedSeconds); }
    float MoveVertical(float current, float direction, float deltaSeconds) const
    {
        return m_moveVertical(current, direction, deltaSeconds);
    }

private:
    using UpdateFunction = float(__cdecl*)(float elapsedSeconds);
    UpdateFunction m_update = nullptr;
    using MoveFunction = float(__cdecl*)(float, float, float);
    MoveFunction m_moveVertical = nullptr;
};
