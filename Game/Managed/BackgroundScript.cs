using System;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

namespace Hiro.Game;

public static class BackgroundScript
{
    public static void UpdateCamera(ref Camera2D camera, float elapsedSeconds)
    {
        // Set camera.X, camera.Y or camera.ZoomPercent to override the gameplay view.
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    public static Camera2D UpdateCameraFromNative(Camera2D camera, float elapsedSeconds)
    {
        UpdateCamera(ref camera, elapsedSeconds);
        return camera;
    }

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
