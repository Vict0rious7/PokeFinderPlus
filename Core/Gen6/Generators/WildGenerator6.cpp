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

#include "WildGenerator6.hpp"
#include <Core/Enum/Method.hpp>
#include <Core/Gen6/States/State6.hpp>
#include <Core/RNG/MT.hpp>

WildGenerator6::WildGenerator6(u32 initialAdvances, u32 maxAdvances, u32 offset, const Wild6Settings &settings, u8 level,
                               const PersonalInfo *info, const Profile6 &profile, const StateFilter &filter) :
    Generator(initialAdvances, maxAdvances, offset, Method::None, profile, filter), info(info), settings(settings), level(level)
{
    this->settings.tsv = profile.getTSV();
    this->settings.trv = profile.getTRV();
}

std::vector<State6> WildGenerator6::generate(u32 seed) const
{
    // Worst case per advance: 60 builds + EC + 41 PID rolls + perfect-IV re-rolls + 6 IVs + ability, nature, gender
    const u32 window = WILD6_SKIP + 1 + 41 + 64 + 6 + 3;
    std::vector<u32> rands(maxAdvances + offset + window);
    MT rng(seed, initialAdvances);
    for (u32 &rand : rands)
    {
        rand = rng.next();
    }

    std::vector<State6> states;
    for (u32 cnt = 0; cnt <= maxAdvances; cnt++)
    {
        size_t pointer = cnt + offset + WILD6_SKIP;
        auto next = [&]() -> u32 {
            if (++pointer >= rands.size()) // Only reachable with many perfect-IV re-rolls
            {
                MT extra(seed, initialAdvances + static_cast<u32>(pointer));
                return extra.next();
            }
            return rands[pointer];
        };

        Wild6Pokemon pkm = Wild6Model::generate(next, settings);
        State6 state(initialAdvances + cnt, pkm.ec, pkm.pid, pkm.ivs, pkm.ability, pkm.gender, level, pkm.nature, pkm.shiny, pkm.sync,
                     info);
        if (filter.compare(state))
        {
            states.emplace_back(state);
        }
    }

    return states;
}
