// PokeFinderPlus: new file. Golden files for the Gen 6 wild and egg generators: runs 3DSRNGTool's own Wild6 and Egg6
// code (the "Normal" Gen 6 search, no TinyMT timeline) and dumps every result for the C++ port to be checked against.
using System;
using System.IO;
using System.Linq;
using System.Text;
using Pk3DSRNGTool;
using Pk3DSRNGTool.Core;
using Pk3DSRNGTool.RNG;

static class GoldenWildEgg
{
    static readonly uint[] Seeds = { 0x12345678, 0xDEADBEEF };
    static readonly (int min, int max)[] Frames = { (0, 29), (2000, 2004) };

    // Species seen in X/Y single encounters, with every gender-ratio kind (random, male/female only, genderless) and a
    // baby (Undiscovered group: 3 perfect IVs in X/Y)
    static readonly int[] Species = { 425, 686, 707, 703, 702, 710, 298, 415, 701, 128, 241, 669, 690, 688, 25, 81 };

    // (type, extra PID rolls, perfect IVs, HA possible, delay) as 3DSRNGTool's getWildSetting sets them
    // Normal 1 roll; Rock Smash; Friend Safari +4 rolls, 2 IVs, HA when unlocked; Fishing +2 x chain (max 40)
    static readonly (string name, EncounterType type, int extraRolls, int ivcnt, bool ha, int delay)[] Kinds =
    {
        ("Normal", EncounterType.Normal, 0, -1, false, 6),
        ("RockSmash", EncounterType.RockSmash, 0, -1, false, 280),
        ("FriendSafari", EncounterType.FriendSafari, 4, 2, false, 6),
        ("FriendSafariHA", EncounterType.FriendSafari, 4, 2, true, 6),
        ("Fishing0", EncounterType.Fishing, 0, -1, false, 14),
        ("Fishing5", EncounterType.Fishing, 10, -1, false, 14),
        ("Fishing25", EncounterType.Fishing, 40, -1, false, 14),
    };

    // (sync nature or 0xFF, assume synced, shiny charm, TSV, TRV, consider delay)
    static readonly (byte sync, bool synced, bool charm, int tsv, byte trv, bool delay)[] Setups =
    {
        (0xFF, false, false, 1234, 0, false),
        (5, true, true, 3000, 7, true),
        (17, false, false, 0, 15, true),
    };

    public static void Wild(string outPath)
    {
        var sb = new StringBuilder();
        sb.Append("{\"source\":\"3DSRNGTool 1.0.6 (wwwwwwzx, MIT), Wild6 via RNGPool.Generate6\",\"cases\":[\n");
        int cases = 0, rows = 0;
        foreach (var sp in Species)
        foreach (var k in Kinds)
        foreach (var su in Setups)
        foreach (var seed in Seeds)
        foreach (var fr in Frames)
        {
            RNGPool.Clear();
            var setting = new Wild6
            {
                Synchro_Stat = su.sync,
                TSV = su.tsv,
                TRV = su.trv,
                ShinyCharm = su.charm,
                Wildtype = k.type,
                IsORAS = false,
                HA = k.ha,
                _ivcnt = k.ivcnt,
                _PIDroll_count = k.extraRolls,
                BlankGenderRatio = 0xFF,
                SpecForm = Enumerable.Repeat(sp, 13).ToArray(),
                SlotLevel = new byte[13],
            };
            setting.SpecForm[0] = 0;
            setting.Markslots();
            setting.SlotSplitter = WildRNG.SlotDistribution[2];
            RNGPool.igenerator = setting;
            RNGPool.TinySynced = su.synced;
            RNGPool.DelayTime = k.delay;
            RNGPool.Considerdelay = su.delay;

            var rng = new MersenneTwister(seed);
            for (int i = 0; i < fr.min; i++)
                rng.Next();
            RNGPool.CreateBuffer(rng, 400 + k.delay);

            if (cases++ > 0) sb.Append(",\n");
            sb.Append($"{{\"species\":{sp},\"kind\":\"{k.name}\",\"extraRolls\":{k.extraRolls},\"perfectIVs\":{Math.Max(0, k.ivcnt)},\"hiddenAbility\":{(k.ha ? "true" : "false")},\"delay\":{k.delay}");
            sb.Append($",\"syncNature\":{su.sync},\"assumeSynced\":{(su.synced ? "true" : "false")},\"shinyCharm\":{(su.charm ? "true" : "false")},\"tsv\":{su.tsv},\"trv\":{su.trv},\"considerDelay\":{(su.delay ? "true" : "false")}");
            sb.Append($",\"seed\":{seed},\"min\":{fr.min},\"max\":{fr.max},\"results\":[");
            for (int i = fr.min; i <= fr.max; i++, RNGPool.AddNext(rng))
            {
                var r = (ResultW6)RNGPool.Generate6();
                if (i > fr.min) sb.Append(',');
                // [frame, EC, PID, iv0..iv5, ability (1/2/3), nature, gender (1 male, 2 female, 0 none), shiny (0/1/2), synchronized]
                sb.Append($"[{i},{r.EC},{r.PID},{string.Join(",", r.IVs)},{r.Ability},{r.Nature},{r.Gender},{(r.SquareShiny ? 2 : r.Shiny ? 1 : 0)},{(r.Synchronize ? 1 : 0)}]");
                rows++;
            }
            sb.Append("]}");
        }
        sb.Append("\n]}\n");
        File.WriteAllText(outPath, sb.ToString());
        Console.WriteLine($"{cases} cases, {rows} results -> {outPath}");

        // The Undiscovered egg group (3 perfect IVs for a wild X/Y Pokemon), species 1-721, base forms
        var und = Enumerable.Range(1, 721).Where(s => PersonalTable.ORAS.getFormeEntry(s, 0).EggGroups[0] == 0xF);
        File.WriteAllText(Path.ChangeExtension(outPath, ".undiscovered.txt"), string.Join(",", und) + "\n");
    }

    // (male IVs, female IVs, male item, female item) with items 0 none, 1 Everstone, 2 Destiny Knot, 3-8 Power (HP..Spe)
    static readonly (int[] m, int[] f, byte mi, byte fi)[] Parents =
    {
        (new[] { 31, 31, 31, 31, 31, 31 }, new[] { 0, 1, 2, 3, 4, 5 }, 0, 0),
        (new[] { 31, 0, 31, 31, 31, 31 }, new[] { 10, 11, 12, 13, 14, 15 }, 2, 1),
        (new[] { 1, 2, 3, 4, 5, 6 }, new[] { 30, 29, 28, 27, 26, 25 }, 1, 1),
        (new[] { 7, 7, 7, 7, 7, 7 }, new[] { 20, 21, 22, 23, 24, 25 }, 3, 8),
        (new[] { 31, 30, 29, 28, 27, 26 }, new[] { 16, 17, 18, 19, 20, 21 }, 5, 0),
        (new[] { 9, 8, 7, 6, 5, 4 }, new[] { 31, 31, 31, 0, 0, 0 }, 0, 6),
    };

    // (gender ratio, nidoran/volbeat type, inherited ability slot 0/1/2)
    static readonly (int ratio, bool nido, byte ability)[] Species6 =
    {
        (0x7F, false, 0), (0x1F, false, 1), (0xBF, false, 2), (0xFF, false, 0), (0xFE, false, 1), (0x00, false, 2), (0x7F, true, 0),
    };

    // (shiny charm, masuda, accept)
    static readonly (bool charm, bool mm, bool accept)[] Modes =
    {
        (false, false, true), (true, false, true), (false, true, true), (true, true, true), (false, false, false), (true, false, false),
    };

    public static void Egg(string outPath)
    {
        var sb = new StringBuilder();
        sb.Append("{\"source\":\"3DSRNGTool 1.0.6 (wwwwwwzx, MIT), Egg6 via RNGPool.Generate6\",\"cases\":[\n");
        int cases = 0, rows = 0;
        int pi = 0;
        foreach (var p in Parents)
        {
            foreach (var s in Species6)
            foreach (var mode in Modes)
            foreach (var seed in Seeds)
            foreach (var fr in Frames)
            foreach (bool delay in new[] { false, true })
            {
                RNGPool.Clear();
                var setting = new Egg6
                {
                    MaleIVs = p.m,
                    FemaleIVs = p.f,
                    MaleItem = p.mi,
                    FemaleItem = p.fi,
                    ShinyCharm = mode.charm,
                    MMethod = mode.mm,
                    NidoType = s.nido,
                    InheritAbility = s.ability,
                    TSV = (ushort)(1000 + pi * 7),
                    TRV = (byte)(pi * 3 % 16),
                    Gender = FuncUtil.getGenderRatio(s.ratio),
                    IsMainRNGEgg = !mode.charm && !mode.mm && mode.accept,
                    OtherTSVs = new int[0],
                };
                setting.MarkItem();
                RNGPool.igenerator = setting;
                RNGPool.DelayTime = 38;
                RNGPool.Considerdelay = delay;

                var rng = new MersenneTwister(seed);
                for (int i = 0; i < fr.min; i++)
                    rng.Next();
                RNGPool.CreateBuffer(rng, 4 + (delay ? 38 : 0));

                if (cases++ > 0) sb.Append(",\n");
                sb.Append($"{{\"parents\":{pi},\"maleIVs\":[{string.Join(",", p.m)}],\"femaleIVs\":[{string.Join(",", p.f)}],\"maleItem\":{p.mi},\"femaleItem\":{p.fi}");
                sb.Append($",\"genderRatio\":{s.ratio},\"nidoType\":{(s.nido ? "true" : "false")},\"ability\":{s.ability}");
                sb.Append($",\"shinyCharm\":{(mode.charm ? "true" : "false")},\"masuda\":{(mode.mm ? "true" : "false")},\"accept\":{(mode.accept ? "true" : "false")}");
                sb.Append($",\"tsv\":{setting.TSV},\"trv\":{setting.TRV},\"delay\":{(delay ? 38 : 0)},\"seed\":{seed},\"min\":{fr.min},\"max\":{fr.max},\"results\":[");
                for (int i = fr.min; i <= fr.max; i++, RNGPool.AddNext(rng))
                {
                    var r = (ResultE6)RNGPool.Generate6();
                    if (i > fr.min) sb.Append(',');
                    // [frame, seed lo, seed hi, PID (-1 none), shiny (0/1/2), iv0..iv5, inherited (-1 random, 1 male, 0 female) x6,
                    //  both-Everstone parent (-1 n/a, 1 male, 0 female), ability (1/2/3), nature, gender (1 male, 2 female, 0 none), EC]
                    bool hasPid = setting.IsMainRNGEgg || mode.charm || mode.mm;
                    string inh = string.Join(",", r.InheritMaleIV.Select(b => b == null ? -1 : b == true ? 1 : 0));
                    string be = r.BE_InheritParents == null ? "-1" : r.BE_InheritParents == true ? "1" : "0";
                    sb.Append($"[{i},{(uint)r.EggSeed},{(uint)(r.EggSeed >> 32)},{(hasPid ? ((long)r.PID).ToString() : "-1")},{(r.SquareShiny ? 2 : r.Shiny ? 1 : 0)},{string.Join(",", r.IVs)},{inh},{be},{r.Ability},{r.Nature},{r.Gender},{r.EC}]");
                    rows++;
                }
                sb.Append("]}");
            }
            pi++;
        }
        sb.Append("\n]}\n");
        File.WriteAllText(outPath, sb.ToString());
        Console.WriteLine($"{cases} cases, {rows} results -> {outPath}");
    }
}
