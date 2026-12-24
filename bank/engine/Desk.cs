// Copyright 2026 Alizé contributors. GPLv3 or any later version.
using System;
using System.Collections.Generic;
using System.IO;
using System.Text.Json;
using PKHeX.Core;

namespace Alize.Bank;

/// <summary> Something the person can be told: the word is for the app to say in their language. </summary>
public sealed class Refused(string why) : Exception(why);

/// <summary>
/// The saved games that are open and the bank, and what can be done with them. Nothing is written here: the app
/// asks for the bytes, which are read again and compared before they are given.
/// </summary>
public sealed partial class Desk
{
    public const string BankName = "bank";
    private readonly Dictionary<string, SaveFile> saves = [];
    private Bank bank = new();
    private string language = "en";
    private GameStrings Strings => GameInfo.GetStrings(language);

    static Desk() => RuntimeCryptographyProvider.Aes = new PlainAes();

    public void Load(string name, byte[] data)
    {
        if (name == BankName)
        {
            bank = Bank.Read(data);
            return;
        }
        if (!SaveUtil.TryGetSaveFile((byte[])data.Clone(), out var sav))
            throw new Refused("unknown");
        if (sav is not (SAV6XY or SAV6AO or SAV7SM or SAV7USUM))
            throw new Refused("unknown");
        if (!sav.ChecksumsValid)
            throw new Refused("damaged");
        saves[name] = sav;
    }

    /// <summary> The file as it should be written, once it is sure that reading it gives the same back. </summary>
    public byte[] Export(string name)
    {
        if (name == BankName)
        {
            var all = bank.Write();
            var again = Bank.Read(all);
            for (int b = 0; b < Bank.Boxes; b++)
            {
                for (int s = 0; s < Bank.PerBox; s++)
                    Same(bank[b, s], again[b, s]);
            }
            return all;
        }
        var sav = saves[name];
        var bytes = sav.Clone().Write().ToArray();
        if (!SaveUtil.TryGetSaveFile((byte[])bytes.Clone(), out var back) || back.GetType() != sav.GetType() || !back.ChecksumsValid)
            throw new Refused("check");
        for (int i = 0; i < sav.BoxCount * sav.BoxSlotCount; i++)
            Same(Present(sav.GetBoxSlotAtIndex(i)), Present(back.GetBoxSlotAtIndex(i)));
        if (sav.PartyCount != back.PartyCount)
            throw new Refused("check");
        for (int i = 0; i < sav.PartyCount; i++)
            Same(Present(sav.GetPartySlotAtIndex(i)), Present(back.GetPartySlotAtIndex(i)));
        return bytes;
    }

    private static PKM? Present(PKM pk) => pk.Species == 0 ? null : pk;

    private static void Same(PKM? a, PKM? b)
    {
        if (a is null && b is null)
            return;
        if (a is null || b is null || !Bank.Bytes(a.Clone()).AsSpan().SequenceEqual(Bank.Bytes(b.Clone())))
            throw new Refused("check");
    }

    /// <summary> Box -1 is the team. </summary>
    private readonly record struct Place(string Name, int Box, int Slot)
    {
        public static Place Of(JsonElement e) => new(e.GetProperty("name").GetString()!, e.GetProperty("box").GetInt32(), e.GetProperty("slot").GetInt32());
        public bool InBank => Name == BankName;
        public bool Guest => Name == GuestName;
        public bool InGame => !InBank && !Guest;
        public bool InTeam => Box < 0;
    }

    private PKM? Get(Place p)
    {
        if (p.InBank)
            return bank[p.Box, p.Slot];
        if (p.Guest)
            return guests[p.Slot].Clone();
        var sav = saves[p.Name];
        if (p.InTeam)
            return p.Slot < sav.PartyCount ? Present(sav.GetPartySlotAtIndex(p.Slot)) : null;
        return Present(sav.GetBoxSlotAtIndex(p.Box, p.Slot));
    }

    private void Put(Place p, PKM? pk, bool arrives)
    {
        if (p.InBank)
        {
            bank[p.Box, p.Slot] = pk;
            return;
        }
        if (p.Guest)
        {
            if (pk is not null)
                guests[p.Slot] = pk.Clone(); // one that is taken stays there too: it was only looked at
            return;
        }
        var sav = saves[p.Name];
        // One that comes from elsewhere is received as in a trade; the others are left as they are
        var how = arrives
            ? EntityImportSettings.FromFlags(EntityImportFlags.All)
            : EntityImportSettings.FromFlags(EntityImportFlags.SlotTransition);
        if (p.InTeam)
        {
            if (pk is null)
                sav.DeletePartySlot(p.Slot);
            else
                sav.SetPartySlotAtIndex(pk, Math.Min(p.Slot, sav.PartyCount), how);
            return;
        }
        sav.SetBoxSlotAtIndex(pk ?? sav.BlankPKM, p.Box, p.Slot, pk is null ? EntityImportSettings.Verbatim : how);
    }

    private void Unlocked(Place p)
    {
        if (!p.InGame || p.InTeam)
            return;
        var sav = saves[p.Name];
        if (sav.IsBoxSlotLocked(p.Box, p.Slot) || sav.IsBoxSlotOverwriteProtected(p.Box, p.Slot))
            throw new Refused("locked"); // in a battle team
    }

    private static int FightersLeft(SaveFile sav, int without)
    {
        int n = 0;
        for (int i = 0; i < sav.PartyCount; i++)
        {
            if (i != without && !sav.GetPartySlotAtIndex(i).IsEgg)
                n++;
        }
        return n;
    }

    /// <summary> <paramref name="pk"/> as it can be in <paramref name="to"/>. </summary>
    private PKM Suited(PKM pk, Place from, Place to, bool asBefore)
    {
        if (from.Name == to.Name)
            return pk;
        if (pk.IsEgg)
            throw new Refused("egg");
        if (to.InBank)
            return pk;
        var sav = saves[to.Name];
        if (pk.GetType() != sav.PKMType)
        {
            if (pk.Format > sav.Generation)
            {
                if (!bank.Before.TryGetValue(Bank.KeyOf(pk), out var old))
                    throw new Refused("back");
                if (!asBefore)
                    throw new Refused("before");
                pk = Bank.Sixth(old);
            }
            else
            {
                var key = Bank.KeyOf(pk);
                var was = Bank.Bytes(pk.Clone());
                var on = EntityConverter.ConvertToType(pk, sav.PKMType, out _) ?? throw new Refused("convert");
                if (Bank.KeyOf(on) != key)
                    throw new Refused("convert");
                bank.Before[key] = was;
                pk = on;
            }
        }
        if (pk.Species > sav.MaxSpeciesID || !sav.Personal.IsPresentInGame(pk.Species, pk.Form))
            throw new Refused("species");
        for (int i = 0; i < 4; i++)
        {
            if (pk.GetMove(i) > sav.MaxMoveID)
                throw new Refused("move");
        }
        if (pk.HeldItem != 0 && !sav.HeldItems.Contains((ushort)pk.HeldItem))
            throw new Refused("item");
        return pk;
    }

    private void Move(Place from, Place to, bool asBefore)
    {
        if (from == to)
            return;
        var a = Get(from) ?? throw new Refused("empty");
        if (to.Guest)
            throw new Refused("what");
        var b = Get(to);
        if (from.Guest && b is not null)
            throw new Refused("full");
        if (from.InTeam && b is null && FightersLeft(saves[from.Name], from.Slot) == 0)
            throw new Refused("last");
        if (to.InTeam && b is not null && a.IsEgg && FightersLeft(saves[to.Name], to.Slot) == 0)
            throw new Refused("last");
        if (from.InTeam && b is { IsEgg: true } && FightersLeft(saves[from.Name], from.Slot) == 0)
            throw new Refused("last");
        if (from.InTeam && to.InTeam && from.Name == to.Name && b is null)
            return; // the team has no holes
        var arriving = Suited(a, from, to, asBefore);
        var leaving = b is null ? null : Suited(b, to, from, asBefore);
        Unlocked(to);
        Unlocked(from);
        // The place it goes to first: a team moves up when one leaves
        Put(to, arriving, from.Name != to.Name);
        Put(from, leaving, from.Name != to.Name);
        if (asBefore && a.Format == 7 && arriving.Format == 6)
            bank.Before.Remove(Bank.KeyOf(arriving));
    }

    private Place Free(string name, int box)
    {
        if (name == BankName)
        {
            for (int n = 0; n < Bank.Boxes; n++)
            {
                var b = (box + n) % Bank.Boxes;
                for (int s = 0; s < Bank.PerBox; s++)
                {
                    if (bank[b, s] is null)
                        return new(name, b, s);
                }
            }
            throw new Refused("full");
        }
        var sav = saves[name];
        for (int n = 0; n < sav.BoxCount; n++)
        {
            var b = (Math.Max(box, 0) + n) % sav.BoxCount;
            for (int s = 0; s < sav.BoxSlotCount; s++)
            {
                if (sav.GetBoxSlotAtIndex(b, s).Species == 0 && !sav.IsBoxSlotLocked(b, s) && !sav.IsBoxSlotOverwriteProtected(b, s))
                    return new(name, b, s);
            }
        }
        throw new Refused("full");
    }

    public void Run(JsonElement q, Utf8JsonWriter w)
    {
        if (q.TryGetProperty("language", out var l))
        {
            language = l.GetString() ?? "en";
            if (GameInfo.CurrentLanguage != language)
            {
                GameInfo.CurrentLanguage = language;
                GameInfo.Strings = GameInfo.GetStrings(language); // the places too
            }
        }
        switch (q.GetProperty("do").GetString())
        {
            case "about": About(q.GetProperty("name").GetString()!, w); break;
            case "box": Box(q.GetProperty("name").GetString()!, q.GetProperty("box").GetInt32(), w); break;
            case "one": One(Place.Of(q), w); break;
            case "move": Move(Place.Of(q.GetProperty("from")), Place.Of(q.GetProperty("to")), Flag(q, "before")); break;
            case "send":
            {
                // To the first free place from that box on
                var from = Place.Of(q.GetProperty("from"));
                var to = Free(q.GetProperty("to").GetString()!, q.GetProperty("box").GetInt32());
                Move(from, to, Flag(q, "before"));
                w.WriteNumber("box", to.Box);
                w.WriteNumber("slot", to.Slot);
                break;
            }
            case "rename": bank.Rename(q.GetProperty("box").GetInt32(), q.GetProperty("text").GetString() ?? ""); break;
            case "edit": Edit(Place.Of(q), q.GetProperty("set")); One(Place.Of(q), w); break;
            case "names": Names(q, w); break;
            case "kinds": Kinds(w); break;
            case "forms": Forms(q, w); break;
            case "event": Event(q, w); break;
            case "make": Make(q, w); break;
            case "bring": Bring(q, w); break;
            case "bringall": BringAll(q, w); break;
            case "paste": Paste(q, w); break;
            case "close": saves.Remove(q.GetProperty("name").GetString()!); break;
            default: throw new Refused("what");
        }
    }

    private static bool Flag(JsonElement q, string name) => q.TryGetProperty(name, out var v) && v.GetBoolean();

    private void About(string name, Utf8JsonWriter w)
    {
        if (name == BankName)
        {
            int n = 0;
            for (int b = 0; b < Bank.Boxes; b++)
            {
                for (int s = 0; s < Bank.PerBox; s++)
                    n += bank[b, s] is null ? 0 : 1;
            }
            w.WriteNumber("boxes", Bank.Boxes);
            w.WriteNumber("count", n);
            return;
        }
        var sav = saves[name];
        w.WriteNumber("boxes", sav.BoxCount);
        w.WriteString("player", sav.OT);
        w.WriteString("game", GameInfo.GetVersionName(sav.Version));
        w.WriteNumber("generation", sav.Generation);
        w.WriteNumber("team", sav.PartyCount);
        w.WriteNumber("money", sav.Money);
        w.WriteNumber("hours", sav.PlayedHours);
        w.WriteNumber("minutes", sav.PlayedMinutes);
        w.WriteNumber("current", sav.CurrentBox);
    }

    private string NameOf(string name, int box)
    {
        if (name == BankName)
            return bank.NameOf(box);
        return box >= 0 && saves[name] is IBoxDetailNameRead r ? r.GetBoxName(box) : "";
    }

    private void Box(string name, int box, Utf8JsonWriter w)
    {
        w.WriteString("title", NameOf(name, box));
        w.WriteStartArray("slots");
        for (int s = 0; s < (box < 0 ? 6 : 30); s++)
        {
            var pk = Get(new Place(name, box, s));
            if (pk is null)
            {
                w.WriteNullValue();
                continue;
            }
            w.WriteStartObject();
            Short(pk, w);
            w.WriteEndObject();
        }
        w.WriteEndArray();
    }

    private void Short(PKM pk, Utf8JsonWriter w)
    {
        w.WriteNumber("species", pk.Species);
        w.WriteNumber("form", pk.Form);
        w.WriteString("name", pk.IsEgg ? Strings.EggName : pk.Nickname);
        w.WriteString("kind", Strings.specieslist[pk.Species]);
        w.WriteNumber("level", pk.CurrentLevel);
        w.WriteNumber("gender", pk.Gender);
        w.WriteBoolean("shiny", pk.IsShiny);
        w.WriteBoolean("egg", pk.IsEgg);
        w.WriteNumber("format", pk.Format);
        w.WriteNumber("type1", pk.PersonalInfo.Type1 + 1);
        w.WriteNumber("type2", pk.PersonalInfo.Type2 + 1);
        w.WriteBoolean("item", pk.HeldItem != 0);
    }

    private static string At(string[] all, int i) => (uint)i < all.Length ? all[i] : "";

    private void One(Place p, Utf8JsonWriter w)
    {
        var pk = Get(p) ?? throw new Refused("empty");
        Short(pk, w);
        w.WriteString("trainer", pk.OriginalTrainerName);
        w.WriteNumber("id", pk.DisplayTID);
        w.WriteNumber("natureId", (int)pk.Nature);
        w.WriteString("nature", At(Strings.natures, (int)pk.Nature));
        w.WriteString("ability", At(Strings.abilitylist, pk.Ability));
        w.WriteNumber("abilityAt", pk.AbilityNumber >> 1);
        w.WriteStartArray("abilities");
        for (int i = 0; i < pk.PersonalInfo.AbilityCount; i++)
            w.WriteStringValue(At(Strings.abilitylist, pk.PersonalInfo.GetAbilityAtIndex(i)));
        w.WriteEndArray();
        w.WriteNumber("itemId", pk.HeldItem);
        w.WriteString("itemName", pk.HeldItem == 0 ? "" : At(Strings.itemlist, pk.HeldItem));
        w.WriteNumber("friendship", pk.CurrentFriendship);
        w.WriteStartArray("moves");
        for (int i = 0; i < 4; i++)
        {
            var move = pk.GetMove(i);
            w.WriteStartObject();
            w.WriteNumber("id", move);
            w.WriteString("name", move == 0 ? "" : At(Strings.movelist, move));
            w.WriteNumber("type", move == 0 ? 0 : MoveInfo.GetType(move, pk.Context) + 1);
            w.WriteEndObject();
        }
        w.WriteEndArray();
        var full = pk.Clone();
        full.ResetPartyStats();
        Six(w, "stats", full.Stat_HPMax, full.Stat_ATK, full.Stat_DEF, full.Stat_SPA, full.Stat_SPD, full.Stat_SPE);
        Six(w, "ivs", pk.IV_HP, pk.IV_ATK, pk.IV_DEF, pk.IV_SPA, pk.IV_SPD, pk.IV_SPE);
        Six(w, "evs", pk.EV_HP, pk.EV_ATK, pk.EV_DEF, pk.EV_SPA, pk.EV_SPD, pk.EV_SPE);
        w.WriteString("met", pk.GetLocationString(false));
        w.WriteNumber("metLevel", pk.MetLevel);
        w.WriteBoolean("canGoBack", pk.Format == 7 && bank.Before.ContainsKey(Bank.KeyOf(pk)));
        if (p.InGame)
            ParseSettings.InitFromSaveFileData(saves[p.Name]);
        else
            ParseSettings.ClearActiveTrainer();
        var la = new LegalityAnalysis(pk);
        w.WriteBoolean("legal", la.Valid);
        w.WriteString("why", la.Valid ? "" : la.Report(language));
    }

    private static void Six(Utf8JsonWriter w, string name, params ReadOnlySpan<int> all)
    {
        w.WriteStartArray(name);
        foreach (var v in all)
            w.WriteNumberValue(v);
        w.WriteEndArray();
    }

    private void Edit(Place p, JsonElement set)
    {
        var pk = Get(p) ?? throw new Refused("empty");
        if (pk.IsEgg)
            throw new Refused("egg");
        foreach (var e in set.EnumerateObject())
        {
            var v = e.Value;
            switch (e.Name)
            {
                case "level": pk.CurrentLevel = (byte)Math.Clamp(v.GetInt32(), 1, 100); break;
                case "shiny": pk.SetIsShiny(v.GetBoolean()); break;
                case "nature":
                    if ((uint)v.GetInt32() < 25)
                        pk.Nature = (Nature)v.GetInt32();
                    break;
                case "ability": pk.RefreshAbility(Math.Clamp(v.GetInt32(), 0, pk.PersonalInfo.AbilityCount - 1)); break;
                case "nickname": pk.SetNickname(v.GetString()!.Trim() is var n && n.Length > 12 ? n[..12] : v.GetString()!.Trim()); break;
                case "friendship": pk.CurrentFriendship = (byte)Math.Clamp(v.GetInt32(), 0, 255); break;
                case "item":
                {
                    var item = v.GetInt32();
                    if (item != 0 && !Held(p, pk).Contains((ushort)item))
                        throw new Refused("item");
                    pk.HeldItem = item;
                    break;
                }
                case "ivs":
                    for (int i = 0; i < 6; i++)
                        pk.SetIV(Order[i], Math.Clamp(v[i].GetInt32(), 0, 31));
                    break;
                case "evs":
                {
                    int sum = 0;
                    for (int i = 0; i < 6; i++)
                        sum += v[i].GetInt32();
                    if (sum > 510)
                        throw new Refused("evs");
                    for (int i = 0; i < 6; i++)
                        pk.SetEV(Order[i], Math.Clamp(v[i].GetInt32(), 0, 252));
                    break;
                }
                case "moves":
                {
                    var moves = new ushort[4];
                    for (int i = 0; i < 4; i++)
                        moves[i] = (ushort)Math.Clamp(v[i].GetInt32(), 0, pk.MaxMoveID);
                    if (moves[0] == 0 && moves[1] == 0 && moves[2] == 0 && moves[3] == 0)
                        throw new Refused("move");
                    pk.SetMoves(moves, true);
                    pk.HealPP();
                    break;
                }
            }
        }
        pk.RefreshChecksum();
        if (p.InTeam)
            pk.ResetPartyStats();
        Put(p, pk, false);
    }

    // The game's order has the speed before the two special ones
    private static ReadOnlySpan<int> Order => [0, 1, 2, 4, 5, 3];

    private ReadOnlySpan<ushort> Held(Place p, PKM pk)
        => !p.InGame ? (pk.Format == 6 ? ItemStorage6AO.GetAllHeld() : ItemStorage7USUM.GetAllHeld()) : saves[p.Name].HeldItems;

    /// <summary> What can be chosen in a list, by name. </summary>
    private void Names(JsonElement q, Utf8JsonWriter w)
    {
        var list = new List<(string, int)>();
        var p = Place.Of(q);
        var pk = Get(p) ?? throw new Refused("empty");
        switch (q.GetProperty("of").GetString())
        {
            case "moves":
                for (int i = 1; i <= Math.Min((int)pk.MaxMoveID, !p.InGame ? int.MaxValue : saves[p.Name].MaxMoveID); i++)
                    list.Add((At(Strings.movelist, i), i));
                break;
            case "items":
                foreach (var i in Held(p, pk))
                    list.Add((At(Strings.itemlist, i), i));
                break;
            case "natures":
                for (int i = 0; i < 25; i++)
                    list.Add((At(Strings.natures, i), i));
                break;
        }
        list.RemoveAll(z => z.Item1.Length == 0 || z.Item1.StartsWith("???", StringComparison.Ordinal) || z.Item1 == "———");
        list.Sort((a, b) => string.Compare(Plain(a.Item1), Plain(b.Item1), StringComparison.OrdinalIgnoreCase));
        w.WriteStartArray("names");
        foreach (var (name, id) in list)
        {
            w.WriteStartObject();
            w.WriteNumber("id", id);
            w.WriteString("name", name);
            w.WriteEndObject();
        }
        w.WriteEndArray();
    }

    /// <summary> É sorts as E. </summary>
    private static string Plain(string s) => s.Replace('É', 'E').Replace('é', 'e').Replace('È', 'E').Replace('è', 'e').Replace('Â', 'A')
        .Replace('â', 'a').Replace('Ê', 'E').Replace('ê', 'e').Replace('Î', 'I').Replace('î', 'i').Replace('Ô', 'O').Replace('ô', 'o');

    /// <summary> A question and its answer, both JSON; "error" says why not. </summary>
    public byte[] Ask(ReadOnlyMemory<byte> question)
    {
        var m = new MemoryStream();
        try
        {
            using var doc = JsonDocument.Parse(question);
            using var w = new Utf8JsonWriter(m);
            w.WriteStartObject();
            Run(doc.RootElement, w);
            w.WriteEndObject();
        }
        catch (Exception e)
        {
            return Error(e);
        }
        return m.ToArray();
    }

    public static byte[] Error(Exception e)
    {
        var m = new MemoryStream();
        using (var w = new Utf8JsonWriter(m))
        {
            w.WriteStartObject();
            w.WriteString("error", e is Refused ? e.Message : "bug");
            if (e is not Refused)
                w.WriteString("detail", e.ToString());
            w.WriteEndObject();
        }
        return m.ToArray();
    }
}
