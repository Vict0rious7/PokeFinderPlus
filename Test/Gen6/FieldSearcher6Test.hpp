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
 * PokeFinderPlus: new file. Checks the field TinyMT read on the three 2DS films of 2026-12-18
 * (Research/gen6-xy-rng/film1-RESULTS.md) and on a Route 8 vector from ~/xy-ws/loop/fs2.py.
 */

#ifndef FIELDSEARCHER6TEST_HPP
#define FIELDSEARCHER6TEST_HPP

#include <QObject>

class FieldSearcher6Test : public QObject
{
    Q_OBJECT
private slots:
    void labKnownWanderers_data();
    void labKnownWanderers();
    void labFindsWanderers();
    void labRejectsWrongClock();
    void route8();
    void route8AfterRead();
    void route8FirstGrass();
    void route8FirstGrassAfterMoves();
    void wanderersText();
    void invalid();
};

#endif // FIELDSEARCHER6TEST_HPP
