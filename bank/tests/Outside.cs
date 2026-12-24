// Copyright 2026 Alizé contributors. GPLv3 or any later version.
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Linq;
using System.Text;
using System.Text.Json;
using PKHeX.Core;

namespace Alize.Bank.Tests;

/// <summary> Those that come from outside a save: cards, files, text, made on request. </summary>
public static class Outside
{
    public static void Try(Desk desk, Action<string, bool, string> check, bool all)
    {
        JsonElement Ask(string q) => JsonDocument.Parse(desk.Ask(Encoding.UTF8.GetBytes(q))).RootElement;
        string Error(JsonElement e) => e.TryGetProperty("error", out var v) ? v.GetString() + " " + (e.TryGetProperty("detail", out var d) ? d.GetString() : "") : "";

        var kinds = Ask("{\"do\":\"kinds\",\"language\":\"fr\"}").GetProperty("names");
        check("names of the kinds", kinds.GetArrayLength() == 808 && kinds[725].GetString() == "Flamiaou", kinds[725].GetRawText());
        var forms = Ask("{\"do\":\"forms\",\"species\":745}");
        check("three Lycanroc", forms.GetProperty("forms").GetArrayLength() == 3, forms.GetRawText());
        forms = Ask("{\"do\":\"forms\",\"species\":6}");
        check("no Mega Charizard to keep", forms.GetProperty("forms").GetArrayLength() == 1, forms.GetRawText());

        // Made, for each game
        foreach (var six in new[] { false, true })
        {
            var clock = Stopwatch.StartNew();
            var longest = (0L, 0);
            var wrong = new List<string>();
            int right = 0;
            for (ushort s = 1; s <= (six ? 721 : 807); s += (ushort)(all ? 1 : 23))
            {
                var from = clock.ElapsedMilliseconds;
                PKM? pk = null;
                try { pk = desk.Build(new Desk.Wish(s, (byte)(s == 774 ? 7 : 0), 50, false, six)); }
                catch (Exception e) { wrong.Add($"{s} {e.GetType().Name} {e.StackTrace?.Split('\n')[0].Trim()}"); continue; }
                if (clock.ElapsedMilliseconds - from is var ms && ms > longest.Item1)
                    longest = (ms, s);
                if (pk is not null && pk.Species == s && pk.Format == (six ? 6 : 7) && new LegalityAnalysis(pk) is var la && la.Valid)
                    right++;
                else
                    wrong.Add(pk is null ? $"{s} none" : $"{s} {new LegalityAnalysis(pk).Report("en").Replace("\r", "").Replace('\n', '|')}");
            }
            Console.WriteLine($"made for {(six ? "Alpha Sapphire" : "Ultra Sun")}: {right} legal, {wrong.Count} not, {clock.ElapsedMilliseconds} ms, the longest {longest}");
            foreach (var z in wrong.Take(60))
                Console.WriteLine("    " + z);
            check("nearly all can be made", right > wrong.Count * 20, "");
        }
        foreach (var (kind, form, level, six) in new[] { (725, 0, 5, false), (727, 0, 100, false), (25, 0, 30, true), (94, 0, 60, false), (445, 0, 100, true), (745, 2, 40, false), (37, 1, 20, false), (133, 0, 1, false) })
        {
            var made = Ask($"{{\"do\":\"make\",\"species\":{kind},\"form\":{form},\"level\":{level},\"shiny\":true,\"generation\":{(six ? 6 : 7)}}}");
            var ok = Error(made) == "" && made.GetProperty("slots")[0] is var one && one.GetProperty("shiny").GetBoolean() && one.GetProperty("legal").GetBoolean()
                && one.GetProperty("form").GetInt32() == form && one.GetProperty("level").GetInt32() >= level;
            check($"a shiny {kind}-{form} at level {level}", ok, made.GetRawText() + (Error(made) == "" ? Ask("{\"do\":\"one\",\"name\":\"guest\",\"box\":0,\"slot\":0}").GetProperty("why").GetString() : ""));
        }

        // The cards
        int cards = 0, legal = 0;
        for (int gen = 6; gen <= 7; gen++)
        {
            int n = gen == 6 ? EncounterEvent.MGDB_G6.Length : EncounterEvent.MGDB_G7.Length;
            for (int i = 0; i < n; i += all ? 1 : 17)
            {
                var card = Desk.Card(gen, i);
                if (!card.IsEntity || card.IsEgg)
                    continue;
                cards++;
                var pk = desk.Open(card);
                if (new LegalityAnalysis(pk).Valid)
                    legal++;
                else if (cards - legal < 25)
                    Console.WriteLine($"    card {gen}/{i} {card.CardHeader} {card.Species}: {new LegalityAnalysis(pk).Report("en").Replace("\r", "").Replace('\n', '|')}");
            }
        }
        check($"cards: {legal} legal of {cards}", legal > cards * 0.9, "");

        // To the bank, twice: the one looked at stays
        var first = Enumerable.Range(0, EncounterEvent.MGDB_G7.Length).First(i => Desk.Card(7, i) is { IsEntity: true, IsEgg: false });
        var seen = Ask($"{{\"do\":\"event\",\"generation\":7,\"at\":{first}}}");
        check("a card", Error(seen) == "" && seen.GetProperty("slots").GetArrayLength() == 1, seen.GetRawText());
        for (int i = 0; i < 2; i++)
        {
            var sent = Ask("{\"do\":\"send\",\"from\":{\"name\":\"guest\",\"box\":0,\"slot\":0},\"to\":\"bank\",\"box\":59}");
            check("into the bank", Error(sent) == "" && sent.GetProperty("box").GetInt32() == 59 && sent.GetProperty("slot").GetInt32() == i, sent.GetRawText());
        }
        // A file, right and wrong
        var file = new byte[232];
        desk.Build(new Desk.Wish(258, 0, 20, false, true))!.Data[..232].CopyTo(file);
        string Bring(byte[] d, string kind, int species) => Error(Ask($"{{\"do\":\"bring\",\"data\":\"{Convert.ToBase64String(d)}\",\"kind\":\"{kind}\",\"species\":{species}}}"));
        check("a file", Bring(file, "pk6", 258) == "", Bring(file, "pk6", 258));
        check("not the one asked for", Bring(file, "pk6", 1).StartsWith("file"), "");
        file[100] ^= 1;
        check("a damaged file", Bring(file, "pk6", 258).StartsWith("file"), "");
        check("not a file of these", Bring([1, 2, 3], "zip", 0).StartsWith("file"), "");
        // A team
        const string team = "Flammy (Incineroar) (M) @ Leftovers\\nAbility: Blaze\\nLevel: 50\\nEVs: 252 HP / 252 Atk / 4 SpD\\nAdamant Nature\\n- Fake Out\\n- Flare Blitz\\n- Darkest Lariat\\n- U-turn\\n\\nGarchomp @ Rocky Helmet\\nAbility: Rough Skin\\nShiny: Yes\\nEVs: 252 Atk / 4 SpD / 252 Spe\\nJolly Nature\\n- Earthquake\\n- Dragon Claw\\n- Stealth Rock\\n- Swords Dance";
        var paste = Ask($"{{\"do\":\"paste\",\"generation\":7,\"text\":\"{team}\"}}");
        check("a team as text", Error(paste) == "" && paste.GetProperty("slots").GetArrayLength() == 2, paste.GetRawText());
        for (int i = 0; i < 2 && Error(paste) == ""; i++)
        {
            var one = Ask($"{{\"do\":\"one\",\"name\":\"guest\",\"box\":0,\"slot\":{i}}}");
            check("one of the team", one.GetProperty("legal").GetBoolean(), one.GetRawText());
        }
        check("not a team", Error(Ask("{\"do\":\"paste\",\"generation\":7,\"text\":\"bonjour\"}")).StartsWith("text"), "");
        desk.Load("bank", []);
    }
}
