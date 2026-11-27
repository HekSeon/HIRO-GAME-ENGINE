using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

namespace Hiro.SamplePlatformer;

public static class Player
{
    [StructLayout(LayoutKind.Sequential)]
    public struct Step
    {
        public float HorizontalOffset;
        public float VerticalSpeed;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    public static Step UpdateFromNative(float horizontal, int jump, float deltaSeconds,
        float speedMultiplier, float verticalSpeed)
    {
        const float moveSpeed = 0.8f;
        const float jumpSpeed = 1.65f;
        const float gravity = 3.8f;

        if (jump != 0)
            verticalSpeed = jumpSpeed;

        return new Step
        {
            HorizontalOffset = horizontal * moveSpeed * speedMultiplier * deltaSeconds,
            VerticalSpeed = verticalSpeed - gravity * deltaSeconds
        };
    }
}
