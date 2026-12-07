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
 * PokeFinderPlus: new file (Gen 6 eggs, ported from 3DSRNGTool's Egg6 by wwwwwwzx, MIT).
 */

#include "EggGenerator6.hpp"
#include <Core/Enum/Method.hpp>
#include <Core/Gen6/States/EggState6.hpp>
#include <Core/Parents/PersonalInfo.hpp>
#include <Core/Parents/PersonalLoader.hpp>
#include <Core/RNG/MT.hpp>
#include <array>

namespace
{
    /**
     * @brief Plain MT19937 seeded with init_by_array, the egg MT (3DSRNGTool MersenneTwister.Reseed(uint[]))
     */
    class EggMT
    {
    public:
        EggMT(u32 lo, u32 hi)
        {
            mt[0] = 19650218;
            for (u32 i = 1; i < 624; i++)
            {
                mt[i] = 1812433253 * (mt[i - 1] ^ (mt[i - 1] >> 30)) + i;
            }

            const u32 key[2] = { lo, hi };
            u32 i = 1;
            u32 j = 0;
            for (u32 k = 624; k > 0; k--)
            {
                mt[i] = (mt[i] ^ ((mt[i - 1] ^ (mt[i - 1] >> 30)) * 1664525)) + key[j] + j;
                i++;
                j++;
                if (i >= 624)
                {
                    mt[0] = mt[623];
                    i = 1;
                }
                if (j >= 2)
                {
                    j = 0;
                }
            }
            for (u32 k = 623; k > 0; k--)
            {
                mt[i] = (mt[i] ^ ((mt[i - 1] ^ (mt[i - 1] >> 30)) * 1566083941)) - i;
                i++;
                if (i >= 624)
                {
                    mt[0] = mt[623];
                    i = 1;
                }
            }
            mt[0] = 0x80000000;
            index = 624;
        }

        u32 next()
        {
            if (index >= 624)
            {
                for (u32 k = 0; k < 624; k++)
                {
                    u32 y = (mt[k] & 0x80000000) | (mt[(k + 1) % 624] & 0x7fffffff);
                    mt[k] = mt[(k + 397) % 624] ^ (y >> 1) ^ ((y & 1) ? 0x9908b0df : 0);
                }
                index = 0;
            }
            u32 y = mt[index++];
            y ^= y >> 11;
            y ^= (y << 7) & 0x9d2c5680;
            y ^= (y << 15) & 0xefc60000;
            y ^= y >> 18;
            return y;
        }

        /// rand(n) = (next * n) >> 32
        u32 rand(u32 n)
        {
            return static_cast<u32>((static_cast<u64>(next()) * n) >> 32);
        }

        /// 3DSRNGTool's rand2: true (parent A / male) when next < 0x80000000
        bool rand2()
        {
            return next() < 0x80000000;
        }

    private:
        std::array<u32, 624> mt;
        u32 index;
    };

    bool isNidoType(u16 specie)
    {
        return specie == 29 || specie == 32 || specie == 313 || specie == 314;
    }
}

EggGenerator6::EggGenerator6(u32 initialAdvances, u32 maxAdvances, u32 offset, const Daycare &daycare, bool accept, const Profile6 &profile,
                             const StateFilter &filter) :
    EggGenerator(initialAdvances, maxAdvances, offset, Method::None, daycare, profile, filter),
    accept(accept),
    shinyCharm(profile.getShinyCharm())
{
}

bool EggGenerator6::mainRNGEgg() const
{
    return accept && !shinyCharm && !daycare.getMasuda();
}

std::vector<EggState6> EggGenerator6::generate(u32 seed) const
{
    const u16 eggSpecie = daycare.getEggSpecie();
    const bool nido = isNidoType(eggSpecie);
    const PersonalInfo *base = PersonalLoader::getPersonal(profile.getVersion(), eggSpecie);
    const PersonalInfo *male = base;
    const PersonalInfo *female = base;
    if (eggSpecie == 29 || eggSpecie == 32)
    {
        male = PersonalLoader::getPersonal(profile.getVersion(), 32);
        female = PersonalLoader::getPersonal(profile.getVersion(), 29);
    }
    else if (eggSpecie == 313 || eggSpecie == 314)
    {
        male = PersonalLoader::getPersonal(profile.getVersion(), 313);
        female = PersonalLoader::getPersonal(profile.getVersion(), 314);
    }
    const u8 ratio = base->getGender();

    const u16 tsv = profile.getTSV();
    const u8 trv = profile.getTRV();
    const bool main = mainRNGEgg();
    const u8 pidRolls = (daycare.getMasuda() ? 6 : 0) + (shinyCharm ? 2 : 0);

    // Items: 1 Everstone, 2-7 Power items (stat = item - 2), 8 Destiny Knot
    auto power = [this](u8 parent) -> int {
        u8 item = daycare.getParentItem(parent);
        return item >= 2 && item <= 7 ? item - 2 : -1;
    };
    const int powerA = power(0);
    const int powerB = power(1);
    const bool knot = daycare.getParentItem(0) == 8 || daycare.getParentItem(1) == 8;
    const u8 inheritCount = knot ? 5 : 3;
    const u8 everstones = daycare.getEverstoneCount();

    // Ability from parent B, or parent A when B is the Ditto
    const u8 parentAbility = daycare.getParentAbility(daycare.getParentGender(1) == 3 ? 0 : 1);

    std::vector<u32> rands(maxAdvances + offset + 4);
    MT rng(seed, initialAdvances);
    for (u32 &rand : rands)
    {
        rand = rng.next();
    }

    std::vector<EggState6> states;
    for (u32 cnt = 0; cnt <= maxAdvances; cnt++)
    {
        size_t pointer = cnt + offset;
        u32 mainPID = main ? rands[++pointer] : 0;
        u32 lo = rands[++pointer];
        u32 hi = rands[++pointer];

        EggMT egg(lo, hi);

        u8 gender;
        const PersonalInfo *info = base;
        if (nido)
        {
            gender = egg.rand2() ? 0 : 1;
            info = gender == 0 ? male : female;
        }
        else if (ratio == 255)
        {
            gender = 2;
        }
        else if (ratio == 254)
        {
            gender = 1;
        }
        else if (ratio == 0)
        {
            gender = 0;
        }
        else
        {
            gender = egg.rand(252) + 1 < ratio ? 1 : 0;
        }

        u8 nature = egg.rand(25);
        if (everstones == 2)
        {
            nature = daycare.getParentNature(egg.rand2() ? 0 : 1);
        }
        else if (everstones == 1)
        {
            nature = daycare.getParentNature(daycare.getParentItem(0) == 1 ? 0 : 1);
        }

        u32 abilityRand = egg.rand(100);
        u8 ability;
        if (parentAbility == 2)
        {
            ability = abilityRand < 20 ? 0 : abilityRand < 40 ? 1 : 2;
        }
        else if (parentAbility == 1)
        {
            ability = abilityRand < 20 ? 0 : 1;
        }
        else
        {
            ability = abilityRand < 80 ? 0 : 1;
        }

        std::array<u8, 6> inheritance {};
        u8 inherited = 0;
        if (powerA >= 0 && powerB >= 0)
        {
            if (egg.rand2())
            {
                inheritance[powerA] = 1;
            }
            else
            {
                inheritance[powerB] = 2;
            }
            inherited = 1;
        }
        else if (powerA >= 0)
        {
            inheritance[powerA] = 1;
            inherited = 1;
        }
        else if (powerB >= 0)
        {
            inheritance[powerB] = 2;
            inherited = 1;
        }
        for (; inherited < inheritCount; inherited++)
        {
            u32 stat;
            do
            {
                stat = egg.rand(6);
            } while (inheritance[stat] != 0);
            inheritance[stat] = egg.rand2() ? 1 : 2;
        }

        std::array<u8, 6> ivs;
        for (u8 i = 0; i < 6; i++)
        {
            ivs[i] = egg.next() >> 27;
            if (inheritance[i] != 0)
            {
                ivs[i] = daycare.getParentIV(inheritance[i] - 1, i);
            }
        }

        u32 ec = egg.next();

        u32 pid = 0;
        u8 shiny = 0;
        bool hasPID = main || pidRolls > 0;
        if (main)
        {
            pid = mainPID;
        }
        for (u8 roll = 0; !main && roll < pidRolls; roll++)
        {
            pid = egg.next();
            if ((((pid >> 16) ^ (pid & 0xffff)) >> 4) == tsv)
            {
                break;
            }
        }
        if (hasPID)
        {
            u32 xr = (pid >> 16) ^ (pid & 0xffff);
            if ((xr >> 4) == tsv)
            {
                shiny = (xr & 0xf) == trv ? 2 : 1;
            }
        }

        EggState6 state(initialAdvances + cnt, ec, pid, hasPID, ivs, ability, gender, nature, shiny, inheritance,
                        (static_cast<u64>(hi) << 32) | lo, info);
        if (filter.compare(static_cast<const State &>(state)))
        {
            states.emplace_back(state);
        }
    }

    return states;
}
