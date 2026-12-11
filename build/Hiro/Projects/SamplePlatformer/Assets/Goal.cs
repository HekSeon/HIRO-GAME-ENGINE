using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using Hiro.Engine;

namespace Hiro.SamplePlatformer;

public static class Goal
{
    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    public static void OnReachedFromNative()
    {
        Log.Info("Goal reached!");
    }
}
