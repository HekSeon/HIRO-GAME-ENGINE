#pragma once

class ManagedGame
{
public:
    bool Initialize();
    float Update(float elapsedSeconds) const { return m_update(elapsedSeconds); }

private:
    using UpdateFunction = float(__cdecl*)(float elapsedSeconds);
    UpdateFunction m_update = nullptr;
};
