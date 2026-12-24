// Copyright 2026 Alizé contributors. GPLv3 or any later version.
using System;
using System.IO;
using System.Linq;
using System.Text;
using System.Text.Json;
using Alize.Bank;
using PKHeX.Core;

int bad = 0;
void Check(string what, bool ok, string more = "")
{
    Console.WriteLine($"{(ok ? "ok  " : "BAD ")} {what} {(ok ? "" : more)}");
    if (!ok)
        bad++;
}

static string Hex(byte[] d) => Convert.ToHexStringLower(d);

// The hashes and the cipher, on published values, then against the system's own where it has them
Check("SHA-1", Hex(PlainHashes.Sha1("abc"u8.ToArray())) == "a9993e364706816aba3e25717850c26c9cd0d89d");
Check("SHA-256", Hex(PlainHashes.Sha256("abc"u8.ToArray())) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
Check("MD5", Hex(PlainHashes.Md5("abc"u8.ToArray())) == "900150983cd24fb0d6963f7d28e17f72");
{
    var key = Convert.FromHexString("000102030405060708090a0b0c0d0e0f");
    var text = Convert.FromHexString("00112233445566778899aabbccddeeff");
    var made = new byte[16];
    using var aes = new PlainAes().Create(key, System.Security.Cryptography.CipherMode.ECB, System.Security.Cryptography.PaddingMode.None);
    aes.EncryptEcb(text, made);
    Check("AES", Hex(made) == "69c4e0d86a7b0430d8cdb78070b4c55a", Hex(made));
    aes.DecryptEcb(made, made);
    Check("AES back", made.SequenceEqual(text));
}
if (args.Contains("system"))
{
    var random = new Random(5);
    bool same = true;
    for (int n = 0; n < 300; n++)
    {
        var d = new byte[n * 3];
        random.NextBytes(d);
        same &= PlainHashes.Sha1(d).SequenceEqual(System.Security.Cryptography.SHA1.HashData(d));
        same &= PlainHashes.Sha256(d).SequenceEqual(System.Security.Cryptography.SHA256.HashData(d));
        same &= PlainHashes.Md5(d).SequenceEqual(System.Security.Cryptography.MD5.HashData(d));
        var key = new byte[new[] { 16, 24, 32 }[n % 3]];
        var iv = new byte[16];
        random.NextBytes(key);
        random.NextBytes(iv);
        var text = new byte[64];
        random.NextBytes(text);
        using var theirs = System.Security.Cryptography.Aes.Create();
        theirs.Key = key;
        var a = theirs.EncryptCbc(text, iv, System.Security.Cryptography.PaddingMode.None);
        using var ours = new PlainAes().Create(key, System.Security.Cryptography.CipherMode.CBC, System.Security.Cryptography.PaddingMode.None, iv);
        var b = new byte[64];
        ours.EncryptCbc(text, b);
        same &= a.SequenceEqual(b);
        ours.DecryptCbc(b, b);
        same &= b.SequenceEqual(text);
    }
    Check("the same as the system's, 300 times", same);
}

// Saves made by PKHeX, with a few Pokémon
static PK6 Sixth(ushort species, string name, byte level, SaveFile sav)
{
    var pk = new PK6
    {
        Species = species, Version = GameVersion.AS, Language = (int)LanguageID.French, OriginalTrainerName = sav.OT,
        ID32 = sav.ID32, PID = 0x12345678u * species, EncryptionConstant = 0x9ABCDEF1u * species, Ball = 4, MetLevel = 5, MetLocation = 204,
        MetDate = new DateOnly(2026, 12, 23),
    };
    pk.CurrentLevel = level;
    pk.RefreshAbility(0);
    pk.SetNickname(name);
    pk.SetMoves([33, 45, 0, 0]);
    pk.HealPP();
    pk.SetEV(0, 12);
    pk.SetIV(3, 31);
    pk.ResetPartyStats();
    pk.RefreshChecksum();
    return pk;
}

var sapphire = BlankSaveFile.Get(GameVersion.AS, "Ayoub", LanguageID.French);
sapphire.SetPartySlotAtIndex(Sixth(252, "Arcko", 9, sapphire), 0);
sapphire.SetPartySlotAtIndex(Sixth(265, "Chenipotte", 4, sapphire), 1);
sapphire.SetBoxSlotAtIndex(Sixth(261, "Medhyena", 3, sapphire), 0, 0);
sapphire.SetBoxSlotAtIndex(Sixth(258, "Gobou", 16, sapphire), 2, 7);
var sun = BlankSaveFile.Get(GameVersion.US, "Ayoub", LanguageID.French);
var seventh = new PK7
{
    Species = 722, Version = GameVersion.US, Language = (int)LanguageID.French, OriginalTrainerName = "Ayoub", ID32 = sun.ID32,
    PID = 77, EncryptionConstant = 78, Ball = 4,
};
seventh.CurrentLevel = 20;
seventh.SetNickname("Brindibou");
seventh.SetMoves([33, 0, 0, 0]);
seventh.RefreshChecksum();
sun.SetBoxSlotAtIndex(seventh, 0, 0);

var desk = new Desk();
string Ask(string q) => Encoding.UTF8.GetString(desk.Ask(Encoding.UTF8.GetBytes(q)));
string Error(string q) => JsonDocument.Parse(Ask(q)).RootElement is var e && e.TryGetProperty("error", out var v)
    ? v.GetString() + (e.TryGetProperty("detail", out var d) ? " " + d.GetString() : "") : "";
string Place(string n, int b, int s) => $"{{\"name\":\"{n}\",\"box\":{b},\"slot\":{s}}}";
string Move(string a, string b, string more = "") => Error($"{{\"do\":\"move\",\"from\":{a},\"to\":{b}{more}}}");
JsonElement One(string n, int b, int s) => JsonDocument.Parse(Ask($"{{\"do\":\"one\",\"language\":\"fr\",\"name\":\"{n}\",\"box\":{b},\"slot\":{s}}}")).RootElement;
int Species(string n, int b, int s) => One(n, b, s).TryGetProperty("species", out var v) ? v.GetInt32() : 0;

// A blank save lacks the mark that the console puts at the end of a real one
foreach (var sav in new[] { sapphire, sun })
    System.Buffers.Binary.BinaryPrimitives.WriteUInt32LittleEndian(sav.Data[^0x1F0..], 0x42454546);
// For the trial on a phone (.github/try): "make" writes the two saves there, "look" says what is in them now
if (args.Length > 1 && args[0] is "make" or "look")
{
    // Many kinds, forms, a female who has her own picture, a shiny one and an egg: each must show its own
    (ushort Kind, byte Form, byte Gender)[] many =
    [
        (25, 0, 0), (3, 0, 0), (201, 0, 2), (201, 5, 2), (741, 0, 0), (741, 1, 1), (741, 2, 0), (741, 3, 1), (745, 0, 0), (745, 1, 0), (745, 2, 0), (521, 0, 0),
        (521, 0, 1), (6, 0, 0), (94, 0, 1), (143, 0, 0), (445, 0, 0), (658, 0, 0), (700, 0, 1), (725, 0, 0), (728, 0, 1), (778, 0, 0), (807, 0, 2),
    ];
    for (int i = 0; i < many.Length && args[0] == "make"; i++)
    {
        var pk = (PK7)seventh.Clone();
        (pk.Species, pk.Form, pk.Gender) = many[i];
        pk.PID = 1000u + (uint)i * 7919;
        pk.CurrentLevel = (byte)(5 + i * 4);
        pk.SetNickname(SpeciesName.GetSpeciesNameGeneration(pk.Species, (int)LanguageID.French, 7));
        if (i == 13)
            pk.SetShiny();
        if (i == 14)
            pk.IsEgg = true;
        pk.RefreshChecksum();
        sun.SetBoxSlotAtIndex(pk, 0, i + 1);
    }
    foreach (var (name, sav) in new[] { ("as", sapphire), ("us", sun) })
    {
        var path = Path.Combine(args[1], name);
        if (args[0] == "make")
        {
            File.WriteAllBytes(path, sav.Write().ToArray());
            continue;
        }
        var now = new Desk();
        now.Load(name, File.ReadAllBytes(path));
        for (int b = -1; b < 5; b++)
        {
            var slots = JsonDocument.Parse(now.Ask(Encoding.UTF8.GetBytes($"{{\"do\":\"box\",\"name\":\"{name}\",\"box\":{b}}}"))).RootElement.GetProperty("slots").EnumerateArray();
            foreach (var (one, i) in slots.Select((z, i) => (z, i)).Where(z => z.z.ValueKind == JsonValueKind.Object))
                Console.WriteLine($"FOUND {name} box {b} slot {i}: {one.GetProperty("name").GetString()} level {one.GetProperty("level").GetInt32()} format {one.GetProperty("format").GetInt32()}");
        }
    }
    if (args[0] == "look" && File.Exists(Path.Combine(args[1], "bank")))
    {
        var kept = Bank.Read(File.ReadAllBytes(Path.Combine(args[1], "bank")));
        for (int b = 0; b < Bank.Boxes; b++)
        {
            for (int s = 0; s < Bank.PerBox; s++)
            {
                if (kept[b, s] is { } pk)
                    Console.WriteLine($"FOUND bank box {b} slot {s}: {pk.Nickname} {pk.Species}-{pk.Form} level {pk.CurrentLevel} format {pk.Format} of {pk.OriginalTrainerName}, legal {new LegalityAnalysis(pk).Valid}");
            }
        }
    }
    return 0;
}

// "world <folder of the collections> <file>": the list of what is in the banks on the internet (bank/world)
if (args.Length > 2 && args[0] == "world")
    return Alize.Bank.Tests.Catalogue.Make(args[1], args[2]);

var sapphireFile = sapphire.Write().ToArray();
var sunFile = sun.Write().ToArray();
Check("the size of the files", sapphireFile.Length == 0x76000 && sunFile.Length == 0x6CC00, $"{sapphireFile.Length:X} {sunFile.Length:X}");
desk.Load("as", sapphireFile);
desk.Load("us", sunFile);
desk.Load("bank", []);
Console.WriteLine(Ask("{\"do\":\"about\",\"name\":\"as\"}"));
Console.WriteLine(Ask("{\"do\":\"about\",\"name\":\"us\"}"));
Console.WriteLine(Ask("{\"do\":\"one\",\"language\":\"fr\",\"name\":\"as\",\"box\":-1,\"slot\":0}"));
Alize.Bank.Tests.Outside.Try(desk, Check, args.Contains("system"));
Check("unchanged, the file is the same", desk.Export("as").SequenceEqual(sapphireFile));
Check("French names", One("as", 2, 7).GetProperty("kind").GetString() == "Gobou" && One("as", 2, 7).GetProperty("nature").GetString() == "Hardi",
    One("as", 2, 7).GetRawText());

Check("to the bank", Move(Place("as", 2, 7), Place("bank", 0, 0)) == "" && Species("bank", 0, 0) == 258 && Species("as", 2, 7) == 0);
var was = Bank.Read(desk.Export("bank"))[0, 0]!;
Check("nothing of it changed", Bank.Bytes(was).SequenceEqual(Bank.Bytes(sapphire.GetBoxSlotAtIndex(2, 7))));
Check("on to Ultra Sun", Move(Place("bank", 0, 0), Place("us", 3, 4)) is "" && Species("us", 3, 4) == 258 && Species("bank", 0, 0) == 0);
var there = One("us", 3, 4);
Check("it is the same one", there.GetProperty("level").GetInt32() == 16 && there.GetProperty("format").GetInt32() == 7 &&
    there.GetProperty("name").GetString() == "Gobou" && there.GetProperty("trainer").GetString() == "Ayoub" && there.GetProperty("canGoBack").GetBoolean(), there.GetRawText());
{
    var file = desk.Export("us");
    Check("Ultra Sun's signature", MemeCrypto.VerifyMemeData(file.AsSpan(), out _) || SaveUtil.TryGetSaveFile(file, out var s) && s!.ChecksumsValid);
    var other = new Desk();
    other.Load("us", file);
    other.Load("bank", desk.Export("bank"));
    Check("read again from its file", Encoding.UTF8.GetString(other.Ask("{\"do\":\"one\",\"name\":\"us\",\"box\":3,\"slot\":4}"u8.ToArray())).Contains("\"species\":258"));
}
Check("back needs a yes", Move(Place("us", 3, 4), Place("as", 0, 5)) == "before");
Check("back as it was", Move(Place("us", 3, 4), Place("as", 0, 5), ",\"before\":true") == "" && Species("as", 0, 5) == 258 && Species("us", 3, 4) == 0 &&
    One("as", 0, 5).GetProperty("format").GetInt32() == 6);
Check("one of the seventh stays there", Move(Place("us", 0, 0), Place("as", 0, 6)) == "back" && Species("us", 0, 0) == 722);
Check("but goes in the bank", Move(Place("us", 0, 0), Place("bank", 1, 0)) == "" && Species("bank", 1, 0) == 722);
Check("still not to the sixth", Move(Place("bank", 1, 0), Place("as", 0, 6)) == "back" && Species("bank", 1, 0) == 722);

Check("the team gives one", Move(Place("as", -1, 0), Place("bank", 0, 3)) == "" && Species("as", -1, 0) == 265 && Species("as", -1, 1) == 0);
Check("but not its last", Move(Place("as", -1, 0), Place("bank", 0, 4)) == "last" && Species("as", -1, 0) == 265);
Check("changes places", Move(Place("as", -1, 0), Place("bank", 0, 3)) == "" && Species("as", -1, 0) == 252 && Species("bank", 0, 3) == 265);
Check("sent to the first free place", Error("{\"do\":\"send\",\"from\":" + Place("as", 0, 0) + ",\"to\":\"bank\",\"box\":0}") == "" && Species("bank", 0, 0) == 261);
Check("an empty place", Move(Place("as", 10, 0), Place("bank", 5, 0)) == "empty");

Check("edited", Error("{\"do\":\"edit\",\"name\":\"bank\",\"box\":0,\"slot\":0,\"set\":{\"level\":50,\"shiny\":true,\"ivs\":[31,31,31,31,31,31],\"moves\":[33,44,0,0],\"nickname\":\"Loulou\"}}") == "");
{
    var e = One("bank", 0, 0);
    Check("as asked", e.GetProperty("level").GetInt32() == 50 && e.GetProperty("shiny").GetBoolean() && e.GetProperty("name").GetString() == "Loulou" &&
        e.GetProperty("ivs").EnumerateArray().All(v => v.GetInt32() == 31), e.GetRawText());
}
Check("too many EVs", Error("{\"do\":\"edit\",\"name\":\"bank\",\"box\":0,\"slot\":0,\"set\":{\"evs\":[252,252,252,0,0,0]}}") == "evs");
foreach (var of in new[] { "moves", "items", "natures" })
{
    var list = JsonDocument.Parse(Ask($"{{\"do\":\"names\",\"language\":\"fr\",\"of\":\"{of}\",\"name\":\"bank\",\"box\":0,\"slot\":0}}")).RootElement;
    Check("names of " + of, list.TryGetProperty("names", out var l) && l.GetArrayLength() > 20, list.GetRawText()[..Math.Min(300, list.GetRawText().Length)]);
    if (l.ValueKind == JsonValueKind.Array)
        Console.WriteLine("     " + l.GetArrayLength() + ": " + string.Join(", ", l.EnumerateArray().Take(6).Select(z => z.GetProperty("name").GetString())));
}
{
    // All that there was is still somewhere, once
    var all = new[] { "as", "us", "bank" }.SelectMany(n => Enumerable.Range(-1, n == "bank" ? 61 : 32).SelectMany(b =>
    {
        if (n != "bank" && b >= (n == "as" ? 31 : 32) || n == "bank" && (b < 0 || b >= 60))
            return [];
        return JsonDocument.Parse(Ask($"{{\"do\":\"box\",\"name\":\"{n}\",\"box\":{b}}}")).RootElement.GetProperty("slots").EnumerateArray()
            .Where(z => z.ValueKind == JsonValueKind.Object).Select(z => z.GetProperty("species").GetInt32());
    })).Order().ToArray();
    Check("nobody lost, nobody twice", all.SequenceEqual([252, 258, 261, 265, 722]), string.Join(",", all));
}
foreach (var n in new[] { "as", "us", "bank" })
{
    var file = desk.Export(n);
    var again = new Desk();
    again.Load(n, file);
    Check("written and read again: " + n, again.Export(n).SequenceEqual(file));
}
Check("the whole of the save but what moved", sapphireFile.Length == desk.Export("as").Length);
try
{
    var broken = (byte[])sapphireFile.Clone();
    broken[0x14048] ^= 1;
    desk.Load("broken", broken);
    Check("a damaged save is refused", false);
}
catch (Refused e)
{
    Check("a damaged save is refused", e.Message == "damaged");
}
Console.WriteLine(bad == 0 ? "ALL GOOD" : $"{bad} BAD");
return bad == 0 ? 0 : 1;
