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
 * PokeFinderPlus: new file. The 24 field scripts below were run by ~/xy-ws/loop/fs2.py (2026-12-18, random.Random(7)): seed,
 * draws, timer, NPC, the step then four turns, X open, X close, the aimed turn, then fs2's stretch draws, its encounter
 * (frame, horde, slot; frame -1 for none) and its final draw index after run(aimed turn + 40).
 */

#include "FieldAim6Test.hpp"
#include <Core/Gen6/Generators/FieldAim6.hpp>
#include <Core/Gen6/StretchTaps.hpp>
#include <Core/RNG/TinyMT.hpp>
#include <QTest>

namespace
{
    struct Script
    {
        u32 seed;
        u32 draws;
        int timer;
        int npc;
        std::vector<int> moves;
        int open;
        int close;
        int aim;
        std::vector<int> fires;
        int enc[3];
        u32 finalDraw;
    };

    const Script SCRIPTS[]
        = { { 0x52e6b438, 194, 19, 107, { 596, 686, 748, 827, 886 }, 1165, 1444, 1515, { }, { 893, 0, 8 }, 279 },
            { 0x1600a35a, 484, 19, 112, { 1285, 1346, 1429, 1488, 1551 }, 1685, 2341, 2412, { 699 }, { -1, 0, 0 }, 645 },
            { 0x93bd04cf, 639, 19, 107, { 1205, 1263, 1327, 1401, 1483 }, 1576, 2189, 2260, { 675 }, { -1, 0, 0 }, 795 },
            { 0x92276658, 355, 11, 121, { 1069, 1148, 1210, 1270, 1329 }, 1665, 1935, 2009, { 783 }, { -1, 0, 0 }, 510 },
            { 0xae2eb154, 584, 19, 175, { 2207, 2292, 2371, 2446, 2517 }, 2629, 2938, 3009, { 779, 1659 }, { 2453, 0, 8 }, 778 },
            { 0x930d6eaf, 347, 21, 182, { 2138, 2212, 2272, 2335, 2423 }, 2657, 2885, 2962, { 669, 1407 }, { -1, 0, 0 }, 580 },
            { 0x5790f82e, 195, 21, 202, { 460, 520, 596, 673, 751 }, 1075, 1643, 1718, { }, { -1, 0, 0 }, 309 },
            { 0xcc011cdd, 507, 9, 118, { 1405, 1491, 1551, 1610, 1685 }, 2036, 2687, 2763, { 687 }, { 1559, 0, 7 }, 634 },
            { 0xd269a9a5, 496, 15, 193, { 1721, 1778, 1863, 1941, 2007 }, 2339, 2518, 2592, { 691, 1499 }, { -1, 0, 0 }, 703 },
            { 0x0f17a300, 263, 15, 128, { 1314, 1395, 1476, 1563, 1624 }, 1729, 2248, 2322, { 705 }, { 1571, 0, 7 }, 392 },
            { 0x8ca81811, 324, 11, 205, { 1440, 1522, 1600, 1680, 1750 }, 1847, 1991, 2063, { 617, 1431 }, { -1, 0, 0 }, 492 },
            { 0x26bb7dbd, 277, 13, 98, { 2286, 2353, 2425, 2499, 2555 }, 2649, 3138, 3213, { 623, 1487 }, { 2507, 0, 2 }, 479 },
            { 0x5e8766ed, 664, 17, 127, { 2411, 2470, 2555, 2636, 2717 }, 2941, 3404, 3475, { 675, 1525, 2335 }, { 2725, 0, 6 }, 889 },
            { 0x7b45145c, 689, 19, 110, { 1080, 1140, 1209, 1293, 1359 }, 1435, 1843, 1918, { 637 }, { -1, 0, 0 }, 830 },
            { 0x0d75985d, 144, 7, 240, { 919, 1009, 1071, 1150, 1207 }, 1263, 1535, 1610, { 623 }, { 1157, 0, 1 }, 244 },
            { 0x6050914a, 192, 15, 183, { 1791, 1877, 1940, 2003, 2090 }, 2348, 2899, 2973, { 663, 1463 }, { -1, 0, 0 }, 400 },
            { 0x4fd58dbe, 127, 11, 121, { 1703, 1775, 1861, 1927, 2016 }, 2047, 2317, 2392, { 699, 1529 }, { 1935, 0, 8 }, 289 },
            { 0x5c9bcf35, 190, 7, 230, { 1520, 1581, 1653, 1742, 1821 }, 1926, 2350, 2427, { 617, 1463 }, { -1, 0, 0 }, 364 },
            { 0x3908f227, 585, 17, 257, { 1213, 1281, 1352, 1433, 1503 }, 1625, 2215, 2289, { 751 }, { 1511, 0, 2 }, 713 },
            { 0x5b06258e, 788, 7, 102, { 1444, 1530, 1602, 1670, 1748 }, 1996, 2413, 2486, { 615, 1379 }, { -1, 0, 0 }, 973 },
            { 0x149e259b, 265, 9, 153, { 2225, 2293, 2370, 2439, 2525 }, 2864, 3548, 3625, { 711, 1445 }, { -1, 0, 0 }, 518 },
            { 0x007d1034, 530, 17, 259, { 647, 710, 790, 858, 944 }, 1055, 1559, 1636, { 617 }, { 865, 0, 1 }, 608 },
            { 0xa2c68e45, 380, 9, 196, { 2197, 2278, 2339, 2405, 2471 }, 2556, 2644, 2716, { 645, 1523 }, { -1, 0, 0 }, 600 },
            { 0x973f7986, 516, 11, 251, { 2242, 2320, 2385, 2449, 2506 }, 2533, 2698, 2773, { 611, 1367, 2137 }, { -1, 0, 0 }, 733 } };

    /// The same with fs2.Field(..., arm=9), the field after a summary read (random.Random(11), timer 23)
    const Script AFTER_READ[]
        = { { 0x73cf256d, 613, 23, 214, { 1225, 1313, 1381, 1448, 1536 }, 1799, 2487, 2561, { 703 }, { 2569, 0, 5 }, 783 },
            { 0xcb008853, 230, 23, 119, { 1214, 1289, 1354, 1415, 1505 }, 1880, 1982, 2056, { 777 }, { 1423, 0, 2 }, 347 },
            { 0x986e86cb, 445, 23, 210, { 1639, 1705, 1761, 1850, 1910 }, 1960, 2056, 2130, { 653, 1445 }, { 1917, 0, 11 }, 606 },
            { 0x30b17d0b, 287, 23, 248, { 361, 446, 522, 606, 674 }, 959, 1258, 1332, { }, { -1, 0, 0 }, 387 },
            { 0xa3ea284d, 341, 23, 222, { 309, 370, 455, 528, 610 }, 912, 1057, 1131, { }, { -1, 0, 0 }, 437 },
            { 0xb53302fc, 300, 23, 175, { 1852, 1922, 2010, 2084, 2141 }, 2196, 2832, 2906, { 669, 1561 }, { -1, 0, 0 }, 501 } };

    std::shared_ptr<const std::vector<u32>> tiny(u32 seed, size_t count)
    {
        auto out = std::make_shared<std::vector<u32>>(count);
        TinyMT rng(seed);
        for (u32 &value : *out)
        {
            value = rng.next();
        }
        return out;
    }
}

void FieldAim6Test::simulatorMatchesFs2()
{
    int encounters = 0;
    for (const Script &s : SCRIPTS)
    {
        FieldSim6 field(tiny(s.seed, s.draws + 4000), s.draws, s.timer, s.npc);
        field.step(s.moves[0]);
        for (size_t i = 1; i < s.moves.size(); i++)
        {
            field.turn(s.moves[i]);
        }
        field.xmenu(s.open, s.close);
        field.turn(s.aim);
        field.run(s.aim + 40);
        QCOMPARE(field.stretches(), s.fires);
        QCOMPARE(field.drawIndex(), s.finalDraw);
        if (s.enc[0] < 0)
        {
            QVERIFY(!field.encounter().has_value());
        }
        else
        {
            QVERIFY(field.encounter().has_value());
            QCOMPARE(field.encounter()->frame, s.enc[0]);
            QCOMPARE(field.encounter()->horde, s.enc[1] != 0);
            QCOMPARE(int(field.encounter()->slot), s.enc[2]);
            encounters++;
        }
    }
    QVERIFY(encounters >= 5); // the scripts cover both cases
}

void FieldAim6Test::simulatorAfterRead()
{
    int encounters = 0;
    for (const Script &s : AFTER_READ)
    {
        FieldSim6 field(tiny(s.seed, s.draws + 4000), s.draws, s.timer, s.npc, 9);
        field.step(s.moves[0]);
        for (size_t i = 1; i < s.moves.size(); i++)
        {
            field.turn(s.moves[i]);
        }
        field.xmenu(s.open, s.close);
        field.turn(s.aim);
        field.run(s.aim + 40);
        QCOMPARE(field.stretches(), s.fires);
        QCOMPARE(field.drawIndex(), s.finalDraw);
        if (s.enc[0] < 0)
        {
            QVERIFY(!field.encounter().has_value());
        }
        else
        {
            QVERIFY(field.encounter().has_value());
            QCOMPARE(field.encounter()->frame, s.enc[0]);
            QCOMPARE(field.encounter()->horde, s.enc[1] != 0);
            QCOMPARE(int(field.encounter()->slot), s.enc[2]);
            encounters++;
        }
    }
    QVERIFY(encounters >= 2);
}

void FieldAim6Test::slotWeights()
{
    QCOMPARE(int(FieldAim6::slotOf(0)), 0);
    QCOMPARE(int(FieldAim6::slotOf(89)), 8);
    QCOMPARE(int(FieldAim6::slotOf(90)), 9);
    QCOMPARE(int(FieldAim6::slotOf(94)), 9);
    QCOMPARE(int(FieldAim6::slotOf(95)), 10);
    QCOMPARE(int(FieldAim6::slotOf(98)), 10);
    QCOMPARE(int(FieldAim6::slotOf(99)), 11);
}

void FieldAim6Test::planHitsItsTarget()
{
    // First script's field, read at the map image (timer frame 1000, delay 5: model frame 0 = timer 1000)
    const Script &s = SCRIPTS[0];
    FieldAimInput6 input;
    input.tinySeed = s.seed;
    input.draws = s.draws;
    input.variants = { { static_cast<u8>(s.timer), static_cast<s16>(s.npc) } };
    input.image = 1000;
    input.delay = 5;
    input.now = 1000 + 300;
    input.mtSeed = 0x12345678;
    input.offset = 1500;
    input.settings.tsv = 1234;
    input.settings.pidRolls = 1;
    input.targetSlots = { 7, 9 }; // Inkay
    input.frames = 200000;

    auto plan = FieldAim6::plan(input);
    QVERIFY(plan.has_value());
    QCOMPARE(plan->steps.size(), size_t(8)); // step, four turns, X, X, aimed turn
    QVERIFY(plan->rate >= 0.25);
    QVERIFY(plan->slot == 7 || plan->slot == 9);
    QVERIFY(FieldAim6::shinyAt(input.mtSeed, plan->advance, input.settings));
    const double aim = plan->steps.back().frame;
    QCOMPARE(static_cast<s64>(std::lround(aim)) + input.offset, static_cast<s64>(plan->advance));

    // The exact presses give the wanted slot on the aimed turn, and nothing before
    FieldSim6 field(tiny(s.seed, s.draws + 30000), s.draws, s.timer, s.npc);
    auto frame = [&](size_t i) { return static_cast<int>(std::lround(plan->steps[i].frame - 1000)); };
    field.step(frame(0));
    for (size_t i = 1; i < 5; i++)
    {
        field.turn(frame(i));
    }
    field.xmenu(frame(5), frame(6));
    field.turn(frame(7));
    field.run(frame(7) + 30);
    QVERIFY(field.encounter().has_value());
    QVERIFY(!field.encounter()->horde);
    QCOMPARE(field.encounter()->slot, plan->slot);
    QVERIFY(field.encounter()->frame >= frame(7));
}

void FieldAim6Test::noPlanWithoutVariants()
{
    FieldAimInput6 input;
    input.targetSlots = { 7 };
    QVERIFY(!FieldAim6::plan(input).has_value());
}

void FieldAim6Test::firstGrassSimulator()
{
    // ~/xy-ws/r8a/fsA.py (matched the emulator draw for draw on 20 runs at the first grass) on the 2DS film's TinyMT seed, after P4's
    // battle (draws 1800, person 121, arm 5): Right, Left, Right, Left, 3 bumps, Up held; final draw index or the encounter
    struct Case
    {
        int base;
        u32 draws;
        int frame; // encounter, or -1
        u8 slot;
    };
    const Case cases[]
        = { { 7000, 1943, -1, 0 }, { 7333, 1939, 8041, 5 }, { 7777, 1951, 8499, 0 }, { 8501, 1966, -1, 0 }, { 9222, 1951, 9469, 0 } };
    auto outputs = tiny(532933911, 6000);
    for (const auto &c : cases)
    {
        FieldSim6 field(outputs, 1800, -1, 121, 5);
        const int b = c.base;
        field.held(b, 12);
        field.held(b + 80, 40, 1);
        field.held(b + 160, 19);
        field.held(b + 240, 16, 1);
        for (int j = 0; j < 3; j++)
        {
            field.bump(b + 400 + 25 * j, 5);
        }
        field.held(b + 700, 30);
        field.run(b + 1000);
        QCOMPARE(field.encounter().has_value(), c.frame >= 0);
        if (c.frame < 0)
        {
            QCOMPARE(field.drawIndex(), c.draws);
        }
        if (c.frame >= 0)
        {
            QCOMPARE(field.encounter()->frame, c.frame);
            QVERIFY(!field.encounter()->horde);
            QCOMPARE(field.encounter()->slot, c.slot);
        }
    }
}

void FieldAim6Test::firstGrassPlan()
{
    // The film's wait after P4's battle (the read's six person variants), model frame 0 = timer frame 0
    FieldAimInput6 input;
    input.tinySeed = 532933911;
    input.draws = 1800;
    for (s16 npc : { 121, 123, 125, 127, 129, 131 })
    {
        input.variants.push_back({ 0, npc });
    }
    input.timer = false;
    input.image = 0;
    input.delay = 5;
    input.now = 7000;
    input.mtSeed = 0x12345678;
    input.offset = 1500;
    input.settings.tsv = 1234;
    input.settings.pidRolls = 1;
    input.targetSlots = { 7, 9 }; // Inkay
    input.frames = 150000;

    auto plan = FieldAim6::plan(input);
    QVERIFY(plan.has_value());
    QVERIFY(plan->slot == 7 || plan->slot == 9);
    QVERIFY(FieldAim6::shinyAt(input.mtSeed, plan->advance, input.settings));
    QCOMPARE(plan->steps.back().action, FieldAimStep6::Action::AimUp);
    QCOMPARE(static_cast<s64>(std::lround(plan->steps.back().frame)) + input.offset, static_cast<s64>(plan->advance));

    // Every person variant, presses up to 8 frames late, any hold and any bump timing in the window: mostly the wanted slot on the aim
    int replays = 0;
    int wanted = 0;
    auto outputs = tiny(input.tinySeed, 40000);
    for (const auto &v : input.variants)
    {
        for (int late : { 0, 4, 8 })
        {
            for (int hold : { 9, 19 })
            {
                FieldSim6 field(outputs, input.draws, -1, v.npc, 5);
                int aim = 0;
                for (const auto &step : plan->steps)
                {
                    const int f = static_cast<int>(std::lround(step.frame)) + late;
                    switch (step.action)
                    {
                    case FieldAimStep6::Action::Right:
                        field.held(f, hold);
                        break;
                    case FieldAimStep6::Action::Left:
                        field.held(f, 40 - hold, 1);
                        break;
                    case FieldAimStep6::Action::Bumps:
                    {
                        const int until = static_cast<int>(std::lround(step.until)) + late;
                        for (int j = 0; j < step.count; j++)
                        {
                            const int t = step.count == 1 ? f : f + (until - f) * j / (step.count - 1);
                            field.bump(std::max(t, f + 24 * j), 4);
                        }
                        break;
                    }
                    default:
                        aim = f;
                        field.held(f, 30);
                        break;
                    }
                }
                field.run(aim + 40);
                replays++;
                wanted += field.encounter() && field.encounter()->frame >= aim && field.encounter()->frame <= aim + 9
                    && (field.encounter()->slot == 7 || field.encounter()->slot == 9);
            }
        }
    }
    QVERIFY(plan->rate >= 0.5);
    QVERIFY(wanted >= replays / 2);
}

void FieldAim6Test::firstGrassAfterMoves()
{
    // After free moves: the read's state (draws before the first stretch, the person's phase), bumps and the aim only. One person
    // variant: several drift apart within a minute or two (a stretch meeting one of the person's moves), so a long wait needs more
    // stretches
    FieldAimInput6 input;
    input.tinySeed = 532933911;
    input.draws = 1808;
    input.afterMoves = true;
    input.timer = false;
    input.variants.push_back({ 0, 34 });
    input.image = 0;
    input.delay = 5;
    input.now = 900;
    input.mtSeed = 0x12345678;
    input.offset = 1500;
    input.settings.tsv = 1234;
    input.settings.pidRolls = 1;
    input.targetSlots = { 7, 9 };
    input.frames = 150000;

    auto plan = FieldAim6::plan(input);
    QVERIFY(plan.has_value());
    QVERIFY(plan->slot == 7 || plan->slot == 9);
    QVERIFY(FieldAim6::shinyAt(input.mtSeed, plan->advance, input.settings));
    for (const auto &step : plan->steps)
    {
        QVERIFY(step.action == FieldAimStep6::Action::Bumps || step.action == FieldAimStep6::Action::AimUp);
    }

    auto outputs = tiny(input.tinySeed, 40000);
    for (const auto &v : input.variants)
    {
        for (int late : { 0, 4, 8 })
        {
            for (int spread : { 0, 1 })
            {
                FieldSim6 field = FieldSim6::afterMoves(outputs, input.draws, v.npc);
                int aim = 0;
                for (const auto &step : plan->steps)
                {
                    const int f = static_cast<int>(std::lround(step.frame)) + late;
                    if (step.action == FieldAimStep6::Action::Bumps)
                    {
                        const int until = static_cast<int>(std::lround(step.until)) + late;
                        for (int j = 0; j < step.count; j++)
                        {
                            int t = spread == 0 ? f + 24 * j : until - 24 * (step.count - 1 - j);
                            field.bump(t, 6);
                        }
                    }
                    else
                    {
                        aim = f;
                        field.held(f, 30);
                    }
                }
                field.run(aim + 40);
                QVERIFY(field.encounter().has_value());
                QCOMPARE(field.encounter()->slot, plan->slot);
            }
        }
    }
}

void FieldAim6Test::stretchTapsLines()
{
    auto taps = StretchTaps::parseTaps("taps start=19:14:25.921 now=8000.5 frames=704.9,1581.1");
    QVERIFY(taps.has_value());
    QCOMPARE(taps->start, std::string("19:14:25.921"));
    QCOMPARE(taps->now, 8000.5);
    QCOMPARE(taps->frames.size(), size_t(2));
    QCOMPARE(taps->frames[1], 1581.1);
    auto none = StretchTaps::parseTaps("taps start=- now=0.0 frames=");
    QVERIFY(none.has_value() && none->start.empty() && none->frames.empty());
    QVERIFY(!StretchTaps::parseTaps("OK").has_value());
    QCOMPARE(StretchTaps::targetsLine({ 12349.4, 12441.6 }), std::string("targets frames=12349,12442"));
}

void FieldAim6Test::tapLagCalibration()
{
    // The after-moves plan of firstGrassAfterMoves with a tap lag of 15: the planned Pokemon fits lag 15 and a range around it;
    // "no battle" doesn't fit 15
    FieldAimInput6 input;
    input.tinySeed = 532933911;
    input.draws = 1808;
    input.afterMoves = true;
    input.timer = false;
    input.variants.push_back({ 0, 34 });
    input.image = 0;
    input.delay = 20;
    input.visibleLag = 15;
    input.now = 900;
    input.mtSeed = 0x12345678;
    input.offset = 1500;
    input.settings.tsv = 1234;
    input.settings.pidRolls = 1;
    input.targetSlots = { 7, 9 };
    input.frames = 150000;
    auto plan = FieldAim6::plan(input);
    QVERIFY(plan.has_value());

    FieldOutcome6 caught { FieldOutcome6::Kind::Single, { plan->slot } };
    auto fits = FieldAim6::consistentLags(input, *plan, caught, 0, 60);
    QVERIFY(std::find(fits.begin(), fits.end(), 15) != fits.end());
    for (int lag = 15 - input.lag; lag <= 15 + input.lag; lag++)
    {
        QVERIFY(std::find(fits.begin(), fits.end(), lag) != fits.end()); // the plan holds for tap lags within its margin
    }

    FieldOutcome6 nothing { FieldOutcome6::Kind::NoBattle, { } };
    auto none = FieldAim6::consistentLags(input, *plan, nothing, 0, 60);
    QVERIFY(std::find(none.begin(), none.end(), 15) == none.end());
}
