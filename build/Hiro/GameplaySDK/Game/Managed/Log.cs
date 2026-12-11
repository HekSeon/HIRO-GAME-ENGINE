using System;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

namespace Hiro.Engine;

public static class Log
{
    // Values match the native log levels at the hosting boundary.
    private enum Level { Info, Error, Warning }

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate void NativeWrite(Level level, [MarshalAs(UnmanagedType.LPUTF8Str)] string message);

    private static NativeWrite? write;

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static void InitializeFromNative(IntPtr callback)
    {
        InitializeSink(callback);
    }

    internal static void InitializeSink(IntPtr callback) =>
        write = Marshal.GetDelegateForFunctionPointer<NativeWrite>(callback);

    public static void Info(string message) => Write(Level.Info, message);
    public static void Warning(string message) => Write(Level.Warning, message);
    public static void Error(string message) => Write(Level.Error, message);

    private static void Write(Level level, string message)
    {
        ArgumentNullException.ThrowIfNull(message);
        if (write is { } sink)
            sink(level, message);
        else
        {
            var output = level == Level.Info ? Console.Out : Console.Error;
            output.WriteLine($"[{level.ToString().ToUpperInvariant()}] {message}");
        }
    }
}
