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
 * PokeFinderPlus: new file (Gen 6 eggs, ported from 3DSRNGTool's Egg6 by wwwwwwzx, MIT; order checked against the
 * game's code and the emulator, eggs-RESULTS §1–2).
 */

#ifndef EGGGENERATOR6_HPP
#define EGGGENERATOR6_HPP

#include <Core/Gen6/Profile6.hpp>
#include <Core/Parents/Filters/StateFilter.hpp>
#include <Core/Parents/Generators/EggGenerator.hpp>

class EggState6;

/**
 * @brief X/Y egg generator for the game-MT advance at which "Yes" (or "No") is answered to the Day Care man.
 *
 * Advance n, accepting without the Shiny Charm and Masuda: PID = MT output n + 1, next egg seed = outputs n + 2
 * (low) and n + 3 (high). Otherwise (Charm, Masuda, or declining): next egg seed = outputs n + 1 and n + 2, and the
 * PID (Charm/Masuda) is rolled on the egg MT of that seed. Every other trait comes from the egg MT,
 * init_by_array({low, high}). Parent A = male (or the non-Ditto parent with a female Ditto partner), parent B = female
 * or Ditto, as EggSettings orders them. Items: 1 Everstone, 2-7 Power items (HP, Atk, Def, SpA, SpD, Spe), 8 Destiny Knot.
 */
class EggGenerator6 : public EggGenerator<Profile6, StateFilter>
{
public:
    /**
     * @param initialAdvances Initial number of advances
     * @param maxAdvances Maximum number of advances
     * @param offset Delay added to every advance
     * @param daycare Parents
     * @param accept Whether the egg is taken ("Yes"); "No" refreshes the seed only
     * @param profile Profile information (TSV, Shiny Charm)
     * @param filter State filter
     */
    EggGenerator6(u32 initialAdvances, u32 maxAdvances, u32 offset, const Daycare &daycare, bool accept, const Profile6 &profile,
                  const StateFilter &filter);

    /**
     * @brief Generates states
     *
     * @param seed Initial game MT seed
     *
     * @return Vector of computed states
     */
    std::vector<EggState6> generate(u32 seed) const;

    /**
     * @brief Whether the PID comes from the game MT at "Yes" (no Charm, no Masuda, accepting)
     */
    bool mainRNGEgg() const;

private:
    bool accept;
    bool shinyCharm;
};

#endif // EGGGENERATOR6_HPP
