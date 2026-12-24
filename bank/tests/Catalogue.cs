// Copyright 2026 Alizé contributors. GPLv3 or any later version.
using System;
using System.Collections.Generic;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Text;
using PKHeX.Core;

namespace Alize.Bank.Tests;

/// <summary>
/// The list the app looks through: a line for each Pokémon of the collections, what it is and where its file is.
/// The Pokémon themselves stay where they are, at the version of that day; the app fetches the one that is opened.
/// </summary>
public static class Catalogue
{
    private sealed record Line(char From, PKM Pk, string Name, string Path, bool Legal, bool Event);

    public static int Make(string folder, string to)
    {
        var desk = new Desk();
        var lines = new List<Line>();
        var text = new StringBuilder();
        foreach (var (letter, repository) in new[] { ('r', "ReignOfComputer/RoCs-PC"), ('s', "Retrosol/COMPETITIVE-DATABASE-USUM"), ('g', "projectpokemon/EventsGallery") })
        {
            var root = Path.Combine(folder, letter.ToString());
            text.Append($"@\t{letter}\t{repository}\t{File.ReadAllText(Path.Combine(folder, letter + ".commit")).Trim()}\n");
            int files = 0, taken = 0, wrong = 0;
            foreach (var file in Directory.EnumerateFiles(root, "*", SearchOption.AllDirectories).Order(StringComparer.Ordinal))
            {
                var path = Path.GetRelativePath(root, file).Replace('\\', '/');
                var kind = Path.GetExtension(file).TrimStart('.').ToLowerInvariant();
                if (kind == "ekx")
                    kind = path.Contains("ORAS XY", StringComparison.Ordinal) ? "ek6" : "ek7";
                if (kind is not ("pk6" or "pk7" or "ek6" or "ek7" or "wc6" or "wc7" or "wc6full" or "wc7full") || (letter == 'g' && !path.StartsWith("Released/", StringComparison.Ordinal)))
                    continue;
                if (path.Contains('\t') || path.Contains('\n'))
                    continue;
                files++;
                try
                {
                    var data = File.ReadAllBytes(file);
                    if (letter == 'g' && MysteryGift.GetMysteryGift((byte[])data.Clone(), "." + kind) is { } card && Known(card))
                        continue;
                    var pk = desk.Read(data, kind);
                    lines.Add(new(letter, pk, letter == 'g' ? Path.GetFileNameWithoutExtension(path) : pk.OriginalTrainerName, path, new LegalityAnalysis(pk).Valid, pk.FatefulEncounter));
                    taken++;
                }
                catch (Refused) { wrong++; }
                catch (Exception e) { wrong++; Console.WriteLine($"{path}: {e.GetType().Name}"); }
            }
            Console.WriteLine($"{repository}: {files} files, {taken} read, {wrong} not");
        }
        // The cards in PKHeX itself, once each: in French, else for everyone, else in English, else as they are
        static int Rank(int l) => l switch { 3 => 0, 0 => 1, 2 => 2, _ => 3 };
        for (int gen = 6; gen <= 7; gen++)
        {
            int n = gen == 6 ? EncounterEvent.MGDB_G6.Length : EncounterEvent.MGDB_G7.Length;
            var cards = Enumerable.Range(0, n).Select(i => (At: i, Card: Desk.Card(gen, i))).Where(z => z.Card.IsEntity && !z.Card.IsEgg)
                .GroupBy(z => (z.Card.CardID, z.Card.Species, z.Card.Form, z.Card.Level, z.Card.IsShiny)).Select(g => g.OrderBy(z => Rank(Desk.LanguageOf(z.Card))).First());
            foreach (var (at, card) in cards)
            {
                var pk = desk.Open(card);
                lines.Add(new('e', pk, card.CardTitle.Replace('\t', ' ').Replace('\n', ' ').Trim(), $"{gen}/{at}", new LegalityAnalysis(pk).Valid, true));
            }
        }
        // The same one at several stages of its travels: as it was in the oldest game that can take it
        int before = lines.Count;
        var kept = lines.GroupBy(z => z.From == 'e' ? (z.Path, 0u, 0u, 0u, (ushort)0) : ("", z.Pk.EncryptionConstant, z.Pk.PID, z.Pk.ID32, z.Pk.Species))
            .Select(g => g.OrderBy(z => z.Legal ? 0 : 1).ThenBy(z => z.Pk.Format).First())
            .OrderBy(z => z.Pk.Species).ThenBy(z => z.Legal ? 0 : 1).ThenBy(z => z.From == 'e' ? 0 : 1).ThenBy(z => z.Pk.IsShiny ? 0 : 1).ThenBy(z => z.Pk.Form).ThenByDescending(z => z.Pk.CurrentLevel).ToList();
        foreach (var z in kept)
        {
            var flags = (z.Pk.IsShiny ? 1 : 0) | (z.Legal ? 2 : 0) | (z.Event ? 4 : 0);
            text.Append($"{z.From}\t{z.Pk.Species}\t{z.Pk.Form}\t{z.Pk.Gender}\t{z.Pk.CurrentLevel}\t{z.Pk.Format}\t{flags}\t{z.Name.Replace('\t', ' ')}\t{z.Path}\n");
        }
        Directory.CreateDirectory(Path.GetDirectoryName(to)!);
        using (var file = File.Create(to))
        using (var zip = new GZipStream(file, CompressionLevel.SmallestSize))
            zip.Write(Encoding.UTF8.GetBytes(text.ToString()));
        Console.WriteLine($"{before} read, {kept.Count} different, {kept.Count(z => z.Legal)} legal, {kept.Count(z => z.Pk.IsShiny)} shiny, {kept.Count(z => z.Event)} events, {kept.Select(z => z.Pk.Species).Distinct().Count()} kinds, {kept.Where(z => z.Pk.Format == 6).Select(z => z.Pk.Species).Distinct().Count()} for the sixth generation");
        foreach (var g in kept.GroupBy(z => z.From))
            Console.WriteLine($"  {g.Key}: {g.Count()}, {g.Count(z => z.Legal)} legal");
        Console.WriteLine($"{new FileInfo(to).Length} bytes, {text.Length} characters");
        return kept.Count > 5000 ? 0 : 1;
    }

    private static bool Known(MysteryGift card) => card switch
    {
        WC6 a => EncounterEvent.MGDB_G6.Any(z => z.CardID == a.CardID && z.Species == a.Species && z.Form == a.Form && z.IsShiny == a.IsShiny),
        WC7 b => EncounterEvent.MGDB_G7.Any(z => z.CardID == b.CardID && z.Species == b.Species && z.Form == b.Form && z.IsShiny == b.IsShiny),
        _ => true,
    };
}
