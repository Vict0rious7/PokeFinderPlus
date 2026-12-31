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
 * PokeFinderPlus: new file. Sends a Gen 5 searcher's results to PokeTimerPlus, which aims at them on the DS's clock
 * (Core/Util/ClockTargets.hpp, shared with PokeTimerPlus).
 */

#ifndef SENDTARGETS_HPP
#define SENDTARGETS_HPP

#include <Core/Global.hpp>
#include <Core/Util/ClockTargets.hpp>
#include <functional>

class DateTime;
class QAbstractProxyModel;
class TableView;
enum class Buttons : u16;

namespace SendTargets
{
    /**
     * @brief Makes a target from a searcher result
     *
     * @param dt Date/time
     * @param buttons Key presses
     * @param timer0 Timer0
     * @param advance Advances
     * @param ivAdvance IV advances
     * @param pokemon Pokemon name
     *
     * @return Target
     */
    ClockTargets::Target target(const DateTime &dt, Buttons buttons, u16 timer0, u32 advance, u32 ivAdvance, const std::string &pokemon);

    /**
     * @brief Adds "Send Selected / All to PokeTimerPlus" to the context menu of a searcher's table
     *
     * @param table Searcher table
     * @param proxy Sorted model shown by the table
     * @param target Makes the target of a row of the source model
     */
    void addActions(TableView *table, const QAbstractProxyModel *proxy, const std::function<ClockTargets::Target(int)> &target);
}

#endif // SENDTARGETS_HPP
