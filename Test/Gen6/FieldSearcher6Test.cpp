/*
 * This file is part of PokéFinder
 * Copyright (C) 2017-2024 by Admiral_Fish, bumba, and EzPzStreamz
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 3
 * of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.
 *
 * PokeFinderPlus: new file. Films 1-3 (X, 2DS, Ambrette lab, 2026-12-18): stretch onsets read from the films in frames
 * after the first lab image at 59.834, boot clocks found by the research solver (~/xy-ws/film/solve2, runs f1r, g2c, g3c).
 * Route 8: fs2.Field(0x5EED1234, n0 412, timer 13, NPC 149 = 2 * range(O[410], 60) + 101).run(6200).fires.
 */

#include "FieldSearcher6Test.hpp"
#include <Core/Gen6/Searchers/FieldSearcher6.hpp>
#include <QTest>
#include <algorithm>
#include <set>

namespace
{
    /// Walkers' start in the film save: A middle tile facing 3, wait 8; B near tile facing 0, wait 53 (state c)
    const FieldWanderer6 A_START { 1, 3, false, 8 };
    const FieldWanderer6 B_START { 1, 0, false, 53 };

    /// Film 1: walker B's place as the film shows it (first and last observed frame of each run, code)
    const int FILM1_VISIBLE[][3]
        = { { 7, 174, 1 },     { 195, 395, 0 },   { 415, 429, 2 },   { 454, 669, 1 },   { 690, 815, 0 },   { 833, 916, 1 },
            { 938, 966, 0 },   { 985, 1068, 1 },  { 1092, 1335, 2 }, { 1353, 1672, 0 }, { 1691, 1802, 2 }, { 1826, 1943, 1 },
            { 1968, 2022, 2 }, { 2041, 2291, 1 }, { 2313, 2549, 0 }, { 2567, 2581, 2 }, { 2601, 2837, 0 }, { 2862, 2979, 1 },
            { 2999, 3117, 0 }, { 3141, 3224, 1 }, { 3246, 3697, 0 }, { 3715, 3923, 2 }, { 3946, 4874, 0 }, { 4895, 5041, 2 },
            { 5066, 5454, 1 }, { 5474, 5530, 0 }, { 5554, 5769, 1 }, { 5791, 5909, 0 }, { 5934, 6120, 1 }, { 6140, 6252, 2 },
            { 6274, 6586, 0 }, { 6607, 6717, 2 }, { 6738, 6766, 0 }, { 6791, 6840, 2 }, { 6862, 7139, 1 }, { 7164, 7274, 2 },
            { 7298, 7471, 0 }, { 7494, 7612, 1 }, { 7631, 7887, 0 }, { 7910, 7966, 1 } };

    const std::vector<double> FILM1 = { 664.63, 1434.61, 2218.68, 2948.68, 3754.65, 4628.75, 5450.75, 6348.8, 7078.8, 7958.82 };
    const std::vector<double> FILM2 = { 714.73, 1536.66, 2266.74, 3102.78, 3964.82, 4854.75, 5582.82, 6362.93, 7190.92, 8038.95 };
    const std::vector<double> FILM3 = { 746.05, 1542.2, 2368.14, 3222.2, 3992.21, 4854.25, 5714.26, 6564.28, 7374.4, 8244.39 };

    /// Boot clocks, ms since 2000-01-01 (18/12/2026 12:47:18.100, 15:47:52.693, 15:51:54.113)
    constexpr u64 BOOT1 = 850913238100;
    constexpr u64 BOOT2 = 850924072693;
    constexpr u64 BOOT3 = 850924314113;

    FieldInput6 labInput(const std::vector<double> &stretches, u64 centre, u64 half)
    {
        FieldInput6 input;
        input.spot = FieldSpot6::AmbretteLab;
        input.seedMin = centre - half;
        input.seedMax = centre + half;
        input.drawsMin = 2;
        input.drawsMax = 60;
        input.stretches = stretches;
        input.tolerance = 1.6;
        auto delay = FieldModel6::filmDelay(input.spot);
        input.delayMin = delay.first;
        input.delayMax = delay.second;
        return input;
    }

    std::set<u32> seeds(const std::vector<FieldResult6> &results)
    {
        std::set<u32> out;
        for (const auto &result : results)
        {
            out.insert(result.seed);
        }
        return out;
    }
}

void FieldSearcher6Test::labKnownWanderers_data()
{
    QTest::addColumn<std::vector<double>>("stretches");
    QTest::addColumn<u64>("boot");
    QTest::addColumn<u32>("draws");

    QTest::newRow("film 1") << FILM1 << BOOT1 << 10u;
    QTest::newRow("film 2") << FILM2 << BOOT2 << 7u;
    QTest::newRow("film 3") << FILM3 << BOOT3 << 7u;
}

void FieldSearcher6Test::labKnownWanderers()
{
    QFETCH(std::vector<double>, stretches);
    QFETCH(u64, boot);
    QFETCH(u32, draws);

    // Two seconds of clock around the truth: one seed is left, the true one
    FieldInput6 input = labInput(stretches, boot, 1000);
    input.wanderers = std::make_pair(A_START, B_START);
    FieldSearcher6 searcher(input);
    QVERIFY(searcher.startSearch(4));
    while (searcher.isSearching())
    {
        QTest::qWait(5);
    }
    auto results = searcher.getResults();
    QCOMPARE(seeds(results), std::set<u32> { static_cast<u32>(boot) });
    QCOMPARE(results.front().draws, draws);
    QCOMPARE(results.front().look, s16(0));

    // The next stretch is predicted from the first nine
    std::vector<double> nine(stretches.begin(), stretches.end() - 1);
    FieldInput6 shorter = labInput(nine, boot, 0);
    shorter.wanderers = input.wanderers;
    auto again = FieldSearcher6(shorter).searchAll();
    QVERIFY(!again.empty());
    QVERIFY(std::abs(static_cast<double>(again.front().next) - stretches.back()) <= 2.0);
}

void FieldSearcher6Test::labFindsWanderers()
{
    // Film 1, walkers unknown, B's place on the film: the four starts the research solver left, state c among them
    FieldInput6 input = labInput(FILM1, BOOT1, 2);
    input.drawsMin = 9;
    input.drawsMax = 11;
    input.lookMin = -2;
    input.lookMax = 2;
    for (const auto &run : FILM1_VISIBLE)
    {
        for (int f = run[0]; f <= run[1]; f += 7)
        {
            input.visible.emplace_back(f, static_cast<u8>(run[2]));
        }
    }
    FieldSearcher6 searcher(input);
    QVERIFY(searcher.startSearch(8));
    while (searcher.isSearching())
    {
        QTest::qWait(10);
    }
    auto results = searcher.getResults();
    QCOMPARE(seeds(results), std::set<u32> { static_cast<u32>(BOOT1) });
    bool foundC = false;
    for (const auto &result : results)
    {
        foundC |= result.a == A_START && result.b == B_START;
    }
    QVERIFY(foundC);
    QVERIFY(results.size() <= 4);
}

void FieldSearcher6Test::labRejectsWrongClock()
{
    // The 3DS showed 13/03/2011: that day's clock explains nothing (film1-RESULTS §3)
    constexpr u64 shown = 353335645625 - 7525; // 13/03/2011 12:47:18.100
    FieldInput6 input = labInput(FILM1, shown, 1000);
    input.wanderers = std::make_pair(A_START, B_START);
    QVERIFY(FieldSearcher6(input).searchAll().empty());
}

void FieldSearcher6Test::route8()
{
    FieldInput6 input;
    input.spot = FieldSpot6::Route8;
    input.seedMin = input.seedMax = 0x5eed1234;
    input.drawsMin = 300;
    input.drawsMax = 600;
    // fs2's draw frames, seen 5 frames later
    for (int f : { 729, 1617, 2435, 3193, 3915, 4805 })
    {
        input.stretches.push_back(f + 5);
    }
    input.tolerance = 3;
    auto delay = FieldModel6::filmDelay(input.spot);
    input.delayMin = delay.first;
    input.delayMax = delay.second;
    auto results = FieldSearcher6(input).searchAll();
    // The true state is among the few left, and it predicts fs2's seventh stretch
    auto truth = std::find_if(results.begin(), results.end(),
                              [](const FieldResult6 &result) { return result.draws == 412 && result.timer == 13 && result.look == 149; });
    QVERIFY(truth != results.end());
    QVERIFY(std::abs(static_cast<int>(truth->next) - (5631 + 5)) <= 3);
    std::set<u32> left;
    for (const auto &result : results)
    {
        left.insert(result.draws);
    }
    QVERIFY(left.size() <= 8);

    // Its seventh stretch leaves the true state's draw count alone
    input.stretches.push_back(5631 + 5);
    std::set<u32> draws;
    for (const auto &result : FieldSearcher6(input).searchAll())
    {
        draws.insert(result.draws);
    }
    QCOMPARE(draws, std::set<u32> { 412 });
}

void FieldSearcher6Test::route8AfterRead()
{
    // fs2.Field(0x0DDBA11, n0 530, timer 23, NPC 127 = 2 * range(O[529], 60) + 103, arm=9).run(6000).fires, seen 5 frames later
    FieldInput6 input;
    input.spot = FieldSpot6::Route8Read;
    input.seedMin = input.seedMax = 0x0ddba11;
    input.drawsMin = 400;
    input.drawsMax = 700;
    for (int f : { 697, 1443, 2269, 3093, 3951, 4845 })
    {
        input.stretches.push_back(f + 5);
    }
    input.tolerance = 3;
    auto delay = FieldModel6::filmDelay(input.spot);
    input.delayMin = delay.first;
    input.delayMax = delay.second;
    auto results = FieldSearcher6(input).searchAll();
    auto truth = std::find_if(results.begin(), results.end(),
                              [](const FieldResult6 &result) { return result.draws == 530 && result.timer == 23 && result.look == 127; });
    QVERIFY(truth != results.end());
    QVERIFY(std::abs(static_cast<int>(truth->next) - (5637 + 5)) <= 3);
}

void FieldSearcher6Test::route8FirstGrass()
{
    // 2DS film R8L1 (2026-12-18), first patch from Ambrette: one boot, TinyMT seed from the lab read, five waits on Route 8.
    // Stretch onsets in frames after the field image; each wait has exactly one index in 30-6000, and the stretch it didn't see is
    // predicted
    struct Wait
    {
        FieldSpot6 spot;
        std::vector<double> stretches;
        u32 draws;
        double next; // the following stretch on the film, or 0
    };
    const std::vector<Wait> waits = {
        { FieldSpot6::Route8FirstRead, { 704.93, 1581.09, 2427.10, 3243.08, 3967.07, 4783.18, 5675.19, 6449.16 }, 967, 7237.23 },
        { FieldSpot6::Route8FirstRead, { 646.86, 1390.92, 2112.94, 2853.04, 3577.06, 4317.13, 5073.06, 5881.04, 6687.18 }, 1260, 7489.20 },
        { FieldSpot6::Route8FirstRead, { 763.11, 1575.36, 2311.32, 3185.24, 3959.22, 4695.33, 5537.47, 6263.35, 7117.33 }, 1550, 7995.50 },
        { FieldSpot6::Route8First, { 722.35, 1486.26, 2270.33, 3038.33, 3776.30, 4520.36, 5326.38, 6126.41 }, 1800, 6872.46 },
        { FieldSpot6::Route8First, { 774.88, 1550.97, 2422.90, 3145.02 }, 2095, 0 },
    };
    for (const auto &wait : waits)
    {
        FieldInput6 input;
        input.spot = wait.spot;
        input.seedMin = input.seedMax = 532933911;
        input.drawsMin = 30;
        input.drawsMax = 6000;
        input.stretches = wait.stretches;
        auto delay = FieldModel6::filmDelay(input.spot);
        input.delayMin = delay.first;
        input.delayMax = delay.second;
        auto results = FieldSearcher6(input).searchAll();
        QVERIFY(!results.empty());
        std::set<u32> draws;
        bool nextSeen = wait.next == 0;
        for (const auto &result : results)
        {
            draws.insert(result.draws);
            QCOMPARE(result.timer, u8(0));
            nextSeen = nextSeen || std::abs(result.next - wait.next) <= 1.6;
        }
        QCOMPARE(draws, std::set<u32> { wait.draws });
        QVERIFY(nextSeen);

        // The ledge's model (with the timer) fits none of the long waits (4 stretches can fit by chance)
        if (wait.stretches.size() < 8)
        {
            continue;
        }
        input.spot = FieldModel6::afterRead(wait.spot) ? FieldSpot6::Route8Read : FieldSpot6::Route8;
        QVERIFY(FieldSearcher6(input).searchAll().empty());
    }
}

void FieldSearcher6Test::route8FirstGrassAfterMoves()
{
    // The same film's waits read with no template (the person's phase free, frame 0 = the first stretch's draw): 4 stretches single out
    // the first stretch's draw in a window of +-400 after 5 stretches (4 can leave a second index)
    const std::vector<std::pair<std::vector<double>, u32>> waits = {
        { { 646.86, 1390.92, 2112.94, 2853.04, 3577.06 }, 1269 },
        { { 763.11, 1575.36, 2311.32, 3185.24, 3959.22 }, 1561 },
        { { 722.35, 1486.26, 2270.33, 3038.33, 3776.30 }, 1809 },
    };
    for (const auto &[stretches, first] : waits)
    {
        FieldInput6 input;
        input.spot = FieldSpot6::Route8FirstFree;
        input.seedMin = input.seedMax = 532933911;
        input.drawsMin = first - 400;
        input.drawsMax = first + 400;
        input.stretches = stretches;
        std::set<u32> draws;
        for (const auto &result : FieldSearcher6(input).searchAll())
        {
            draws.insert(result.draws);
        }
        QCOMPARE(draws, std::set<u32> { first - 1 });
    }
}

void FieldSearcher6Test::wanderersText()
{
    std::string text = FieldModel6::wanderersText(A_START, B_START);
    QCOMPARE(text, std::string("A 1 3 0 8 B 1 0 0 53"));
    auto parsed = FieldModel6::parseWanderers(text);
    QVERIFY(parsed.has_value());
    QVERIFY(parsed->first == A_START && parsed->second == B_START);
    QVERIFY(!FieldModel6::parseWanderers("A 3 0 0 8 B 1 0 0 53").has_value()); // A has 3 tiles
    QVERIFY(!FieldModel6::parseWanderers("A 1 3 0 0 B 1 0 0 53").has_value()); // wait 1-64
    QVERIFY(!FieldModel6::parseWanderers("A 1 3 0 8").has_value());
}

void FieldSearcher6Test::invalid()
{
    FieldInput6 input = labInput({ 700 }, BOOT1, 10);
    QVERIFY(!FieldSearcher6(input).startSearch(1)); // one stretch can't be read
}
