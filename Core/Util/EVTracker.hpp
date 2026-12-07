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
 * PokeFinderPlus: new file (2026-12-07, Vict0rious7). EVs a Pokemon gained between two stat entries of the IV Calculator,
 * from what the player saw: Pokemon defeated (or caught, Gen 6+), held item, Pokerus, vitamins, wings, berries, Super Training.
 */

#ifndef EVTRACKER_HPP
#define EVTRACKER_HPP

#include <Core/Global.hpp>
#include <array>
#include <vector>

enum class Game : u32;

/**
 * @brief Item held by the Pokemon being trained when it gains EVs from a defeated Pokemon
 */
enum class EVItem : u8
{
    None,
    MachoBrace,
    PowerWeight, // HP
    PowerBracer, // Atk
    PowerBelt, // Def
    PowerLens, // SpA
    PowerBand, // SpD
    PowerAnklet, // Spe
    ExpShare // Gen 3 to 5: held Exp. Share (EVs without battling, no item bonus)
};

/**
 * @brief Kind of event between two stat entries
 */
enum class EVEventType : u8
{
    Defeat, // Pokemon defeated (or caught from Gen 6), count = number of Pokemon
    Vitamin, // +10, not above 100 (252 from Gen 8)
    Wing, // +1 (Gen 5+)
    Berry, // -10 (Gen 4: to 100 when above 110)
    Points, // +count EVs in one stat (Super Training, juices, Poke Jobs)
    Reset // All EVs to 0 (Reset Bag, Perilous Soup, Lady Clear)
};

/**
 * @brief One line of the player's notes
 */
struct EVEvent
{
    EVEventType type = EVEventType::Defeat;
    u16 specie = 0; // Defeat
    u8 form = 0; // Defeat
    u8 stat = 0; // Vitamin, Wing, Berry, Points: 0 to 5 (HP, Atk, Def, SpA, SpD, Spe)
    u16 countMin = 1; // Number of Pokemon / items / EVs, at least
    u16 countMax = 1; // At most (= countMin when the player knows it)
    EVItem item = EVItem::None; // Defeat
    bool pokerus = false; // Defeat
};

/**
 * @brief EVs a stat entry reflects, per stat (HP, Atk, Def, SpA, SpD, Spe), as a range when a count is not exact
 */
struct EVRange
{
    std::array<u16, 6> min = { };
    std::array<u16, 6> max = { };

    bool operator==(const EVRange &other) const = default;
};

namespace EVTracker
{
    /**
     * @brief EVs gained for one defeated Pokemon with the given yield
     *
     * @param version Game
     * @param yield EV yield of the defeated Pokemon (HP, Atk, Def, SpA, SpD, Spe)
     * @param item Held item
     * @param pokerus Whether the Pokemon gaining EVs has Pokerus
     *
     * @return EVs gained per stat
     */
    std::array<u16, 6> defeatEVs(Game version, const std::array<u8, 6> &yield, EVItem item, bool pokerus);

    /**
     * @brief Applies the events to \p evs, following the game's caps (per stat, total 510, vitamins)
     *
     * @param version Game
     * @param evs EVs before the events
     * @param events Events in the order they happened
     *
     * @return EVs after the events
     */
    EVRange apply(Game version, const EVRange &evs, const std::vector<EVEvent> &events);

    /**
     * @brief EVs of each stat entry, starting from 0 EVs (wild, egg or gift Pokemon)
     *
     * @param version Game
     * @param entries Events since the previous entry (or since the Pokemon was obtained, for the first one)
     *
     * @return EVs reflected by each entry
     */
    std::vector<EVRange> track(Game version, const std::vector<std::vector<EVEvent>> &entries);

    /**
     * @brief Highest EVs a stat can hold in \p version (255 in Gen 3 to 5, 252 from Gen 6)
     */
    u16 statCap(Game version);
}

#endif // EVTRACKER_HPP
