// Copyright 2026 Alizé contributors. GPLv3 or any later version.
using System;
using System.Collections.Generic;
using System.Linq;
using System.Text.Json;
using PKHeX.Core;

namespace Alize.Bank;

/// <summary>
/// Those that come from outside the saved games: event cards, files, teams as text, and those made on request.
/// They wait as guests, to be looked at; only "move" and "send" put one in the bank.
/// </summary>
public sealed partial class Desk
{
    public const string GuestName = "guest";
    public const int MaxGuests = 30;
    private List<PKM> guests = [];

    private void Welcome(List<PKM> all, Utf8JsonWriter w)
    {
        ParseSettings.ClearActiveTrainer(); // in nobody's hands yet
        guests = all;
        w.WriteStartArray("slots");
        foreach (var pk in all)
        {
            w.WriteStartObject();
            Short(pk, w);
            w.WriteBoolean("legal", new LegalityAnalysis(pk).Valid);
            w.WriteEndObject();
        }
        w.WriteEndArray();
    }

    private static readonly GameVersion[] Seventh = [GameVersion.US, GameVersion.UM, GameVersion.SN, GameVersion.MN];
    private static readonly GameVersion[] SixthOnes = [GameVersion.AS, GameVersion.OR, GameVersion.X, GameVersion.Y];

    /// <summary> Who receives it: the player of a save that is open, of the same generation when there is one. </summary>
    private SimpleTrainerInfo Player(GameVersion version, int speaks = 0)
    {
        var sav = saves.Values.OrderBy(z => z.Generation == version.Generation ? 0 : 1).FirstOrDefault();
        var own = language switch { "fr" => LanguageID.French, "de" => LanguageID.German, "es" => LanguageID.Spanish, "it" => LanguageID.Italian, "ja" => LanguageID.Japanese, "ko" => LanguageID.Korean, _ => LanguageID.English };
        var tongue = speaks != 0 ? speaks : sav?.Language is > 0 and var l ? l : (int)own;
        // Where a console of that language is at home
        var (console, country) = (LanguageID)tongue switch
        {
            LanguageID.Japanese => (0, 1), LanguageID.Korean => (5, 136), LanguageID.ChineseS => (4, 144), LanguageID.ChineseT => (6, 128),
            LanguageID.English => (1, 49), LanguageID.German => (2, 78), LanguageID.Spanish => (2, 105), LanguageID.Italian => (2, 83), _ => (2, 77),
        };
        var info = new SimpleTrainerInfo(version)
        {
            OT = "Alizé", TID16 = 26122, SID16 = 1224, Language = tongue, ConsoleRegion = (byte)console, Country = (byte)country, Region = 0,
        };
        return sav is null ? info : info with { OT = sav.OT, TID16 = sav.TID16, SID16 = sav.SID16, Gender = sav.Gender };
    }

    private void Kinds(Utf8JsonWriter w)
    {
        w.WriteStartArray("names");
        for (int i = 0; i <= 807; i++)
            w.WriteStringValue(i == 0 ? "" : Strings.specieslist[i]);
        w.WriteEndArray();
    }

    /// <summary> Whether it can be kept as it is in that generation, and is not only for a battle. </summary>
    private static bool Lasting(ushort species, byte form, byte generation)
    {
        IPersonalTable table = generation == 6 ? PersonalTable.AO : PersonalTable.USUM;
        var context = generation == 6 ? EntityContext.Gen6 : EntityContext.Gen7;
        return species <= (generation == 6 ? 721 : 807) && table.IsPresentInGame(species, form) && !FormInfo.IsBattleOnlyForm(species, form, generation)
            && !FormInfo.IsFusedForm(species, form, generation) && !FormInfo.IsTotemForm(species, form, context);
    }

    private void Forms(JsonElement q, Utf8JsonWriter w)
    {
        var species = q.GetProperty("species").GetUInt16();
        w.WriteStartArray("forms");
        var names = FormConverter.GetFormList(species, Strings.types, Strings.forms, GameInfo.GenderSymbolUnicode, EntityContext.Gen7);
        for (byte f = 0; f < Math.Max(1, names.Length); f++)
        {
            bool six = Lasting(species, f, 6), seven = Lasting(species, f, 7);
            if (!six && !seven)
                continue;
            w.WriteStartObject();
            w.WriteNumber("form", f);
            w.WriteString("name", f < names.Length ? names[f] : "");
            w.WriteBoolean("six", six);
            w.WriteBoolean("seven", seven);
            w.WriteEndObject();
        }
        w.WriteEndArray();
    }

    // The cards that PKHeX knows

    public static MysteryGift Card(int generation, int at) => generation == 6 ? EncounterEvent.MGDB_G6[at] : EncounterEvent.MGDB_G7[at];

    public static int LanguageOf(MysteryGift g) => g switch { WC6 a => a.RestrictLanguage, WC7 b => b.RestrictLanguage, _ => 0 };

    public PKM Open(MysteryGift card)
    {
        ParseSettings.ClearActiveTrainer();
        if (card is not (WC6 or WC7) || !card.IsEntity || card.IsEgg)
            throw new Refused(card.IsEgg ? "egg" : "card");
        PKM? best = null;
        foreach (var version in card is WC6 ? SixthOnes : Seventh)
        {
            if (card is WC6 a ? !a.CanBeReceivedByVersion(version) : !((WC7)card).CanBeReceivedByVersion(version))
                continue;
            var pk = card.ConvertToPKM(Player(version, LanguageOf(card)));
            pk.RefreshChecksum();
            best ??= pk;
            if (new LegalityAnalysis(pk).Valid)
                return pk;
        }
        return best ?? throw new Refused("card");
    }

    private void Event(JsonElement q, Utf8JsonWriter w) => Welcome([Open(Card(q.GetProperty("generation").GetInt32(), q.GetProperty("at").GetInt32()))], w);

    // Files

    /// <summary> What a file holds, a Pokémon or a card. </summary>
    public PKM Read(byte[] data, string kind)
    {
        if (data.Length is WC6.Size or WC6Full.Size)
        {
            var card = MysteryGift.GetMysteryGift(data, "." + kind) ?? MysteryGift.GetMysteryGift(data);
            return Open(card ?? throw new Refused("file"));
        }
        if (data.Length is not (232 or 260))
            throw new Refused("file");
        PKM pk = kind is "pk6" or "ek6" ? new PK6(data) : kind is "pk7" or "ek7" ? new PK7(data)
            : EntityFormat.GetFromBytes(data, EntityContext.Gen7) ?? throw new Refused("file");
        if (pk is not (PK6 or PK7) || !pk.ChecksumValid || pk.Species == 0 || pk.Species > pk.MaxSpeciesID)
            throw new Refused("file");
        if (pk.IsEgg)
            throw new Refused("egg");
        return pk;
    }

    private void Bring(JsonElement q, Utf8JsonWriter w)
    {
        var pk = Read(q.GetProperty("data").GetBytesFromBase64(), (q.GetProperty("kind").GetString() ?? "").ToLowerInvariant());
        if (q.TryGetProperty("species", out var s) && s.GetInt32() != pk.Species)
            throw new Refused("file"); // not the one that was asked for
        Welcome([pk], w);
    }

    /// <summary> Several files at once: those that can be read. </summary>
    private void BringAll(JsonElement q, Utf8JsonWriter w)
    {
        var all = new List<PKM>();
        Refused? why = null;
        foreach (var f in q.GetProperty("files").EnumerateArray())
        {
            try
            {
                all.Add(Read(f.GetProperty("data").GetBytesFromBase64(), (f.GetProperty("kind").GetString() ?? "").ToLowerInvariant()));
            }
            catch (Refused e)
            {
                why = e;
            }
        }
        if (all.Count == 0)
            throw why ?? new Refused("file");
        Welcome(all, w);
    }

    /// <summary> A team as text, the way Showdown writes it, in any language it knows. </summary>
    private void Paste(JsonElement q, Utf8JsonWriter w)
    {
        var text = q.GetProperty("text").GetString() ?? "";
        var six = q.GetProperty("generation").GetInt32() == 6;
        var all = new List<PKM>();
        foreach (var part in text.Replace("\r", "").Split("\n\n", StringSplitOptions.RemoveEmptyEntries | StringSplitOptions.TrimEntries))
        {
            if (all.Count == MaxGuests)
                break;
            if (part.StartsWith("===", StringComparison.Ordinal) && !part.Contains('\n'))
                continue;
            if (!ShowdownParsing.TryParseAnyLanguage(part, out var set) || set.Species == 0 || set.Species > (six ? 721 : 807))
                continue;
            if (!Lasting(set.Species, set.Form, six ? (byte)6 : (byte)7) && set.Form != 0 && !FormInfo.IsBattleOnlyForm(set.Species, set.Form, 7))
                continue;
            var form = FormInfo.IsBattleOnlyForm(set.Species, set.Form, 7) ? FormInfo.GetOutOfBattleForm(set.Species, set.Form, 7) : set.Form;
            var wish = new Wish(set.Species, form, Math.Clamp(set.Level, (byte)1, (byte)100), set.Shiny, six) { Set = set };
            if (Build(wish) is { } pk)
                all.Add(pk);
        }
        if (all.Count == 0)
            throw new Refused("text");
        Welcome(all, w);
    }

    // Made on request

    private static readonly EncounterTypeGroup[] Ways =
        [EncounterTypeGroup.Static, EncounterTypeGroup.Slot, EncounterTypeGroup.Egg, EncounterTypeGroup.Trade, EncounterTypeGroup.Mystery];

    public sealed record Wish(ushort Species, byte Form, byte Level, bool Shiny, bool Six)
    {
        public byte? Gender { get; init; }
        public ShowdownSet? Set { get; init; }
    }

    private void Make(JsonElement q, Utf8JsonWriter w)
    {
        var wish = new Wish(q.GetProperty("species").GetUInt16(), q.GetProperty("form").GetByte(), (byte)Math.Clamp(q.GetProperty("level").GetInt32(), 1, 100),
            Flag(q, "shiny"), q.GetProperty("generation").GetInt32() == 6);
        Welcome([Build(wish) ?? throw new Refused("none")], w);
    }

    /// <summary>
    /// One that a player could have: from the ways to meet it that PKHeX knows, the first that gives one it finds
    /// legal. Without any, the nearest, for the sheet to say what is wrong; null when nobody can have it at all.
    /// </summary>
    public PKM? Build(Wish wish)
    {
        ParseSettings.ClearActiveTrainer();
        RecentTrainerCache.SetRecentTrainer(Player(wish.Six ? GameVersion.AS : GameVersion.US));
        EncounterMovesetGenerator.PriorityList = Ways;
        PKM? near = null;
        ReadOnlyMemory<ushort> moves = wish.Set is { } set ? set.Moves.Where(z => z != 0).ToArray() : Array.Empty<ushort>();
        foreach (var wanted in moves.Length == 0 ? [moves] : new[] { moves, Array.Empty<ushort>() })
        {
            foreach (var late in new[] { false, true }) // those met above the level asked for come last
            {
                foreach (var version in wish.Six ? SixthOnes : [.. Seventh, .. SixthOnes])
                {
                    if (wish.Species > (version.Generation == 6 ? 721 : 807) || (version.Generation == 6 && !PersonalTable.AO.IsPresentInGame(wish.Species, wish.Form)))
                        continue;
                    var player = Player(version);
                    var like = EntityBlank.GetBlank(version.Generation);
                    like.Species = wish.Species;
                    like.Form = wish.Form;
                    like.Gender = like.PersonalInfo.IsDualGender ? (byte)0 : like.PersonalInfo.FixedGender();
                    like.CurrentLevel = 100;
                    int tries = 0;
                    foreach (var way in EncounterMovesetGenerator.GenerateEncounters(like, player, wanted, version))
                    {
                        if (way is not IEncounterConvertible how || way.LevelMin > wish.Level != late || (way.IsEgg && way is MysteryGift))
                            continue;
                        if (way.Context is not (EntityContext.Gen6 or EntityContext.Gen7) || tries++ == 24)
                            break;
                        foreach (var traded in new[] { false, true })
                        {
                            if (Shaped(how, wish, player, traded) is not { } pk)
                                continue;
                            if (!wish.Six && pk is PK6)
                            {
                                if (EntityConverter.ConvertToType(pk, typeof(PK7), out _) is not { } on)
                                    continue;
                                pk = on;
                                pk.RefreshChecksum();
                            }
                            if (pk.IsShiny == wish.Shiny && new LegalityAnalysis(pk).Valid)
                                return pk;
                            near ??= pk;
                        }
                    }
                }
            }
        }
        // Some are only what they are from a level on
        if (wish.Level < 100 && Build(wish with { Level = (byte)Math.Min(100, wish.Level + 10) }) is { } later && later.IsShiny == wish.Shiny && new LegalityAnalysis(later).Valid)
            return later;
        if (near is not null && near.IsShiny != wish.Shiny)
        {
            near.SetIsShiny(wish.Shiny);
            near.RefreshChecksum();
        }
        return near;
    }

    private static PKM? Shaped(IEncounterConvertible way, Wish wish, SimpleTrainerInfo player, bool traded)
    {
        var set = wish.Set;
        var criteria = EncounterCriteria.Unrestricted with
        {
            Shiny = wish.Shiny ? Shiny.Always : Shiny.Never,
            Nature = set?.Nature ?? Nature.Random,
        };
        var pk = way.ConvertToPKM(player, criteria);
        if (pk is not (PK6 or PK7) || pk.IsEgg)
            return null;
        bool grown = pk.Species != wish.Species;
        if (grown || pk.Form != wish.Form)
        {
            var at = Math.Clamp(pk.AbilityNumber >> 1, 0, 2);
            pk.Species = wish.Species;
            pk.Form = wish.Form;
            if (!pk.PersonalInfo.IsDualGender)
                pk.Gender = pk.PersonalInfo.FixedGender();
            pk.RefreshAbility(at);
            if (!pk.IsNicknamed)
                pk.ClearNickname();
        }
        if (set is not null)
        {
            Dressed(pk, set);
            grown = true;
        }
        // One that has grown needs a level above the one it was met at
        pk.CurrentLevel = (byte)Math.Clamp(Math.Max(wish.Level, Math.Max(pk.CurrentLevel, pk.MetLevel + (pk.Species != ((ISpeciesForm)way).Species ? 1 : 0))), 1, 100);
        if (traded && pk is G6PKM g)
        {
            // Some only grow in a trade: it has been to a friend's and back
            g.UpdateHandler(player with { OT = "Alizé", TID16 = 1, SID16 = 2 });
        }
        var la = new LegalityAnalysis(pk);
        if (!la.Valid)
        {
            Span<ushort> relearn = stackalloc ushort[4];
            la.GetSuggestedRelearnMovesFromEncounter(relearn);
            if (way is IEncounterEgg || !MoveResult.AllValid(la.Info.Relearn)) // what an egg was born with
                pk.SetRelearnMoves(relearn);
            if (set is null || set.Moves[0] == 0)
            {
                Span<ushort> moves = stackalloc ushort[4];
                la.GetSuggestedCurrentMoves(moves);
                if (moves[0] != 0)
                    pk.SetMoves(moves);
            }
        }
        pk.HealPP();
        pk.RefreshChecksum();
        return pk;
    }

    /// <summary> What the text asks for beyond the kind. </summary>
    private static void Dressed(PKM pk, ShowdownSet set)
    {
        if (set.Moves[0] != 0)
            pk.SetMoves(set.Moves);
        pk.ApplyHeldItem(set.HeldItem, set.Context);
        pk.SetIVs(set.IVs);
        pk.SetEVs(set.EVs);
        if (set.Ability >= 0)
        {
            for (int i = 0; i < pk.PersonalInfo.AbilityCount; i++)
            {
                if (pk.PersonalInfo.GetAbilityAtIndex(i) != set.Ability)
                    continue;
                pk.RefreshAbility(i);
                break;
            }
        }
        if (set.Gender is { } g && pk.PersonalInfo.IsDualGender)
            pk.Gender = g;
        if (set.Nickname.Length != 0)
            pk.SetNickname(set.Nickname);
        pk.CurrentFriendship = set.Friendship;
    }
}
