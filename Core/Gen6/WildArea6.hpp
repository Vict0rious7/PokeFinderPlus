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
 * PokeFinderPlus: new file. X/Y single wild encounter tables (read from the games' encounter archive a/0/1/2,
 * X and Y v1.5).
 */

#ifndef WILDAREA6_HPP
#define WILDAREA6_HPP

#include <Core/Global.hpp>
#include <array>

/**
 * @brief X/Y single encounter kinds. Each has its own slot weights; Friend Safari has no table (the friend's
 * three Pokemon are chosen by the player)
 */
enum class WildType6 : u8
{
    Grass,
    Cave,
    YellowFlowers,
    PurpleFlowers,
    RedFlowers,
    RoughTerrain,
    Surfing,
    RockSmash,
    OldRod,
    GoodRod,
    SuperRod,
    FriendSafari
};

constexpr u8 toInt(WildType6 type)
{
    return static_cast<u8>(type);
}

/**
 * @brief One slot of an X/Y table: the level is fixed (min = max in every X/Y table)
 */
struct WildSlot6
{
    u16 specie;
    u8 form;
    u8 level;
};

/**
 * @brief One X/Y table: a location and kind, with 12 (ground), 5 (surf, Rock Smash) or 3 (each rod) slots
 */
struct WildArea6
{
    const char *location;
    WildType6 type;
    u8 count;
    std::array<WildSlot6, 12> pokemon;

    /**
     * @brief Slot weight in percent, from the code (re-RESULTS §10a): ground 10 x 9, 5, 4, 1; surf and Rock Smash
     * 50, 30, 15, 4, 1; each rod 60, 35, 5
     */
    u8 getRate(u8 slot) const
    {
        constexpr u8 ground[12] = { 10, 10, 10, 10, 10, 10, 10, 10, 10, 5, 4, 1 };
        constexpr u8 water[5] = { 50, 30, 15, 4, 1 };
        constexpr u8 rod[3] = { 60, 35, 5 };
        return count == 12 ? ground[slot] : count == 5 ? water[slot] : rod[slot];
    }
};

#endif // WILDAREA6_HPP
