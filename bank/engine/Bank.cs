// Copyright 2026 Alizé contributors. GPLv3 or any later version.
using System;
using System.Collections.Generic;
using System.IO;
using PKHeX.Core;

namespace Alize.Bank;

/// <summary>
/// The bank: boxes that belong to no game. Each Pokémon keeps the format of the game it comes from; one that
/// goes on to the seventh generation leaves here what it was in the sixth, so that it can go back.
/// </summary>
public sealed class Bank
{
    public const int Boxes = 60, PerBox = 30;
    private const uint Magic = 0x4B4E4241; // "ABNK"
    private const int Version = 1;

    private readonly PKM?[] slots = new PKM?[Boxes * PerBox];
    private readonly string[] names = new string[Boxes];

    /// <summary> What those that went on were before, by the numbers that never change. </summary>
    public Dictionary<(uint, uint, uint), byte[]> Before { get; } = [];

    public static (uint, uint, uint) KeyOf(PKM pk) => (pk.EncryptionConstant, pk.PID, pk.ID32);

    public PKM? this[int box, int slot]
    {
        get => slots[(box * PerBox) + slot]?.Clone();
        set => slots[(box * PerBox) + slot] = value?.Clone();
    }

    public string NameOf(int box) => names[box] ?? "";
    public void Rename(int box, string name) => names[box] = name.Length > 24 ? name[..24] : name;

    public static Bank Read(byte[] data)
    {
        var bank = new Bank();
        if (data.Length == 0)
            return bank;
        using var r = new BinaryReader(new MemoryStream(data));
        if (r.ReadUInt32() != Magic)
            throw new InvalidDataException("not a bank");
        if (r.ReadInt32() > Version)
            throw new InvalidDataException("made by a later version");
        for (int n = r.ReadInt32(); n > 0; n--)
        {
            var box = r.ReadInt32();
            bank.names[box] = r.ReadString();
        }
        for (int n = r.ReadInt32(); n > 0; n--)
        {
            var at = r.ReadInt32();
            var format = r.ReadByte();
            var pk = Make(format, r.ReadBytes(r.ReadInt32()));
            if (!pk.ChecksumValid || pk.Species == 0)
                throw new InvalidDataException($"place {at} is damaged");
            bank.slots[at] = pk;
        }
        for (int n = r.ReadInt32(); n > 0; n--)
        {
            var key = (r.ReadUInt32(), r.ReadUInt32(), r.ReadUInt32());
            bank.Before[key] = r.ReadBytes(r.ReadInt32());
        }
        if (r.ReadUInt32() != Magic)
            throw new InvalidDataException("the end is missing");
        return bank;
    }

    private static PKM Make(byte format, byte[] data) => format switch
    {
        6 => new PK6(data),
        7 => new PK7(data),
        _ => throw new InvalidDataException($"format {format}"),
    };

    public static PKM Sixth(byte[] data) => new PK6((byte[])data.Clone());

    public static byte[] Bytes(PKM pk)
    {
        pk.RefreshChecksum();
        var all = new byte[pk.SIZE_STORED];
        pk.Data[..all.Length].CopyTo(all);
        return all;
    }

    public byte[] Write()
    {
        using var m = new MemoryStream();
        using var w = new BinaryWriter(m);
        w.Write(Magic);
        w.Write(Version);
        var named = new List<int>();
        for (int i = 0; i < Boxes; i++)
        {
            if (!string.IsNullOrEmpty(names[i]))
                named.Add(i);
        }
        w.Write(named.Count);
        foreach (var i in named)
        {
            w.Write(i);
            w.Write(names[i]);
        }
        var there = new List<int>();
        for (int i = 0; i < slots.Length; i++)
        {
            if (slots[i] is not null)
                there.Add(i);
        }
        w.Write(there.Count);
        foreach (var i in there)
        {
            var pk = slots[i]!;
            var data = Bytes(pk);
            w.Write(i);
            w.Write(pk.Format);
            w.Write(data.Length);
            w.Write(data);
        }
        w.Write(Before.Count);
        foreach (var (key, data) in Before)
        {
            w.Write(key.Item1);
            w.Write(key.Item2);
            w.Write(key.Item3);
            w.Write(data.Length);
            w.Write(data);
        }
        w.Write(Magic);
        w.Flush();
        return m.ToArray();
    }
}
