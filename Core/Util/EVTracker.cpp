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
 * PokeFinderPlus: new file (2026-12-07, Vict0rious7).
 */

#include "EVTracker.hpp"
#include <Core/Enum/Game.hpp>
#include <Core/Parents/PersonalInfo.hpp>
#include <Core/Parents/PersonalLoader.hpp>
#include <algorithm>

namespace
{
    constexpr u16 totalCap = 510;

    // The games add a defeated Pokemon's EVs in this order: HP, Atk, Def, Spe, SpA, SpD (matters at the 510 cap)
    constexpr u8 gameOrder[6] = { 0, 1, 2, 5, 3, 4 };

    bool isGen(Game version, Game gen)
    {
        return (version & gen) != Game::None;
    }

    u16 powerBonus(Game version)
    {
        if (isGen(version, Game::Gen3))
        {
            return 0;
        }
        return isGen(version, Game::Gen4 | Game::Gen5 | Game::Gen6) ? 4 : 8;
    }

    u16 vitaminCap(Game version)
    {
        return isGen(version, Game::Gen8) ? EVTracker::statCap(version) : 100;
    }

    u16 sum(const std::array<u16, 6> &evs)
    {
        u16 total = 0;
        for (u16 ev : evs)
        {
            total += ev;
        }
        return total;
    }

    /**
     * @brief Raises \p ev by up to \p gain, without going over \p cap or over 510 in total (others = the other stats' EVs)
     */
    u16 raise(u16 ev, u16 gain, u16 cap, u16 others)
    {
        if (ev >= cap || others + ev >= totalCap)
        {
            return ev;
        }
        return std::min({ static_cast<u16>(ev + gain), cap, static_cast<u16>(totalCap - others) });
    }

    u16 lower(Game version, u16 ev)
    {
        if (isGen(version, Game::Gen4) && ev > 110)
        {
            return 100;
        }
        return ev > 10 ? ev - 10 : 0;
    }

    /**
     * @brief Adds one unit of an event (one Pokemon, one item) to both bounds.
     * The lower bound assumes the other stats at their highest (least room under 510), the upper bound at their lowest.
     */
    void raiseStep(EVRange &evs, const std::array<u16, 6> &gain, u16 cap, bool applyMin, bool applyMax)
    {
        for (u8 stat : gameOrder)
        {
            if (gain[stat] == 0)
            {
                continue;
            }

            u16 newMin = raise(evs.min[stat], gain[stat], cap, sum(evs.max) - evs.max[stat]);
            u16 newMax = raise(evs.max[stat], gain[stat], cap, sum(evs.min) - evs.min[stat]);
            if (applyMin)
            {
                evs.min[stat] = newMin;
            }
            if (applyMax)
            {
                evs.max[stat] = newMax;
            }
        }
    }
}

std::array<u16, 6> EVTracker::defeatEVs(Game version, const std::array<u8, 6> &yield, EVItem item, bool pokerus)
{
    std::array<u16, 6> evs;
    std::ranges::copy(yield, evs.begin());

    if (item >= EVItem::PowerWeight && item <= EVItem::PowerAnklet)
    {
        evs[static_cast<u8>(item) - static_cast<u8>(EVItem::PowerWeight)] += powerBonus(version);
    }

    for (u16 &ev : evs)
    {
        if (pokerus)
        {
            ev *= 2;
        }
        if (item == EVItem::MachoBrace)
        {
            ev *= 2;
        }
    }

    return evs;
}

EVRange EVTracker::apply(Game version, const EVRange &evs, const std::vector<EVEvent> &events)
{
    EVRange result = evs;
    u16 cap = statCap(version);

    for (const EVEvent &event : events)
    {
        u16 countMin = std::min(event.countMin, event.countMax);
        u16 countMax = std::max(event.countMin, event.countMax);

        std::array<u16, 6> gain = { };
        switch (event.type)
        {
        case EVEventType::Defeat:
        {
            const PersonalInfo *info = PersonalLoader::getPersonal(version, event.specie, event.form);
            gain = defeatEVs(version, info->getEVYield(), event.item, event.pokerus);
            for (u16 i = 0; i < countMax; i++)
            {
                raiseStep(result, gain, cap, i < countMin, true);
            }
            break;
        }
        case EVEventType::Vitamin:
        case EVEventType::Wing:
            gain[event.stat] = event.type == EVEventType::Vitamin ? 10 : 1;
            for (u16 i = 0; i < countMax; i++)
            {
                raiseStep(result, gain, event.type == EVEventType::Vitamin ? std::min(cap, vitaminCap(version)) : cap, i < countMin, true);
            }
            break;
        case EVEventType::Points:
            // One gain of countMin to countMax EVs
            gain[event.stat] = countMin;
            raiseStep(result, gain, cap, true, false);
            gain[event.stat] = countMax;
            raiseStep(result, gain, cap, false, true);
            break;
        case EVEventType::Berry:
            // More berries leave fewer EVs: the lower bound takes the highest count
            for (u16 i = 0; i < countMax; i++)
            {
                result.min[event.stat] = lower(version, result.min[event.stat]);
                if (i < countMin)
                {
                    result.max[event.stat] = lower(version, result.max[event.stat]);
                }
            }
            break;
        case EVEventType::Reset:
            result = EVRange();
            break;
        }
    }

    return result;
}

std::vector<EVRange> EVTracker::track(Game version, const std::vector<std::vector<EVEvent>> &entries)
{
    std::vector<EVRange> evs;
    evs.reserve(entries.size());

    EVRange current;
    for (const auto &events : entries)
    {
        current = apply(version, current, events);
        evs.emplace_back(current);
    }

    return evs;
}

u16 EVTracker::statCap(Game version)
{
    return isGen(version, Game::Gen3 | Game::Gen4 | Game::Gen5) ? 255 : 252;
}
