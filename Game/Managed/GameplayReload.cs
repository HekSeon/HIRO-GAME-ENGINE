using System;
using System.IO;
using System.Reflection;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Runtime.Loader;

namespace Hiro.Engine;

internal static unsafe class GameplayReload
{
    private static AssemblyLoadContext? current;

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static int BeginComponent(char* name, uint objectIndex, int value)
    {
        try
        {
            var type = typeof(GameplayReload).Assembly.GetType($"Hiro.Components.{new string(name)}");
            const BindingFlags flags = BindingFlags.Public | BindingFlags.Static;
            var method = type?.GetMethod("BeginPlay", flags, binder: null,
                types: new[] { typeof(uint), typeof(int) }, modifiers: null);
            if (method?.ReturnType == typeof(void))
            {
                method.Invoke(null, new object[] { objectIndex, value });
                return 1;
            }
            method = type?.GetMethod("BeginPlay", flags, binder: null, types: new[] { typeof(uint) }, modifiers: null);
            if (method is null || method.ReturnType != typeof(void))
                return 0;
            method.Invoke(null, new object[] { objectIndex });
            return 1;
        }
        catch (Exception error)
        {
            Log.Error($"Component BeginPlay failed: {error.GetBaseException().Message}");
            return 0;
        }
    }

    // This bootstrap runs in the original assembly. Each gameplay generation has its own context.
    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static int Load(char* path, IntPtr logger, IntPtr* functions)
    {
        var candidate = new AssemblyLoadContext("Hiro gameplay", isCollectible: true);
        Log.InitializeSink(logger);
        try
        {
            using var stream = File.OpenRead(new string(path));
            var assembly = candidate.LoadFromStream(stream);
            var bindLog = (delegate* unmanaged[Cdecl]<IntPtr, void>)Bind(assembly, "Hiro.Engine.Log", "InitializeFromNative");
            Span<IntPtr> entries = stackalloc IntPtr[]
            {
                Bind(assembly, "Hiro.Game.BackgroundScript", "Update"),
                Bind(assembly, "Hiro.Game.BackgroundScript", "MoveVertical"),
                Bind(assembly, "Hiro.Game.BackgroundScript", "UpdateCameraFromNative"),
                Bind(assembly, "Hiro.SamplePlatformer.Player", "UpdateFromNative"),
                Bind(assembly, "Hiro.SamplePlatformer.Goal", "OnReachedFromNative"),
                Bind(assembly, "Hiro.Engine.GameplayReload", "BeginComponent")
            };
            bindLog(logger);
            entries.CopyTo(new Span<IntPtr>(functions, entries.Length));
            var previous = current;
            current = candidate;
            previous?.Unload();
            return 1;
        }
        catch (Exception error)
        {
            candidate.Unload();
            Log.Error($"Could not load C# gameplay: {error.Message}");
            return 0;
        }
    }

    private static IntPtr Bind(Assembly assembly, string type, string name)
    {
        const BindingFlags flags = BindingFlags.Static | BindingFlags.Public | BindingFlags.NonPublic;
        var original = typeof(GameplayReload).Assembly.GetType(type, throwOnError: true)!.GetMethod(name, flags)!;
        var method = assembly.GetType(type, throwOnError: true)!.GetMethod(name, flags);
        var conventions = method?.GetCustomAttribute<UnmanagedCallersOnlyAttribute>()?.CallConvs;
        if (method is null || conventions is null || !Array.Exists(conventions, type => type == typeof(CallConvCdecl)))
            throw new MissingMethodException(type, name);
        var expected = original.GetParameters();
        var actual = method.GetParameters();
        if (method.ReturnType.FullName != original.ReturnType.FullName || actual.Length != expected.Length)
            throw new InvalidOperationException($"The native signature of {type}.{name} changed.");
        for (int index = 0; index < expected.Length; ++index)
            if (actual[index].ParameterType.FullName != expected[index].ParameterType.FullName)
                throw new InvalidOperationException($"The native signature of {type}.{name} changed.");
        return method.MethodHandle.GetFunctionPointer();
    }
}
