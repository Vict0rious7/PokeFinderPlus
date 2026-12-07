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
 * PokeFinderPlus: new file (Gen 6 eggs, ported from 3DSRNGTool by wwwwwwzx, MIT).
 */

#ifndef EGGSTATE6_HPP
#define EGGSTATE6_HPP

#include <Core/Parents/States/State.hpp>

/**
 * @brief X/Y egg state for one game-MT advance at the Day Care man.
 *
 * The egg seed set at this advance decides the next egg's traits (EC, IVs, ability, nature, gender, and with the
 * Shiny Charm or Masuda its PID). Without them, accepting takes the PID of the egg received now from the game MT:
 * then the PID and shininess are this egg's and the rest is the next egg's (3DSRNGTool's "main RNG egg" rows).
 */
class EggState6 : public GeneratorState
{
public:
    EggState6(u32 advances, u32 ec, u32 pid, bool hasPID, const std::array<u8, 6> &ivs, u8 ability, u8 gender, u8 nature, u8 shiny,
              const std::array<u8, 6> &inheritance, u64 seed, const PersonalInfo *info) :
        GeneratorState(advances, ec, pid, ivs, ability, gender, 1, nature, shiny, info),
        seed(seed),
        inheritance(inheritance),
        hasPID(hasPID)
    {
    }

    /// Whether the PID column has a value (none when rejecting without the Charm or Masuda)
    bool getHasPID() const
    {
        return hasPID;
    }

    /// Parent an IV comes from: 0 random, 1 parent A, 2 parent B
    u8 getInheritance(int index) const
    {
        return inheritance[index];
    }

    /// The egg seed this advance sets (low word = first MT output)
    u64 getSeed() const
    {
        return seed;
    }

private:
    u64 seed;
    std::array<u8, 6> inheritance;
    bool hasPID;
};

#endif // EGGSTATE6_HPP
