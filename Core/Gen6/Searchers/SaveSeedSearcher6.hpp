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
 * PokeFinderPlus: new file. "Seed after a save" for X/Y: the next session's MT seed from the previous one and what the
 * player sees, without the save file (harness-RESULTS §7; the search of ~/xy-ws/leada/leada.c, generalised to Wild6's
 * order with PID rolls and perfect IVs). Base seed mode: the seed of a later boot of the same save from a base seed and the
 * 3DS clock (PART3-ROUTE8-PLAN §6.1, the "quick search from a wild" of ~/xy-ws/part3/g6wild.py).
 */

#ifndef SAVESEEDSEARCHER6_HPP
#define SAVESEEDSEARCHER6_HPP

#include <Core/Gen6/Wild6.hpp>
#include <Core/Parents/Searchers/SearcherBase.hpp>
#include <array>
#include <optional>
#include <vector>

/**
 * @brief Console numbers of the save → reboot cycle. Defaults: the emulator's (harness-RESULTS §7, measured 2026-12-07);
 * the 2DS values come from the test day (H1-H4).
 */
struct SaveSeedConstants6
{
    u32 pressToReseed = 85; ///< Frames from the title press to the reseed frame
    u32 loadNoDraw = 27; ///< Frames without an MT draw between the reseed and the field (Continue, load)
    u32 saveLatencyMin = 23; ///< Frames from A on "Yes" (save prompt) to the decision frame, lowest
    u32 saveLatencyMax = 24; ///< Same, highest
    u32 fleeNoDraw = 41; ///< Frames without a draw from a wild encounter to the field after fleeing
    u32 saveMenuNoDraw = 3; ///< Frames without a draw from X to the save decision
    u32 battleDraws = 792; ///< Fixed extra draws of one wild battle, fled or caught
    u32 tinyToReseedMs = 17726; ///< Time variable minus the TinyMT seed (ms), for the player's usual title press
    u32 launchToTinyMs = 409; ///< Clock at launch to the TinyMT seed (ms)
    double frameRate = 59.8261; ///< Frames per second
};

/**
 * @brief Converts what the player measures into the search windows
 */
namespace SaveSeedMath6
{
    /// MT outputs from an advance (Wild6 window, delay 0) to the Pokemon's EC, 1-based: 1 main-loop draw + 60 builds + 1
    constexpr u32 EC_OFFSET = 62;

    /**
     * @brief Frames in \p ms milliseconds, rounded
     */
    u32 frames(const SaveSeedConstants6 &constants, u64 ms);

    /**
     * @brief Advance (Wild6, delay 0) of the first wild Pokemon from the frames between the title press and the encounter
     */
    s64 encounterAdvance(const SaveSeedConstants6 &constants, u32 framesAfterPress);

    /**
     * @brief Advances between two wild Pokemon of one session, the first one fled, from the frames between the encounters
     */
    s64 secondDelta(const SaveSeedConstants6 &constants, u32 framesBetween);

    /**
     * @brief 1-based MT output of the previous session that the save stores (save_var), for a timed save: encounter at
     * \p advance, fled, then X → Save → A on "Yes" \p framesToSave frames after the encounter
     *
     * @return Lowest and highest output (the save latency's spread)
     */
    std::pair<s64, s64> timedSaveOutput(const SaveSeedConstants6 &constants, u32 advance, u32 framesToSave);

    /**
     * @brief Highest save output for an untimed save: \p seconds of play after the load and \p battles wild battles
     */
    u64 untimedSaveOutput(const SaveSeedConstants6 &constants, u32 seconds, u32 battles);

    /**
     * @brief Time variable from the TinyMT seed read from blinks
     */
    u32 timeFromTiny(const SaveSeedConstants6 &constants, u32 tinySeed);

    /**
     * @brief Time variable from the 3DS clock at launch, in ms since 2000-01-01 00:00 (wall clock)
     */
    u32 timeFromClock(const SaveSeedConstants6 &constants, u64 clockMs);

    /**
     * @brief Seed window of a later boot of the same save: base seed + (Start - base Start) + the clock window
     *
     * @param base Seed of the boot whose Start is \p baseStartMs
     * @param baseStartMs Start of that boot on the 3DS clock (ms, any origin shared with \p startMs)
     * @param startMs Start of this boot
     * @param clock Inclusive clock window around the prediction (ms)
     *
     * @return Lowest and highest seed (may wrap past 2^32)
     */
    std::pair<u32, u32> baseSeedWindow(u32 base, u64 baseStartMs, u64 startMs, std::pair<s32, s32> clock);
}

/**
 * @brief One wild Pokemon as the player saw it
 */
struct SaveSeedPokemon6
{
    std::array<u8, 6> ivMin { 0, 0, 0, 0, 0, 0 };
    std::array<u8, 6> ivMax { 31, 31, 31, 31, 31, 31 };
    u8 nature = 0;
    u8 ability = 255; ///< 0, 1, 2 (hidden), 255 unknown
    u8 gender = 255; ///< 0 male, 1 female, 2 genderless, 255 unknown
    Wild6Settings settings; ///< PID rolls, perfect IVs, hidden ability, gender ratio (no Synchronize)

    /**
     * @brief Bits of information the Pokemon carries (IV ranges, nature, ability, gender)
     */
    double bits() const;

    /**
     * @brief Whether a generated Pokemon looks like this one
     */
    bool matches(const Wild6Pokemon &pokemon) const;
};

/**
 * @brief One candidate: seed = output \p n of the previous seed + \p t
 */
struct SaveSeedResult6
{
    u32 seed;
    u32 n; ///< 1-based output of the previous seed (save_var); 0 in base seed mode
    u32 t; ///< Time variable (ms, mod 2^32); the seed in base seed mode
    u32 advance1; ///< First Pokemon's advance (Wild6, delay 0)
    u32 advance2; ///< Second Pokemon's advance, 0 without one
};

/**
 * @brief Searches seed = O_prev[n] + t over the n and t windows, checking the wild Pokemon at each advance of its window;
 * in base seed mode, seed = each value of one window
 */
class SaveSeedSearcher6 : public SearcherBase<SaveSeedResult6>
{
public:
    /**
     * @param previousSeed Seed of the session that saved
     * @param n Inclusive window of 1-based save outputs
     * @param t Inclusive window of the time variable (may wrap past 2^32)
     * @param advance Inclusive advance window of the first Pokemon (Wild6, delay 0)
     * @param first First Pokemon
     */
    SaveSeedSearcher6(u32 previousSeed, std::pair<u32, u32> n, std::pair<u32, u32> t, std::pair<u32, u32> advance,
                      const SaveSeedPokemon6 &first);

    /**
     * @brief Base seed mode: searches each seed of \p seeds (SaveSeedMath6::baseSeedWindow)
     *
     * @param seeds Inclusive seed window (may wrap past 2^32)
     * @param advance Inclusive advance window of the first Pokemon (Wild6, delay 0)
     * @param first First Pokemon
     */
    SaveSeedSearcher6(std::pair<u32, u32> seeds, std::pair<u32, u32> advance, const SaveSeedPokemon6 &first);

    /**
     * @brief Adds a second Pokemon, \p delta advances after the first (inclusive)
     */
    void setSecond(std::pair<u32, u32> delta, const SaveSeedPokemon6 &second);

    /**
     * @brief Number of seeds searched
     */
    u64 seedCount() const;

    /**
     * @brief Expected false matches: seeds × advances × 2^-bits, for each Pokemon
     */
    double expectedFalseMatches() const;

    /**
     * @brief Starts the search
     *
     * @return false if a window is invalid
     */
    bool startSearch(int threads);

private:
    std::pair<u32, u32> n;
    std::pair<u32, u32> t;
    std::pair<u32, u32> advance;
    std::pair<u32, u32> delta;
    SaveSeedPokemon6 first;
    std::optional<SaveSeedPokemon6> second;
    std::vector<u32> saveVariables;
    u32 previousSeed;
    bool base; ///< Base seed mode: one save variable 0, t = the seed
    u64 chunks; ///< Work units per save variable (the t window split for the threads)

    void search();
};

#endif // SAVESEEDSEARCHER6_HPP
