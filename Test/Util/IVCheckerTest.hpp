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
 * EV tests (EVTracker, IVChecker with EVs).
 */

#ifndef IVCHECKERTEST_HPP
#define IVCHECKERTEST_HPP

#include <QObject>

class IVCheckerTest : public QObject
{
    Q_OBJECT
private slots:
    void calculateIVRange_data();
    void calculateIVRange();

    // PokeFinderPlus: EVs
    void calculateIVRangeZeroEVs_data();
    void calculateIVRangeZeroEVs();
    void evYield();
    void defeatEVs();
    void evCaps();
    void evRanges();
    void calculateIVRangeEVs();
    void invalidEntry();
    void nextEVs();
};

#endif // IVCHECKERTEST_HPP
