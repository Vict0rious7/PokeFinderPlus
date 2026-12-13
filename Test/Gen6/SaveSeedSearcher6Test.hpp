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
 * PokeFinderPlus: new file. Checks the X/Y "seed after a save" search on the emulator cycle of harness-RESULTS §7
 * (results of ~/xy-ws/leada/leada.c on the same windows).
 */

#ifndef SAVESEEDSEARCHER6TEST_HPP
#define SAVESEEDSEARCHER6TEST_HPP

#include <QObject>

class SaveSeedSearcher6Test : public QObject
{
    Q_OBJECT
private slots:
    void conversions();
    void search_data();
    void search();
    void secondPokemon();
    void invalid();
    void baseSeed_data();
    void baseSeed();
    void baseSeedWindow();
};

#endif // SAVESEEDSEARCHER6TEST_HPP
