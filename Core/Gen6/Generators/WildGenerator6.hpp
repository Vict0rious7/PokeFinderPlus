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
 * PokeFinderPlus: new file (Gen 6 support, ported from 3DSRNGTool by wwwwwwzx, MIT).
 */

#ifndef WILDGENERATOR6_HPP
#define WILDGENERATOR6_HPP

#include <Core/Gen6/Profile6.hpp>
#include <Core/Gen6/Wild6.hpp>
#include <Core/Parents/Filters/StateFilter.hpp>
#include <Core/Parents/Generators/Generator.hpp>

class PersonalInfo;
class State6;

/**
 * @brief X/Y single wild encounter generator: port of 3DSRNGTool's Wild6 ("Normal" search, no TinyMT timeline)
 *
 * Advance n: the wild Pokemon's EC is MT output n + 61 (+ offset), after the 60 outputs of the empty-party builds.
 * The species slot, the Synchronize check and the held item come from the TinyMT, so the player picks the species
 * and whether Synchronize passed.
 */
class WildGenerator6 : public Generator<Profile6, StateFilter>
{
public:
    /**
     * @param initialAdvances Initial number of advances
     * @param maxAdvances Maximum number of advances
     * @param offset Delay added to every advance (3DSRNGTool's "Consider Delay")
     * @param settings PID rolls, perfect IVs, hidden ability, Synchronize, gender ratio (TSV/TRV come from the profile)
     * @param level Level shown (and used for stats)
     * @param info Species information
     * @param profile Profile information
     * @param filter State filter
     */
    WildGenerator6(u32 initialAdvances, u32 maxAdvances, u32 offset, const Wild6Settings &settings, u8 level, const PersonalInfo *info,
                   const Profile6 &profile, const StateFilter &filter);

    /**
     * @brief Generates states
     *
     * @param seed Initial MT seed
     *
     * @return Vector of computed states
     */
    std::vector<State6> generate(u32 seed) const;

private:
    const PersonalInfo *info;
    Wild6Settings settings;
    u8 level;
};

#endif // WILDGENERATOR6_HPP
