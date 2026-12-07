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
 * PokeFinderPlus: new file. One X/Y wild Pokemon from the game MT, ported from 3DSRNGTool's Wild6.Generate_Once
 * (wwwwwwzx, MIT); the order was measured in the emulator (harness-RESULTS §5.2).
 */

#ifndef WILD6_HPP
#define WILD6_HPP

#include <Core/Gen6/WildArea6.hpp>
#include <Core/Global.hpp>
#include <algorithm>
#include <array>

/// MT outputs between an advance and the wild Pokemon's EC: the 6 empty-party builds (3DSRNGTool's Advance(60))
constexpr u32 WILD6_SKIP = 60;

/**
 * @brief What decides one X/Y wild Pokemon besides the MT
 */
struct Wild6Settings
{
    u8 pidRolls = 1; ///< 1, +2 Shiny Charm, +4 Friend Safari, +2 per chained fish (max 20)
    u8 perfectIVs = 0; ///< 3 for the Undiscovered group, 2 in the Friend Safari
    bool hiddenAbility = false; ///< Friend Safari with the hidden ability possible: ability = rand(3)
    bool synced = false; ///< Synchronize passed (TinyMT, so assumed by the player)
    u8 syncNature = 255; ///< Synchronize nature, 255 for none
    u8 genderRatio = 255; ///< PersonalInfo gender ratio (0 male only, 254 female only, 255 genderless)
    u16 tsv = 0;
    u8 trv = 0;
};

/**
 * @brief The wild Pokemon one advance gives
 */
struct Wild6Pokemon
{
    u32 ec;
    u32 pid;
    std::array<u8, 6> ivs;
    u8 ability; ///< 0, 1, 2 (hidden)
    u8 nature;
    u8 gender; ///< 0 male, 1 female, 2 genderless
    u8 shiny; ///< 0 no, 1 star, 2 square
    bool sync;
};

namespace Wild6Model
{
    /// rand(n) as in 3DSRNGTool and the game: (u32 * n) >> 32
    inline u32 rand(u32 value, u32 n)
    {
        return static_cast<u32>((static_cast<u64>(value) * n) >> 32);
    }

    /**
     * @brief PID rolls of an X/Y single encounter (re-RESULTS §7e; 3DSRNGTool getWildSetting + Markslots)
     */
    inline u8 pidRolls(WildType6 type, bool shinyCharm, u8 chain)
    {
        u8 rolls = shinyCharm ? 3 : 1;
        if (type == WildType6::FriendSafari)
        {
            rolls += 4;
        }
        else if (type == WildType6::OldRod || type == WildType6::GoodRod || type == WildType6::SuperRod)
        {
            rolls += 2 * std::min<u8>(chain, 20);
        }
        return rolls;
    }

    /**
     * @brief Whether a species is in the Undiscovered egg group (3 perfect IVs in the wild in X/Y), species 1-721
     * (3DSRNGTool's ORAS personal table, egg group 1 = 15)
     */
    inline bool undiscovered(u16 specie)
    {
        constexpr u16 list[]
            = { 30,  31,  144, 145, 146, 150, 151, 172, 173, 174, 175, 201, 236, 238, 239, 240, 243, 244, 245, 249, 250, 251, 298, 360, 377,
                378, 379, 380, 381, 382, 383, 384, 385, 386, 406, 433, 438, 439, 440, 446, 447, 458, 480, 481, 482, 483, 484, 485, 486, 487,
                488, 491, 492, 493, 494, 638, 639, 640, 641, 642, 643, 644, 645, 646, 647, 648, 649, 716, 717, 718, 719, 720, 721 };
        return std::binary_search(std::begin(list), std::end(list), specie);
    }

    /**
     * @brief Builds the wild Pokemon from its EC onward (Generate_Once's order: EC, PID rolls, IVs, ability, nature, gender)
     *
     * @param next Returns the next MT output; the first call gives the EC
     */
    template <class Next>
    inline Wild6Pokemon generate(Next &&next, const Wild6Settings &settings)
    {
        Wild6Pokemon pkm;
        pkm.ec = next();

        pkm.shiny = 0;
        pkm.pid = 0;
        for (u8 i = settings.pidRolls; i > 0; i--)
        {
            pkm.pid = next();
            u32 xr = (pkm.pid >> 16) ^ (pkm.pid & 0xffff);
            if ((xr >> 4) == settings.tsv)
            {
                pkm.shiny = (xr & 0xf) == settings.trv ? 2 : 1;
                break;
            }
        }

        std::array<bool, 6> set {};
        pkm.ivs.fill(0);
        for (u8 i = settings.perfectIVs; i > 0;)
        {
            u32 index = rand(next(), 6);
            if (!set[index])
            {
                i--;
                set[index] = true;
                pkm.ivs[index] = 31;
            }
        }
        for (int i = 0; i < 6; i++)
        {
            if (!set[i])
            {
                pkm.ivs[i] = next() >> 27;
            }
        }

        pkm.ability = settings.hiddenAbility ? rand(next(), 3) : next() >> 31;

        pkm.sync = settings.synced;
        pkm.nature = settings.synced && settings.syncNature < 25 ? settings.syncNature : rand(next(), 25);

        switch (settings.genderRatio)
        {
        case 0:
            pkm.gender = 0;
            break;
        case 254:
            pkm.gender = 1;
            break;
        case 255:
            pkm.gender = 2;
            break;
        default:
            pkm.gender = rand(next(), 252) + 1 < settings.genderRatio ? 1 : 0;
            break;
        }
        return pkm;
    }
}

#endif // WILD6_HPP
