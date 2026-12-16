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
 * PokeFinderPlus: new file. Gen 6 initial seed search from IVs: port of poke6-seed-finder (ukikagi, MIT) for the full
 * search and of Gen 6 GPU Tools' IV Search (Lincoln-LM, GPL-3.0) for the quick search near a base seed.
 */

#ifndef SEEDSEARCHER6_HPP
#define SEEDSEARCHER6_HPP

#include <Core/Parents/Searchers/SearcherBase.hpp>
#include <array>

class StaticTemplate6;

/**
 * @brief One initial seed found from IVs
 *
 * Frames follow poke6-seed-finder: frame f means the IVs are MT outputs 63 + f .. 68 + f
 * (60 + 1 + EC + PID before them).
 */
struct SeedTraits6 // PokeFinderPlus
{
    u8 nature = 255;
    u8 ability = 255; ///< Generator ability index (0 or 1)
    u8 gender = 255; ///< 0 male, 1 female, 2 genderless
    u8 characteristic = 255; ///< Translator's characteristic index: highest IV (ties from EC % 6) * 5 + that IV % 5

    /// True if every trait set in \p filter (255 = any) is the same here
    bool fits(const SeedTraits6 &filter) const
    {
        auto same = [](u8 value, u8 wanted) { return wanted == 255 || value == wanted; };
        return same(nature, filter.nature) && same(ability, filter.ability) && same(gender, filter.gender)
            && same(characteristic, filter.characteristic);
    }
};

struct SeedResult6
{
    u32 seed;
    u32 frame1;
    u32 frame2; ///< 0 in a quick search (one Pokemon)
    std::array<SeedTraits6, 2> traits { }; ///< From the Gen 6 Static generator when the search has a Pokemon, else 255
};

/**
 * @brief Settings of a full search: IV ranges, frame 2 as a window or as a gap after frame 1, trait filter
 */
struct FullSearch6
{
    std::array<u8, 6> min1 { };
    std::array<u8, 6> max1 { };
    std::pair<u32, u32> frame1 { };
    std::array<u8, 6> min2 { };
    std::array<u8, 6> max2 { };
    std::pair<u32, u32> frame2 { }; ///< Inclusive window, starting at least 6 frames after frame1's end (window mode)
    bool gap = false; ///< Frame 2 = frame 1 + gapFrames +- tolerance instead of the frame2 window
    u32 gapFrames = 0; ///< In MT outputs: timer frames + SeedSearcher6::FOSSIL_DRAWS - SeedSearcher6::revivalSceneLoss
    u32 tolerance = 0;
    const StaticTemplate6 *pokemon = nullptr; ///< Template for the traits and the filter below (nullptr: neither)
    std::array<SeedTraits6, 2> filter { }; ///< Traits each Pokemon must have (255 = any)
    std::pair<u32, u32> seedHigh { 0, 0x10000 }; ///< Range of the seed's upper 16 bits, right-open
};

/**
 * @brief Finds the Gen 6 initial MT seed from the IVs of Pokemon received right after boot (retailrng's fossil method)
 *
 * Full search: every 32-bit seed, two Pokemon with exact IVs, each within its frame range (poke6-seed-finder).
 * Quick search: seeds from a base seed onwards (the seed grows by 1 per millisecond of boot time), one Pokemon with an IV
 * range (Gen 6 GPU Tools' IV Search).
 */
class SeedSearcher6 : public SearcherBase<SeedResult6>
{
public:
    /// Largest frame accepted (poke6-seed-finder: 3000)
    static constexpr u32 MAX_FRAME = 6000; // PokeFinderPlus

    /// MT outputs one Gen 6 gift/fossil generation draws (Static generator, always-synced template): EC, PID, 6 IVs, ability,
    /// nature, gender. Two revivals T timer frames apart are T + FOSSIL_DRAWS frames apart here.
    static constexpr u32 FOSSIL_DRAWS = 11;

    /// Frames the revival scene loses against the timer: two revivals T timer frames apart with no menu between are
    /// T + FOSSIL_DRAWS - revivalSceneLoss frames apart. X / Y: 1195 to 1203 apart for 1200 (seven pairs, 2DS and 3DS XL, 2026-12-12 to
    /// 15), so 8 to 16. Omega Ruby / Alpha Sapphire: 5.5 +- 3 (one pair, from a video of a console).
    static constexpr u32 revivalSceneLoss(bool oras)
    {
        return oras ? 6 : 12;
    }

    /// PokeTimerPlus's Full Search profile, the same beeps for the four games: HOME A on the timer's start, the A that leaves the
    /// title screen on TITLE_BEEP, two revivals on BEEP1 and BEEP2. The title press makes the seed and starts the MT; Continue
    /// changes nothing (X 1.5 and Alpha Sapphire 1.4 in an emulator, 2026-12-16).
    static constexpr u32 TITLE_BEEP = 1000;
    static constexpr u32 BEEP1 = 2400;
    static constexpr u32 BEEP2 = 3600;

    /// Timer frames from the title press to frame 0 here: the loads before and after Continue, less the fossil's delay. Omega
    /// Ruby / Alpha Sapphire: 271 to 272 (three boots, video of a console). X / Y: about 92, from a console video (101) less the
    /// shorter load of the fossil lab (9), and 82 in the emulator.
    static constexpr u32 titleToFrame(bool oras)
    {
        return oras ? 272 : 92;
    }

    /// Seed Finder frame of a revival on PokeTimerPlus beep B: B - beepFrameOffset
    static constexpr u32 beepFrameOffset(bool oras)
    {
        return TITLE_BEEP + titleToFrame(oras);
    }

    /// Frames searched on each side of beep - beepFrameOffset
    static constexpr u32 BEEP_WINDOW = 50;

    /// Frame window of a revival on beep \p beep
    static constexpr std::pair<u32, u32> beepFrames(u32 beep, bool oras)
    {
        u32 offset = beepFrameOffset(oras);
        u32 center = beep > offset ? beep - offset : 0;
        return { center > BEEP_WINDOW ? center - BEEP_WINDOW : 0, center + BEEP_WINDOW };
    }

    /// Static window advance (with the template's delay as its Offset) of the Pokemon whose IVs are at seed finder frame \p frame
    static u32 staticAdvance(const StaticTemplate6 &pokemon, u32 frame);

    /**
     * @brief PokeTimerPlus frame to revive the Pokemon of Static advance \p target on, after the revival read at Static advance
     * \p read on timer frame \p beep
     *
     * The MT runs one output per timer frame except the read revival's FOSSIL_DRAWS, and \p cost frames are lost between the two
     * revivals (scene + menu path; 2DS: 162 +- 2.5 with a buttons-only path).
     *
     * @return Timer frame, negative if \p target comes too early
     */
    static constexpr s64 timerTarget(u32 target, u32 read, u32 beep, u32 cost)
    {
        return static_cast<s64>(target) - read - FOSSIL_DRAWS + beep + cost;
    }

    SeedSearcher6() = default;

    /**
     * @brief Starts a full search over all 2^32 seeds
     *
     * @param threads Number of threads
     * @param ivs1 IVs of the first Pokemon (HP, Atk, Def, SpA, SpD, Spe)
     * @param frame1 Inclusive frame range of the first Pokemon
     * @param ivs2 IVs of the second Pokemon
     * @param frame2 Inclusive frame range of the second Pokemon, starting at least 6 frames after frame1's end
     * @param seedHigh Range of the seed's upper 16 bits to search, right-open (default: all)
     *
     * @return false if the ranges are invalid
     */
    bool startFullSearch(int threads, const std::array<u8, 6> &ivs1, std::pair<u32, u32> frame1, const std::array<u8, 6> &ivs2,
                         std::pair<u32, u32> frame2, std::pair<u32, u32> seedHigh = { 0, 0x10000 });

    /**
     * @brief Starts a full search with IV ranges, an optional frame gap and an optional trait filter
     *
     * Every pair of matching frames is a row (several per seed are possible with ranges).
     *
     * @param threads Number of threads
     * @param settings Search settings
     *
     * @return false if the settings are invalid
     */
    bool startFullSearch(int threads, const FullSearch6 &settings);

    /**
     * @brief Starts a quick search of \p count seeds from \p baseSeed
     *
     * @param threads Number of threads
     * @param baseSeed First seed (the base seed found with a full search)
     * @param count Number of seeds (GPU Tools: 0x4000000, i.e. ~18.6 h of boot time)
     * @param ivMin Minimum IVs of the Pokemon
     * @param ivMax Maximum IVs of the Pokemon
     * @param frame Inclusive frame range
     * @param pokemon Template for the traits of each row (nullptr: none)
     *
     * Every matching frame of a seed is a row (PokeFinderPlus; GPU Tools keeps the first).
     *
     * @return false if the range is invalid
     */
    bool startQuickSearch(int threads, u32 baseSeed, u32 count, const std::array<u8, 6> &ivMin, const std::array<u8, 6> &ivMax,
                          std::pair<u32, u32> frame, const StaticTemplate6 *pokemon = nullptr);

private:
    void fullSearch(FullSearch6 settings);

    void quickSearch(u32 baseSeed, u32 count, std::array<u8, 6> ivMin, std::array<u8, 6> ivMax, std::pair<u32, u32> frame,
                     const StaticTemplate6 *pokemon);
};

#endif // SEEDSEARCHER6_HPP
