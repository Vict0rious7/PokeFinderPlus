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
 * PokeFinderPlus: new file.
 */

#include "ClockTargetsTest.hpp"
#include <Core/Util/ClockTargets.hpp>
#include <Core/Util/DateTime.hpp>
#include <QTest>

using ClockTargets::Target;
using ClockTargets::timeOf;

void ClockTargetsTest::dates()
{
    // PokeTimerPlus counts the same days as Date, over the DS's whole range
    for (u32 day = 0; day <= Date(2000, 1, 1).daysTo(Date(2099, 12, 31)); day++)
    {
        Date date(Date(2000, 1, 1).getJD() + day);
        DateParts parts = date.getParts();
        QCOMPARE(ClockTargets::dayOf(parts.year, parts.month, parts.day), static_cast<std::int64_t>(day));
        QCOMPARE(ClockTargets::dateText(static_cast<std::int64_t>(day) * 86400 + 86399), date.toString());
    }
}

void ClockTargetsTest::line()
{
    // The same line and rows as PokeTimerPlus's ClockTargetsTest
    const std::vector<Target> targets {
        { timeOf(2026, 12, 31, 17, 54, 46), 1, 0, 0xC74, "A + Select + Right", "Maractus" },
        { timeOf(2026, 12, 31, 17, 53, 15), 12, 3, 0xC75, "None", "Mr. Mime" },
    };
    const std::string line = ClockTargets::line(targets);
    QCOMPARE(line,
             std::string("clock-targets rows=20261231175315,12,3,C75,None,Mr. Mime;"
                         "20261231175446,1,0,C74,A + Select + Right,Maractus"));
    const auto read = ClockTargets::parse(line);
    QVERIFY(read.has_value());
    QVERIFY(read->at(0) == targets[1]);
    QVERIFY(read->at(1) == targets[0]);
}
