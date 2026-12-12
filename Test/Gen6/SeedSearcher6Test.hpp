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
 * PokeFinderPlus: new file. Checks the Gen 6 seed search from IVs on planted seeds (the IVs are read from the reference MT).
 */

#ifndef SEEDSEARCHER6TEST_HPP
#define SEEDSEARCHER6TEST_HPP

#include <QObject>

class SeedSearcher6Test : public QObject
{
    Q_OBJECT
private slots:
    void fullSearch_data();
    void fullSearch();
    void rangedSearch_data();
    void rangedSearch();
    void quickSearch();
    void characteristic();
    void timerTarget();
    void beeps();
    void longWindow();
    void invalid();
};

#endif // SEEDSEARCHER6TEST_HPP
