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
 * PokeFinderPlus: new file, X/Y aim of a turn encounter on the field TinyMT and the MT together (Route 8 grass after a
 * battle). Ports ~/xy-ws/loop/fs2.py (field) and the planning part of ~/xy-ws/loop/player.py (Research/gen6-xy-rng
 * fast-loop-RESULTS §1 and §6, tinymt-read-RESULTS §4). Emulator constants at card speed 3.87 unless marked.
 */

#ifndef FIELDAIM6_HPP
#define FIELDAIM6_HPP

#include <Core/Gen6/Wild6.hpp>
#include <memory>
#include <optional>
#include <vector>

/**
 * @brief The field after a battle, frame by frame: stretch, 16-frame timer, one person who looks around, and the player's
 * turns, steps and X menu. Frame 0 is the first map image.
 */
class FieldSim6
{
public:
    struct Encounter
    {
        int frame; ///< Frame of the check that started it
        bool horde;
        u8 slot;
    };

    /**
     * @param outputs TinyMT outputs, outputs[0] the first one (1-based index i is outputs[i - 1])
     * @param draws Index of the last draw before the idle arm
     * @param timer First tick of the 16-frame timer
     * @param npc First event of the person who looks around
     * @param arm Frame of the idle arm
     */
    FieldSim6(std::shared_ptr<const std::vector<u32>> outputs, u32 draws, int timer, int npc, int arm = 5, u8 hordeRate = 5);

    void turn(int press);
    void step(int press);
    void xmenu(int open, int close);

    /**
     * @brief Runs to frame \p frame, or to the frame of an encounter
     */
    FieldSim6 &run(int frame);

    const std::optional<Encounter> &encounter() const
    {
        return enc;
    }

    const std::vector<int> &stretches() const
    {
        return fires;
    }

    /**
     * @brief Whether a stretch animation covers \p frame (from 6 frames before its draw to 125 after)
     */
    bool inStretch(int frame) const;

    /**
     * @brief State that decides the future draws, for comparing two branches
     */
    bool sameFuture(const FieldSim6 &other, int idleShift) const;

    u32 drawIndex() const
    {
        return n;
    }

private:
    enum class Action : u8
    {
        Arm,
        Check,
        StepCheck,
        Open,
        Close,
        Resume
    };

    struct Scheduled
    {
        int frame;
        Action action;
    };

    std::shared_ptr<const std::vector<u32>> outputs;
    std::vector<Scheduled> pending;
    std::vector<int> fires;
    std::optional<Encounter> enc;
    u32 n;
    int f;
    int tick;
    int npc;
    int lookPending = -1;
    int idle = -1;
    int remaining = 0;
    int parity;
    int safe = 0;
    int rate = 1;
    u8 hordeRate;
    bool timerOn = true;
    bool idleOn = true;
    bool stepped = false;

    int range(u32 k);
    int onGrid(int frame) const
    {
        return (frame & 1) == parity ? frame : frame + 1;
    }
    void schedule(int frame, Action action);
    void perform(Action action);
    void check(bool stepCheck);
};

/**
 * @brief One timer variant left by the read: the timer's first tick and the look-around person's first event
 */
struct FieldVariant6
{
    u8 timer;
    s16 npc;
};

struct FieldAimInput6
{
    u32 tinySeed = 0;
    u32 draws = 0; ///< From the read (Route 8, after a battle)
    std::vector<FieldVariant6> variants; ///< Every timer variant the read left for this seed and draw count
    int arm = 5; ///< Frame of the idle arm after the first map image: 5 after a battle, 9 after a summary read
    double image = 0; ///< Timer frame of the first map image (the tap the stretches count from)
    double delay = 5; ///< The read's delay: stretch seen minus its draw (frames)
    double visibleLag = 5; ///< Frames from a stretch's draw to its first visible change (emulator, 7 of 7)
    double now = 0; ///< Timer frame now
    u32 mtSeed = 0;
    s64 offset = 0; ///< Wild advance of a turn pressed on timer frame f: f + offset
    Wild6Settings settings; ///< TSV, TRV, PID rolls
    std::vector<u8> targetSlots; ///< Wanted slots
    u32 frames = 36000; ///< Shiny frames looked at up to now + this many frames
};

struct FieldAimStep6
{
    enum class Action : u8
    {
        Step,
        Turn,
        OpenX,
        CloseX,
        AimTurn
    } action;
    double frame; ///< Timer frame of the press
};

struct FieldAimPlan6
{
    std::vector<FieldAimStep6> steps;
    u32 advance = 0; ///< Wild advance of the aimed turn
    u8 slot = 0;
    double rate = 0; ///< Share of simulated presses (hand errors) that give a wanted slot
    u32 shinyFrames = 0; ///< Shiny frames looked at
};

namespace FieldAim6
{
    /// Route 8 grass slots' weights (12 slots, %)
    constexpr u8 SLOT_WEIGHTS[12] = { 10, 10, 10, 10, 10, 10, 10, 10, 10, 5, 4, 1 };

    /// Slot of a range(100) draw
    u8 slotOf(u32 value);

    /**
     * @brief Plans step, four turns, X, X and the aimed turn for a shiny Pokemon of a wanted slot; nullopt if none fits
     */
    std::optional<FieldAimPlan6> plan(const FieldAimInput6 &input);

    /**
     * @brief Whether the wild Pokemon of \p advance (Wild6, delay 0) is shiny
     */
    bool shinyAt(u32 mtSeed, u32 advance, const Wild6Settings &settings);
}

#endif // FIELDAIM6_HPP
