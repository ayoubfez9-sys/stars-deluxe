// Copyright 2026 Alizé contributors. GPLv3 or any later version.
using System;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Text;

namespace Alize.Bank;

/// <summary> What the app calls, from C. One caller at a time. </summary>
public static unsafe class Doors
{
    private static readonly Desk Desk = new();
    private static byte[] last = [];

    private static byte* Give(byte[] data, int* length)
    {
        *length = data.Length;
        var p = (byte*)NativeMemory.Alloc((nuint)Math.Max(1, data.Length));
        data.CopyTo(new Span<byte>(p, data.Length));
        return p;
    }

    [UnmanagedCallersOnly(EntryPoint = "alize_bank_ask", CallConvs = [typeof(CallConvCdecl)])]
    public static byte* Ask(byte* question, int length, int* answered)
    {
        lock (Desk)
            return Give(Desk.Ask(new ReadOnlySpan<byte>(question, length).ToArray()), answered);
    }

    /// <summary> Gives back "{}" or an error, as JSON. </summary>
    [UnmanagedCallersOnly(EntryPoint = "alize_bank_load", CallConvs = [typeof(CallConvCdecl)])]
    public static byte* Load(byte* name, int nameLength, byte* data, int length, int* answered)
    {
        lock (Desk)
        {
            try
            {
                Desk.Load(Encoding.UTF8.GetString(name, nameLength), new ReadOnlySpan<byte>(data, length).ToArray());
                return Give("{}"u8.ToArray(), answered);
            }
            catch (Exception e)
            {
                return Give(global::Alize.Bank.Desk.Error(e), answered);
            }
        }
    }

    /// <summary> The file's bytes; none when it can't be written, and then <see cref="Why"/> tells. </summary>
    [UnmanagedCallersOnly(EntryPoint = "alize_bank_export", CallConvs = [typeof(CallConvCdecl)])]
    public static byte* Export(byte* name, int nameLength, int* answered)
    {
        lock (Desk)
        {
            try
            {
                last = [];
                return Give(Desk.Export(Encoding.UTF8.GetString(name, nameLength)), answered);
            }
            catch (Exception e)
            {
                last = global::Alize.Bank.Desk.Error(e);
                return Give([], answered);
            }
        }
    }

    [UnmanagedCallersOnly(EntryPoint = "alize_bank_why", CallConvs = [typeof(CallConvCdecl)])]
    public static byte* Why(int* answered)
    {
        lock (Desk)
            return Give(last, answered);
    }

    [UnmanagedCallersOnly(EntryPoint = "alize_bank_free", CallConvs = [typeof(CallConvCdecl)])]
    public static void Free(byte* p) => NativeMemory.Free(p);
}
