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
 * PokeFinderPlus: new file. Checks the X/Y "seed after a save" search on the emulator cycle of harness-RESULTS §7:
 * session k seed 0x93ED8030, save_var = its output #8196, session k+1 seed 0x30CFB202, time variable 3300260823.
 * Expected matches are leada.c's on the same windows (run 2026-12-07). Base seed mode: the emulator's Route 8 dry run,
 * seed 0x087915FB (Inkay at advance 1165, Bagon at 6802), against ~/xy-ws/part3/g6wild.py quick (run 2026-12-13).
 */

#include "SaveSeedSearcher6Test.hpp"
#include <Core/Enum/Game.hpp>
#include <Core/Gen6/Searchers/SaveSeedSearcher6.hpp>
#include <Core/Parents/PersonalInfo.hpp>
#include <Core/Parents/PersonalLoader.hpp>
#include <Core/Util/IVChecker.hpp>
#include <QTest>
#include <algorithm>
#include <thread>

namespace
{
    constexpr u32 PREVIOUS = 0x93ed8030;
    constexpr u32 SEED = 0x30cfb202;
    constexpr u32 TIME = 3300260823;

    /// Drifloon level 13, male, Careful, ability slot 1, stats 50/20/14/18/22/24 (EC = output #1230)
    SaveSeedPokemon6 firstDrifloon()
    {
        SaveSeedPokemon6 pokemon;
        pokemon.ivMin = { 28, 16, 2, 0, 28, 7 };
        pokemon.ivMax = { 31, 23, 8, 10, 31, 13 };
        pokemon.nature = 23;
        pokemon.ability = 0;
        pokemon.gender = 0;
        pokemon.settings.genderRatio = 127;
        return pokemon;
    }

    /// Drifloon level 14, female, Calm, ability slot 1, stats 52/18/17/22/20/26 (EC = output #3345)
    SaveSeedPokemon6 secondDrifloon()
    {
        SaveSeedPokemon6 pokemon;
        pokemon.ivMin = { 20, 8, 18, 2, 12, 10 };
        pokemon.ivMax = { 27, 21, 24, 8, 19, 17 };
        pokemon.nature = 20;
        pokemon.ability = 0;
        pokemon.gender = 1;
        pokemon.settings.genderRatio = 127;
        return pokemon;
    }

    /// A wild Pokemon from what the summary shows, IV ranges through IVChecker as the window does (single encounter, X)
    SaveSeedPokemon6 fromStats(u16 specie, u8 level, std::array<u16, 6> stats, u8 nature, u8 gender)
    {
        const PersonalInfo *info = PersonalLoader::getPersonal(Game::X, specie);
        auto ivs = IVChecker::calculateIVRange(info->getStats(), { stats }, { level }, nature, 255, 255);
        SaveSeedPokemon6 pokemon;
        for (int i = 0; i < 6; i++)
        {
            pokemon.ivMin[i] = ivs[i].front();
            pokemon.ivMax[i] = ivs[i].back();
        }
        pokemon.nature = nature;
        pokemon.gender = gender;
        pokemon.settings.genderRatio = info->getGender();
        return pokemon;
    }

    /// Expected rows of a base seed search: seed, first Pokemon's advance
    using Rows = std::vector<std::array<u32, 2>>;

    std::vector<SaveSeedResult6> run(SaveSeedSearcher6 &searcher)
    {
        QTest::qVerify(searcher.startSearch(std::max(1u, std::thread::hardware_concurrency())), "startSearch", "", __FILE__, __LINE__);
        while (searcher.isSearching())
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        auto results = searcher.getResults();
        std::sort(results.begin(), results.end(), [](const auto &a, const auto &b) { return a.n != b.n ? a.n < b.n : a.t < b.t; });
        return results;
    }
}

void SaveSeedSearcher6Test::conversions()
{
    SaveSeedConstants6 constants;

    // Session k+1 booted at 2026-12-01 02:53:20 on the 3DS clock: 849,408,800 s after 2000-01-01
    QCOMPARE(SaveSeedMath6::timeFromClock(constants, 849408800ull * 1000), TIME);
    QCOMPARE(SaveSeedMath6::timeFromTiny(constants, TIME - 17726), TIME);

    // Title press at frame 1001, encounter at frame 2281: EC output #1230 = advance 1168 + 62
    QCOMPARE(SaveSeedMath6::encounterAdvance(constants, 2281 - 1001), 1230 - static_cast<s64>(SaveSeedMath6::EC_OFFSET));

    // 1 frame a second at 59.8261 Hz
    QCOMPARE(SaveSeedMath6::frames(constants, 1000), 60u);
    QCOMPARE(SaveSeedMath6::frames(constants, 60000), 3590u);

    // Timed save: 1 output per frame except the 44 without a draw, + 792 + the save draw
    auto [low, high] = SaveSeedMath6::timedSaveOutput(constants, 1000, 500);
    QCOMPARE(low, 1000 + 500 + 1 - 44 + 793 + 23);
    QCOMPARE(high, low + 1);
}

void SaveSeedSearcher6Test::search_data()
{
    QTest::addColumn<u32>("nMin");
    QTest::addColumn<u32>("nMax");
    QTest::addColumn<u32>("tSpread");
    QTest::addColumn<int>("matches");

    // harness-RESULTS §7.2; leada.c's advance window 1200-1260 (EC outputs) = advances 1138-1198
    QTest::newRow("timed, blink") << 8166u << 8226u << 100u << 1;
    QTest::newRow("timed, no blink") << 8166u << 8226u << 1000u << 4;
    QTest::newRow("untimed, blink") << 1u << 12000u << 100u << 85;
}

void SaveSeedSearcher6Test::search()
{
    QFETCH(u32, nMin);
    QFETCH(u32, nMax);
    QFETCH(u32, tSpread);
    QFETCH(int, matches);

    SaveSeedSearcher6 searcher(PREVIOUS, { nMin, nMax }, { TIME - tSpread, TIME + tSpread }, { 1138, 1198 }, firstDrifloon());
    auto results = run(searcher);
    QCOMPARE(static_cast<int>(results.size()), matches);

    auto truth = std::find_if(results.begin(), results.end(), [](const auto &r) { return r.seed == SEED; });
    QVERIFY(truth != results.end());
    QCOMPARE(truth->n, 8196u);
    QCOMPARE(truth->t, TIME);
    QCOMPARE(truth->advance1, 1230u - SaveSeedMath6::EC_OFFSET);

    if (matches == 4)
    {
        // leada.c's three false matches (n, t, EC output)
        const std::array<std::array<u32, 3>, 4> expected
            = { { { 8172, 3300261418, 1227 }, { 8192, 3300261105, 1222 }, { 8196, TIME, 1230 }, { 8200, 3300259858, 1200 } } };
        for (size_t i = 0; i < expected.size(); i++)
        {
            QCOMPARE(results[i].n, expected[i][0]);
            QCOMPARE(results[i].t, expected[i][1]);
            QCOMPARE(results[i].advance1 + SaveSeedMath6::EC_OFFSET, expected[i][2]);
        }
    }

    // Expected false matches, seeds × advances × 2^-bits: the untimed no-blink case gave 966 for an estimate of ~960
    SaveSeedSearcher6 wide(PREVIOUS, { 1, 12000 }, { TIME - 1000, TIME + 1000 }, { 1138, 1198 }, firstDrifloon());
    QCOMPARE(wide.seedCount(), 12000ull * 2001);
    QVERIFY(wide.expectedFalseMatches() > 900 && wide.expectedFalseMatches() < 1000);
}

void SaveSeedSearcher6Test::secondPokemon()
{
    // Untimed save with the blink pin: 85 candidates for the first Drifloon, 1 with the second (EC +2115, window ±40)
    SaveSeedSearcher6 searcher(PREVIOUS, { 1, 12000 }, { TIME - 100, TIME + 100 }, { 1138, 1198 }, firstDrifloon());
    searcher.setSecond({ 2115 - 40, 2115 + 40 }, secondDrifloon());
    QVERIFY(searcher.expectedFalseMatches() < 0.1);

    auto results = run(searcher);
    QCOMPARE(results.size(), 1u);
    QCOMPARE(results[0].seed, SEED);
    QCOMPARE(results[0].n, 8196u);
    QCOMPARE(results[0].advance2 + SaveSeedMath6::EC_OFFSET, 3345u);
}

void SaveSeedSearcher6Test::invalid()
{
    SaveSeedPokemon6 bad = firstDrifloon();
    bad.ivMin[0] = 31;
    bad.ivMax[0] = 30;
    SaveSeedSearcher6 a(PREVIOUS, { 1, 10 }, { 0, 10 }, { 0, 10 }, bad);
    QVERIFY(!a.startSearch(1));

    SaveSeedSearcher6 b(PREVIOUS, { 0, 10 }, { 0, 10 }, { 0, 10 }, firstDrifloon());
    QVERIFY(!b.startSearch(1));

    SaveSeedSearcher6 c(PREVIOUS, { 10, 1 }, { 0, 10 }, { 0, 10 }, firstDrifloon());
    QVERIFY(!c.startSearch(1));
}

void SaveSeedSearcher6Test::baseSeed_data()
{
    QTest::addColumn<bool>("second");
    QTest::addColumn<Rows>("expected");

    // Inkay alone, advance 1165 ± 300: g6wild.py's three rows (seed, advance); with Bagon 5637 ± 300 after it, the truth
    QTest::newRow("Pokemon 1") << false << Rows { { 0x087915d8, 1009 }, { 0x087915fb, 1165 }, { 0x0879184a, 952 } };
    QTest::newRow("Pokemon 1 and 2") << true << Rows { { 0x087915fb, 1165 } };
}

void SaveSeedSearcher6Test::baseSeed()
{
    QFETCH(bool, second);
    QFETCH(Rows, expected);

    // Inkay level 14, male, Relaxed, 39/20/24/17/18/18; Bagon level 15, male, Bold, 39/27/27/17/17/21
    SaveSeedPokemon6 inkay = fromStats(686, 14, { 39, 20, 24, 17, 18, 18 }, 7, 0);
    SaveSeedPokemon6 bagon = fromStats(371, 15, { 39, 27, 27, 17, 17, 21 }, 5, 0);
    QCOMPARE(inkay.ivMin, (std::array<u8, 6> { 2, 0, 16, 12, 1, 18 }));
    QCOMPARE(inkay.ivMax, (std::array<u8, 6> { 8, 6, 22, 18, 7, 31 }));
    QCOMPARE(bagon.ivMin, (std::array<u8, 6> { 4, 17, 14, 0, 20, 7 }));
    QCOMPARE(bagon.ivMax, (std::array<u8, 6> { 9, 29, 19, 6, 26, 13 }));

    // A base 1.234 s earlier: seed = 0x08791129 + 1234 + w, w from -200 to +600 ms
    auto seeds = SaveSeedMath6::baseSeedWindow(0x08791129, 10000, 10000 + 1234, { -200, 600 });
    SaveSeedSearcher6 searcher(seeds, { 1165 - 300, 1165 + 300 }, inkay);
    if (second)
    {
        searcher.setSecond({ 5637 - 300, 5637 + 300 }, bagon);
    }
    QCOMPARE(searcher.seedCount(), 801ull);
    QVERIFY(searcher.expectedFalseMatches() < (second ? 0.01 : 3.0));

    auto results = run(searcher);
    QCOMPARE(results.size(), expected.size());
    for (size_t i = 0; i < expected.size(); i++)
    {
        QCOMPARE(results[i].seed, expected[i][0]);
        QCOMPARE(results[i].t, expected[i][0]);
        QCOMPARE(results[i].n, 0u);
        QCOMPARE(results[i].advance1, expected[i][1]);
        QCOMPARE(results[i].advance2, second ? 6802u : 0u);
    }
}

void SaveSeedSearcher6Test::baseSeedWindow()
{
    QCOMPARE(SaveSeedMath6::baseSeedWindow(0x08791129, 10000, 11234, { -200, 600 }), (std::pair<u32, u32> { 0x08791533, 0x08791853 }));
    // Start earlier than the base's (an earlier boot as the base) and a window past 2^32
    QCOMPARE(SaveSeedMath6::baseSeedWindow(0x08791129, 11234, 10000, { 0, 0 }), (std::pair<u32, u32> { 0x08790c57, 0x08790c57 }));
    QCOMPARE(SaveSeedMath6::baseSeedWindow(0xffffff00, 0, 1000, { -200, 600 }), (std::pair<u32, u32> { 0x00000220, 0x00000540 }));

    // A seed window past 2^32 is searched across the wrap
    SaveSeedSearcher6 wrap({ 0xfffffff0, 0x0000000f }, { 0, 10 }, firstDrifloon());
    QCOMPARE(wrap.seedCount(), 32ull);
    QVERIFY(wrap.startSearch(4));
}
