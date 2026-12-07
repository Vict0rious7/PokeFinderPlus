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
 * Modified 2026-12-07 by Vict0rious7 for PokeFinderPlus (unofficial fork):
 * EV tests.
 */

#include "IVCheckerTest.hpp"
#include <Core/Enum/Game.hpp>
#include <Core/Parents/PersonalInfo.hpp>
#include <Core/Parents/PersonalLoader.hpp>
#include <Core/Util/EVTracker.hpp> // PokeFinderPlus
#include <Core/Util/IVChecker.hpp>
#include <QTest>
#include <Test/Data.hpp>
#include <Test/Enum.hpp>

using Stats = std::vector<std::array<u16, 6>>;
using Levels = std::vector<u8>;
using Results = std::array<std::vector<u8>, 6>;

void IVCheckerTest::calculateIVRange_data()
{
    QTest::addColumn<u16>("specie");
    QTest::addColumn<u8>("form");
    QTest::addColumn<Game>("version");
    QTest::addColumn<Stats>("stats");
    QTest::addColumn<Levels>("levels");
    QTest::addColumn<u8>("nature");
    QTest::addColumn<u8>("characteristic");
    QTest::addColumn<u8>("hiddenPower");
    QTest::addColumn<Results>("results");

    json data = readData("ivchecker", "calculateIVRange");
    for (const auto &d : data)
    {
        QTest::newRow(d["name"].get<std::string>().data())
            << d["specie"].get<u16>() << d["form"].get<u8>() << d["version"].get<Game>() << d["stats"].get<Stats>()
            << d["levels"].get<Levels>() << d["nature"].get<u8>() << d["characteristic"].get<u8>() << d["hiddenPower"].get<u8>()
            << d["results"].get<Results>();
    }
}

void IVCheckerTest::calculateIVRange()
{
    QFETCH(u16, specie);
    QFETCH(u8, form);
    QFETCH(Game, version);
    QFETCH(Stats, stats);
    QFETCH(Levels, levels);
    QFETCH(u8, nature);
    QFETCH(u8, characteristic);
    QFETCH(u8, hiddenPower);
    QFETCH(Results, results);

    const PersonalInfo *info = PersonalLoader::getPersonal(version, specie, form);
    auto range = IVChecker::calculateIVRange(info->getStats(), stats, levels, nature, characteristic, hiddenPower);

    QCOMPARE(range, results);
}

// PokeFinderPlus: EVs. Expected IV ranges are from an independent Python reference of the stat formula (integer nature maths).

using EVs = std::vector<EVRange>;

namespace
{
    EVRange exact(const std::array<u16, 6> &evs)
    {
        return EVRange { evs, evs };
    }

    EVEvent defeat(u16 specie, u16 count, EVItem item = EVItem::None, bool pokerus = false)
    {
        EVEvent event;
        event.type = EVEventType::Defeat;
        event.specie = specie;
        event.countMin = count;
        event.countMax = count;
        event.item = item;
        event.pokerus = pokerus;
        return event;
    }

    EVEvent boost(EVEventType type, u8 stat, u16 countMin, u16 countMax = 0)
    {
        EVEvent event;
        event.type = type;
        event.stat = stat;
        event.countMin = countMin;
        event.countMax = countMax == 0 ? countMin : countMax;
        return event;
    }

    std::array<u8, 6> baseStats(Game version, u16 specie)
    {
        return PersonalLoader::getPersonal(version, specie)->getStats();
    }
}

void IVCheckerTest::calculateIVRangeZeroEVs_data()
{
    calculateIVRange_data();
}

void IVCheckerTest::calculateIVRangeZeroEVs()
{
    QFETCH(u16, specie);
    QFETCH(u8, form);
    QFETCH(Game, version);
    QFETCH(Stats, stats);
    QFETCH(Levels, levels);
    QFETCH(u8, nature);
    QFETCH(u8, characteristic);
    QFETCH(u8, hiddenPower);
    QFETCH(Results, results);

    // The EV overload with no EVs, or explicit zeros, gives the base results
    const PersonalInfo *info = PersonalLoader::getPersonal(version, specie, form);
    QCOMPARE(IVChecker::calculateIVRange(info->getStats(), stats, levels, EVs(), nature, characteristic, hiddenPower), results);
    QCOMPARE(IVChecker::calculateIVRange(info->getStats(), stats, levels, EVs(stats.size()), nature, characteristic, hiddenPower), results);
}

void IVCheckerTest::evYield()
{
    using Yield = std::array<u8, 6>;
    QCOMPARE(PersonalLoader::getPersonal(Game::Gen6, 142)->getEVYield(), (Yield { 0, 0, 0, 0, 0, 2 })); // Aerodactyl
    QCOMPARE(PersonalLoader::getPersonal(Game::Gen3, 1)->getEVYield(), (Yield { 0, 0, 0, 1, 0, 0 })); // Bulbasaur
    QCOMPARE(PersonalLoader::getPersonal(Game::Platinum, 150)->getEVYield(), (Yield { 0, 0, 0, 3, 0, 0 })); // Mewtwo
    QCOMPARE(PersonalLoader::getPersonal(Game::BW2, 72)->getEVYield(), (Yield { 0, 0, 0, 0, 1, 0 })); // Tentacool
    QCOMPARE(PersonalLoader::getPersonal(Game::SwSh, 10)->getEVYield(), (Yield { 1, 0, 0, 0, 0, 0 })); // Caterpie
    QCOMPARE(PersonalLoader::getPersonal(Game::BDSP, 74)->getEVYield(), (Yield { 0, 0, 1, 0, 0, 0 })); // Geodude
}

void IVCheckerTest::defeatEVs()
{
    using Gain = std::array<u16, 6>;
    std::array<u8, 6> zubat = { 0, 0, 0, 0, 0, 1 };

    // Power item bonus is added, then doubled by Pokerus
    QCOMPARE(EVTracker::defeatEVs(Game::Platinum, zubat, EVItem::PowerAnklet, true), (Gain { 0, 0, 0, 0, 0, 10 }));
    QCOMPARE(EVTracker::defeatEVs(Game::Gen6, zubat, EVItem::PowerWeight, false), (Gain { 4, 0, 0, 0, 0, 1 }));
    QCOMPARE(EVTracker::defeatEVs(Game::SwSh, zubat, EVItem::PowerAnklet, true), (Gain { 0, 0, 0, 0, 0, 18 }));
    // Macho Brace and Pokerus: x4
    QCOMPARE(EVTracker::defeatEVs(Game::Gen3, { 1, 0, 0, 0, 0, 0 }, EVItem::MachoBrace, true), (Gain { 4, 0, 0, 0, 0, 0 }));
    // Held Exp. Share (Gen 3 to 5): the yield, doubled by Pokerus
    QCOMPARE(EVTracker::defeatEVs(Game::BW2, { 0, 0, 0, 0, 0, 2 }, EVItem::ExpShare, true), (Gain { 0, 0, 0, 0, 0, 4 }));
    // No power items in Gen 3
    QCOMPARE(EVTracker::defeatEVs(Game::Gen3, zubat, EVItem::PowerAnklet, false), (Gain { 0, 0, 0, 0, 0, 1 }));
}

void IVCheckerTest::evCaps()
{
    using EV = std::array<u16, 6>;
    auto apply = [](Game version, const std::vector<EVEvent> &events) { return EVTracker::apply(version, EVRange(), events).min; };

    // Per stat: 252 from Gen 6, 255 before
    QCOMPARE(apply(Game::XY, { boost(EVEventType::Points, 0, 300) }), (EV { 252, 0, 0, 0, 0, 0 }));
    QCOMPARE(apply(Game::BW2, { boost(EVEventType::Points, 0, 300) }), (EV { 255, 0, 0, 0, 0, 0 }));
    QCOMPARE(apply(Game::XY, { boost(EVEventType::Points, 5, 250), defeat(142, 3) }), (EV { 0, 0, 0, 0, 0, 252 }));
    // 510 in total
    QCOMPARE(apply(Game::XY, { boost(EVEventType::Points, 0, 252), boost(EVEventType::Points, 1, 252), boost(EVEventType::Points, 2, 10) }),
             (EV { 252, 252, 6, 0, 0, 0 }));
    QCOMPARE(apply(Game::Gen3, { boost(EVEventType::Points, 0, 255), boost(EVEventType::Points, 1, 254), defeat(142, 1) }),
             (EV { 255, 254, 0, 0, 0, 1 }));
    // Vitamins: not above 100 before Gen 8
    QCOMPARE(apply(Game::Platinum, { boost(EVEventType::Points, 5, 95), boost(EVEventType::Vitamin, 5, 2) }), (EV { 0, 0, 0, 0, 0, 100 }));
    QCOMPARE(apply(Game::Gen3, { boost(EVEventType::Vitamin, 1, 12) }), (EV { 0, 100, 0, 0, 0, 0 }));
    QCOMPARE(apply(Game::SwSh, { boost(EVEventType::Points, 3, 245), boost(EVEventType::Vitamin, 3, 1) }), (EV { 0, 0, 0, 252, 0, 0 }));
    // Wings: +1 up to the stat cap
    QCOMPARE(apply(Game::BW2, { boost(EVEventType::Points, 4, 250), boost(EVEventType::Wing, 4, 10) }), (EV { 0, 0, 0, 0, 255, 0 }));
    // Berries: Gen 4 drops to 100 above 110, otherwise -10
    QCOMPARE(apply(Game::Platinum, { boost(EVEventType::Points, 0, 115), boost(EVEventType::Berry, 0, 1) }), (EV { 100, 0, 0, 0, 0, 0 }));
    QCOMPARE(apply(Game::BW2, { boost(EVEventType::Points, 0, 115), boost(EVEventType::Berry, 0, 1) }), (EV { 105, 0, 0, 0, 0, 0 }));
    QCOMPARE(apply(Game::Gen3, { boost(EVEventType::Points, 0, 5), boost(EVEventType::Berry, 0, 1) }), (EV { 0, 0, 0, 0, 0, 0 }));
    // Reset Bag
    QCOMPARE(apply(Game::XY, { defeat(142, 10), boost(EVEventType::Reset, 0, 1), defeat(142, 1) }), (EV { 0, 0, 0, 0, 0, 2 }));
}

void IVCheckerTest::evRanges()
{
    using EV = std::array<u16, 6>;

    // 2 to 4 Aerodactyl
    EVEvent unsure = defeat(142, 2);
    unsure.countMax = 4;
    QCOMPARE(EVTracker::apply(Game::XY, EVRange(), { unsure }), (EVRange { EV { 0, 0, 0, 0, 0, 4 }, EV { 0, 0, 0, 0, 0, 8 } }));

    // 1 or 2 berries on 30 HP EVs
    QCOMPARE(EVTracker::apply(Game::XY, EVRange(), { boost(EVEventType::Points, 0, 30), boost(EVEventType::Berry, 0, 1, 2) }),
             (EVRange { EV { 10, 0, 0, 0, 0, 0 }, EV { 20, 0, 0, 0, 0, 0 } }));

    // Entries add up
    auto evs = EVTracker::track(Game::XY, { { }, { defeat(142, 1) }, { defeat(142, 2), boost(EVEventType::Points, 0, 12) } });
    QCOMPARE(evs, (EVs { EVRange(), exact({ 0, 0, 0, 0, 0, 2 }), exact({ 12, 0, 0, 0, 0, 6 }) }));
}

void IVCheckerTest::calculateIVRangeEVs()
{
    // Bulbapedia's stat example: Garchomp, level 78, Adamant, IVs 24/12/30/16/23/5, EVs 74/190/91/48/84/23
    auto garchomp = baseStats(Game::Platinum, 445);
    Stats garchompStats = { { 289, 278, 193, 135, 171, 171 } };
    QCOMPARE(IVChecker::calculateIVRange(garchomp, garchompStats, { 78 }, { exact({ 74, 190, 91, 48, 84, 23 }) }, 3, 255, 255),
             (Results { { { 24 }, { 11, 12 }, { 30 }, { 14, 15, 16 }, { 22, 23 }, { 4, 5 } } }));
    // Read as 0 EVs (the base calculator), most stats fit no IV
    QCOMPARE(IVChecker::calculateIVRange(garchomp, garchompStats, { 78 }, 3, 255, 255),
             (Results { { { }, { }, { }, { 26, 27, 28 }, { }, { 9, 10 } } }));

    // Aerodactyl (X / Y), level 20, Jolly, IVs 17/4/29/10/22/13: +4 EVs in every stat between entries, no level up
    auto aerodactyl = baseStats(Game::Gen6, 142);
    Stats aeroStats = { { 65, 47, 36, 27, 39, 64 }, { 65, 48, 37, 27, 39, 64 }, { 65, 48, 37, 27, 39, 66 }, { 66, 48, 37, 27, 40, 66 } };
    Levels aeroLevels = { 20, 20, 20, 20 };
    EVs aeroEVs
        = { exact({ 0, 0, 0, 0, 0, 0 }), exact({ 4, 4, 4, 4, 4, 4 }), exact({ 8, 8, 8, 8, 8, 8 }), exact({ 12, 12, 12, 12, 12, 12 }) };
    QCOMPARE(IVChecker::calculateIVRange(aerodactyl, aeroStats, aeroLevels, aeroEVs, 13, 255, 255),
             (Results { { { 17 }, { 4 }, { 29 }, { 5, 6, 7, 8, 9, 10, 11 }, { 22 }, { 13 } } }));

    // Same Aerodactyl after 2 to 4 Aerodactyl KOs (3 really): Speed EVs 4 to 8
    EVEvent unsure = defeat(142, 2);
    unsure.countMax = 4;
    auto unsureEVs = EVTracker::track(Game::XY, { { }, { unsure } });
    QCOMPARE(IVChecker::calculateIVRange(aerodactyl, { { 65, 47, 36, 27, 39, 64 }, { 65, 47, 36, 27, 39, 64 } }, { 20, 20 }, unsureEVs, 13,
                                         255, 255),
             (Results { { { 15, 16, 17, 18, 19 },
                          { 0, 1, 2, 3, 4 },
                          { 25, 26, 27, 28, 29 },
                          { 5, 6, 7, 8, 9, 10, 11, 12, 13, 14 },
                          { 20, 21, 22, 23, 24 },
                          { 10, 11, 12, 13 } } }));

    // Machop (Gen 3), Hardy, IVs 31/20/3/8/15/26: level 10, 5 Machop KOs with a Macho Brace, Rare Candy to 11, then 12
    auto machop = baseStats(Game::Gen3, 66);
    auto machopEVs = EVTracker::track(Game::Gen3, { { }, { defeat(66, 5, EVItem::MachoBrace) }, { } });
    QCOMPARE(machopEVs.back(), exact({ 0, 10, 0, 0, 0, 0 }));
    QCOMPARE(IVChecker::calculateIVRange(machop, { { 37, 23, 15, 12, 13, 14 }, { 39, 25, 16, 13, 14, 15 }, { 42, 26, 17, 14, 15, 16 } },
                                         { 10, 11, 12 }, machopEVs, 0, 255, 255),
             (Results { { { 30, 31 },
                          { 20, 21 },
                          { 0, 1, 2, 3, 4, 5, 6, 7, 8 },
                          { 5, 6, 7, 8, 9 },
                          { 14, 15, 16, 17, 18, 19 },
                          { 22, 23, 24, 25, 26, 27, 28, 29 } } }));
}

void IVCheckerTest::invalidEntry()
{
    auto aerodactyl = baseStats(Game::Gen6, 142);
    Stats stats = { { 65, 47, 36, 27, 39, 64 }, { 66, 48, 37, 27, 40, 64 } };

    // With the EVs from the notes, every entry fits
    QCOMPARE(IVChecker::invalidEntry(aerodactyl, stats, { 20, 20 }, { EVRange(), exact({ 12, 12, 12, 12, 12, 4 }) }, 13, 255), -1);
    // Missing the second entry's EVs (a KO not noted): it fits no IV
    QCOMPARE(IVChecker::invalidEntry(aerodactyl, stats, { 20, 20 }, { }, 13, 255), 1);
}

void IVCheckerTest::nextEVs()
{
    auto aerodactyl = baseStats(Game::Gen6, 142);
    auto ivs = IVChecker::calculateIVRange(aerodactyl, { { 65, 47, 36, 27, 39, 64 } }, { 20 }, 13, 255, 255);

    // At level 20, every 4 EVs can move a stat by 1
    QCOMPARE(IVChecker::nextEVs(aerodactyl, ivs, 20, 13, EVRange(), 252), (std::array<u16, 6> { 4, 4, 4, 4, 4, 4 }));
    // Known stats and inexact EVs give 0
    Results known = { { { 17 }, { 4 }, { 29 }, { 10 }, { 22 }, { 13 } } };
    QCOMPARE(IVChecker::nextEVs(aerodactyl, known, 20, 13, EVRange(), 252), (std::array<u16, 6> { }));
    QCOMPARE(IVChecker::nextEVs(aerodactyl, ivs, 20, 13, EVRange { { }, { 0, 0, 0, 0, 0, 8 } }, 252),
             (std::array<u16, 6> { 4, 4, 4, 4, 4, 0 }));
    // EVs not on a multiple of 4: what is left to the next one
    QCOMPARE(IVChecker::nextEVs(aerodactyl, ivs, 20, 13, exact({ 2, 0, 0, 0, 0, 0 }), 252)[0], 2);
}
