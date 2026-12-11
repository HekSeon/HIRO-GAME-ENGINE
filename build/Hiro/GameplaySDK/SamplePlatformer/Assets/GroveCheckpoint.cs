using Hiro.Engine;

namespace Hiro.Components;

public static class GroveCheckpoint
{
    public static void BeginPlay(uint objectIndex, int value)
    {
        Log.Info("Managed component started on the grove checkpoint.");
        Log.Info($"Managed component value: {value}");
    }
}
