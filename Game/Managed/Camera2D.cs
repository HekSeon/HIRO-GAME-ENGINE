using System.Runtime.InteropServices;

namespace Hiro.Game;

[StructLayout(LayoutKind.Sequential)]
public struct Camera2D
{
    public int X;
    public int Y;
    public int ZoomPercent;
}
