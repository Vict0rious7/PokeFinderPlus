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
 * PokeFinderPlus: new file, X/Y field TinyMT read from the player's idle stretches (Research/gen6-xy-rng
 * stretch-film-RESULTS, film1-RESULTS, tinymt-read-RESULTS §2 and §6). Ports the research solvers draw for draw:
 * ~/xy-ws/film/solve.c (Ambrette lab) and ~/xy-ws/loop/stretch.c (Route 8 grass).
 */

#ifndef FIELDSEARCHER6_HPP
#define FIELDSEARCHER6_HPP

#include <Core/Parents/Searchers/SearcherBase.hpp>
#include <memory>
#include <optional>
#include <vector>

/**
 * @brief Spots whose field draws are modelled
 */
enum class FieldSpot6 : u8
{
    AmbretteLab, ///< Fossil lab at the reviver: stretch, two wanderers, one person who looks around. After Continue
    Route8, ///< Route 8 tall grass: stretch, the grass's 16-frame timer, one person who looks around. After a battle (template B)
    Route8Read, ///< Same spot, after reading a Pokemon's summary from the X menu (stretch.c's template R: arm + 9, timer phase 23)
    Route8First, ///< Route 8, first tall grass from Ambrette: stretch and one person who looks around, no 16-frame timer. After a battle
    Route8FirstRead, ///< Same spot, after a summary read (arm + 9)
    Route8FirstFree ///< Same spot after any moves: no template; frame 0 = the first stretch's draw, the person's phase free
};

/**
 * @brief A walking person's state as stored in the save (lab spot)
 */
struct FieldWanderer6
{
    u8 tile; ///< Index in its area
    u8 direction; ///< 0-3
    bool moved; ///< Last move was a step
    u8 wait; ///< Frames to its first move after the arm: 2 * wait - 5 (1-64)

    bool operator==(const FieldWanderer6 &other) const = default;
};

/**
 * @brief One state that explains every stretch
 */
struct FieldResult6
{
    u32 seed; ///< TinyMT seed (the clock at boot in ms since 2000, mod 2^32)
    u32 draws; ///< Lab: draws before the look-around person's first draw. Route 8: index of the last draw before the arm (after moves:
               ///< before the first stretch)
    s16 look; ///< Lab: look-around person's start offset (frames). Route 8: its first event (frames after the map image; after moves: after
              ///< the first stretch's draw, negative = a pending turn that resumes then)
    u8 timer; ///< Route 8: first tick of the 16-frame timer (frames after the map image); 0 in the lab and where there is no timer
    FieldWanderer6 a; ///< Lab only
    FieldWanderer6 b; ///< Lab only
    float delay; ///< Observed stretch minus the model's draw, middle of the window that fits every stretch (frames)
    u32 next; ///< Next stretch, observed frame after the map image (model + delay)
};

/**
 * @brief Everything one read needs
 */
struct FieldInput6
{
    FieldSpot6 spot = FieldSpot6::AmbretteLab;
    std::shared_ptr<const std::vector<u32>> outputs; ///< Tools and tests: TinyMT outputs (outputs[0] = draw 1) used instead of the seeds'
    u64 seedMin = 0; ///< First TinyMT seed (u64 so a window can cross 2^32; read mod 2^32)
    u64 seedMax = 0; ///< Last TinyMT seed, inclusive
    u32 drawsMin = 2;
    u32 drawsMax = 60;
    std::vector<double> stretches; ///< Frames after the first map image at which each stretch is seen
    double tolerance = 1.6; ///< Error allowed on each stretch (frames)
    double delayMin = -2; ///< Lowest common delay, observed stretch minus the model's draw (frames)
    double delayMax = 18; ///< Highest common delay
    s8 lookMin = -4; ///< Lab: look-around offsets searched, step 2
    s8 lookMax = 4;
    std::optional<std::pair<FieldWanderer6, FieldWanderer6>> wanderers; ///< Lab: known start of both walkers; searched if empty
    std::vector<std::pair<u32, u8>> visible; ///< Lab: frames (after the map image, observed) where walker B's place is known
};

namespace FieldModel6
{
    /// Model frame of the idle timer's arm after the first map image, per spot
    int armFrame(FieldSpot6 spot);

    /// Whether the spot has the 16-frame timer (the ledge patch of Route 8 has it, the first patch from Ambrette doesn't)
    bool hasTimer(FieldSpot6 spot);

    /// Whether the field came back from a summary read (else from a battle); false in the lab
    bool afterRead(FieldSpot6 spot);

    /// Default delay window (observed minus draw) for a film read of the stretch onsets, per spot
    std::pair<double, double> filmDelay(FieldSpot6 spot);

    /// Area sizes of the lab walkers: A has 3 tiles in a column, B 2 x 2 (B is in view on half of them)
    constexpr u8 WANDERER_A_TILES = 3;
    constexpr u8 WANDERER_B_TILES = 4;

    /// Code of walker B's place as a film shows it: 0 out of view, 1 near, 2 one tile further; tile index -> code
    u8 visibilityCode(u8 tileB);

    /**
     * @brief Text form of two walkers, "A t d m w B t d m w"
     */
    std::string wanderersText(const FieldWanderer6 &a, const FieldWanderer6 &b);

    /**
     * @brief Parses wanderersText's form; nullopt if invalid
     */
    std::optional<std::pair<FieldWanderer6, FieldWanderer6>> parseWanderers(const std::string &text);
}

/**
 * @brief Finds the TinyMT states that explain a list of stretches at one spot
 */
class FieldSearcher6 : public SearcherBase<FieldResult6>
{
public:
    /**
     * @brief Construct a new FieldSearcher6 object
     */
    explicit FieldSearcher6(const FieldInput6 &input);

    /**
     * @brief Number of seeds in the window
     */
    u64 seedCount() const;

    /**
     * @brief Starts the search on \p threads threads
     *
     * @return false if the input can't be searched (fewer than 2 stretches, empty window)
     */
    bool startSearch(int threads);

    /**
     * @brief Runs the whole search on the calling thread and returns every result
     */
    std::vector<FieldResult6> searchAll();

private:
    FieldInput6 input;
    std::vector<u32> visiblePrefix[4]; ///< Lab: per code, samples before each observed frame

    void search();
    void searchSeed(u32 seed, std::vector<FieldResult6> &out) const;
    void searchLab(const u32 *outputs, u32 seed, std::vector<FieldResult6> &out) const;
    void searchRoute8(const u32 *outputs, u32 seed, std::vector<FieldResult6> &out) const;
    void searchFree(const u32 *outputs, u32 seed, std::vector<FieldResult6> &out) const;
    bool visibleAgrees(u8 code, int from, int to) const;
};

#endif // FIELDSEARCHER6_HPP
