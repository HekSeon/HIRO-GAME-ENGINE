using System;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

namespace Hiro.Game;

public static class BackgroundScript
{
    // Keep this signature in sync with the native entry point in ManagedGame.h.
    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    public static float Update(float elapsedSeconds)
    {
        return 0.25f + 0.15f * MathF.Cos(elapsedSeconds);
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    public static float MoveVertical(float current, float direction, float deltaSeconds)
    {
        return current + direction * deltaSeconds * 0.8f;
    }
}
