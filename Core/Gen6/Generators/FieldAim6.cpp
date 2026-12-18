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
 * PokeFinderPlus: new file, X/Y aim of a turn encounter (ports of ~/xy-ws/loop/fs2.py and player.py).
 */

#include "FieldAim6.hpp"
#include <Core/RNG/MT.hpp>
#include <Core/RNG/TinyMT.hpp>
#include <algorithm>
#include <cmath>
#include <random>

namespace
{
    constexpr int FIRST_STRETCH = 600; ///< Idle timer after an arm: 600 + 2 * range(90)
    constexpr int INTERVAL = 720; ///< After a stretch: 720 + 2 * range(90)
    constexpr int TURN_CHECK = 7; ///< Turn press to its encounter check (next frame on the 2-frame grid)
    constexpr int STEP_ARM = 5; ///< Step press to its idle re-arm; its check 10 frames later
    constexpr int STEP_CHECK = 10;
    constexpr int CLOSE_TICK = 9; ///< X menu closed: the timer's next tick
    constexpr int CLOSE_RESUME = 10; ///< X menu closed: the idle timer resumes
    constexpr int MAX_RATE = 13; ///< Encounter rate after the ramp (%); +3 per check from 1
    constexpr int CLOSE_TO_TURN = 74; ///< Frames between the second X and the aimed turn (fast-loop-RESULTS §6)
    constexpr int MOVE_GAP = 56; ///< Frames between two moves of the ramp
    constexpr int TRIALS = 40; ///< Simulated hand errors per candidate plan
    constexpr double HAND_SPREAD = 1.6; ///< Spread of one press (frames, Gaussian), plus a common shift of +-3
}

FieldSim6::FieldSim6(std::shared_ptr<const std::vector<u32>> outputs, u32 draws, int timer, int npc, int arm, u8 hordeRate) :
    outputs(std::move(outputs)), n(draws), f(arm - 1), tick(timer), npc(npc), parity(timer & 1), hordeRate(hordeRate)
{
    schedule(arm, Action::Arm);
}

int FieldSim6::range(u32 k)
{
    n++;
    u32 value = n - 1 < outputs->size() ? (*outputs)[n - 1] : 0;
    return static_cast<int>((static_cast<u64>(value) * k) >> 32);
}

void FieldSim6::schedule(int frame, Action action)
{
    pending.push_back({ frame, action });
}

void FieldSim6::turn(int press)
{
    int check = onGrid(press + TURN_CHECK);
    schedule(check - 2, Action::Arm);
    schedule(check, Action::Check);
}

void FieldSim6::step(int press)
{
    int arm = onGrid(press + STEP_ARM);
    schedule(arm, Action::Arm);
    schedule(arm + STEP_CHECK, Action::StepCheck);
}

void FieldSim6::xmenu(int open, int close)
{
    schedule(open, Action::Open);
    schedule(close, Action::Close);
    schedule(close + CLOSE_RESUME, Action::Resume);
}

void FieldSim6::check(bool stepCheck)
{
    if (stepCheck && !stepped)
    {
        stepped = true;
        safe = 1;
        rate = 1;
        return;
    }
    if (!stepped)
    {
        return;
    }
    if (safe)
    {
        safe--;
        return;
    }
    rate = std::min(MAX_RATE, rate + 3);
    int horde = range(100);
    range(100);
    int roll = range(100);
    if (roll < rate)
    {
        range(100);
        int slot = range(100);
        enc = Encounter { f, horde < hordeRate, FieldAim6::slotOf(static_cast<u32>(slot)) };
    }
}

void FieldSim6::perform(Action action)
{
    switch (action)
    {
    case Action::Arm:
        idle = f + FIRST_STRETCH + 2 * range(90);
        break;
    case Action::Check:
        check(false);
        break;
    case Action::StepCheck:
        check(true);
        break;
    case Action::Open:
        timerOn = false;
        idleOn = false;
        remaining = idle - f;
        break;
    case Action::Close:
        timerOn = true;
        tick = onGrid(f + CLOSE_TICK);
        break;
    case Action::Resume:
        idle = f + remaining;
        idleOn = true;
        break;
    }
}

FieldSim6 &FieldSim6::run(int frame)
{
    while (!enc)
    {
        int next = frame + 1;
        if (idleOn && idle >= 0)
        {
            next = std::min(next, idle);
        }
        if (timerOn)
        {
            next = std::min(next, tick);
        }
        if (npc >= 0)
        {
            next = std::min(next, npc);
        }
        if (lookPending >= 0)
        {
            next = std::min(next, lookPending);
        }
        for (const auto &item : pending)
        {
            next = std::min(next, item.frame);
        }
        if (next > frame)
        {
            break;
        }
        f = next;

        // Scheduled actions of this frame, in the order they were asked for
        std::vector<Action> now;
        for (auto it = pending.begin(); it != pending.end();)
        {
            if (it->frame == f)
            {
                now.push_back(it->action);
                it = pending.erase(it);
            }
            else
            {
                ++it;
            }
        }
        for (Action action : now)
        {
            perform(action);
        }

        if (idleOn && idle == f)
        {
            int r = range(90);
            fires.push_back(f);
            idle = f + INTERVAL + 2 * r;
        }
        if (timerOn && f == tick)
        {
            range(1);
            tick = f + 16;
        }
        if (f == npc)
        {
            int a = range(3);
            if (a == 0)
            {
                int b = range(3);
                lookPending = f + (b == 0 ? 20 : 12);
                npc = -1;
            }
            else
            {
                npc = f + 124 + 2 * range(60);
            }
        }
        if (f == lookPending)
        {
            npc = f + 124 + 2 * range(60);
            lookPending = -1;
        }
    }
    if (!enc)
    {
        f = std::max(f, frame);
    }
    return *this;
}

bool FieldSim6::inStretch(int frame) const
{
    return std::any_of(fires.begin(), fires.end(), [frame](int x) { return x - 8 <= frame && frame <= x + 125; });
}

bool FieldSim6::sameFuture(const FieldSim6 &other, int idleShift) const
{
    return n == other.n && npc == other.npc && lookPending == other.lookPending && std::abs((idle - idleShift) - other.idle) <= 2;
}

u8 FieldAim6::slotOf(u32 value)
{
    u32 total = 0;
    for (u8 i = 0; i < 12; i++)
    {
        total += SLOT_WEIGHTS[i];
        if (value < total)
        {
            return i;
        }
    }
    return 11;
}

bool FieldAim6::shinyAt(u32 mtSeed, u32 advance, const Wild6Settings &settings)
{
    MT mt(mtSeed, advance + WILD6_SKIP + 1);
    return Wild6Model::generate([&mt] { return mt.next(); }, settings).shiny != 0;
}

std::optional<FieldAimPlan6> FieldAim6::plan(const FieldAimInput6 &input)
{
    if (input.variants.empty() || input.targetSlots.empty())
    {
        return std::nullopt;
    }

    // Field draws: enough for the read's draws and ~20 minutes of field
    auto outputs = std::make_shared<std::vector<u32>>(input.draws + 30000);
    {
        TinyMT tiny(input.tinySeed);
        for (u32 &value : *outputs)
        {
            value = tiny.next();
        }
    }

    const double image = input.image + input.delay - input.visibleLag; // timer frame of model frame 0
    auto wanted = [&input](const std::optional<FieldSim6::Encounter> &enc) {
        return enc && !enc->horde && std::find(input.targetSlots.begin(), input.targetSlots.end(), enc->slot) != input.targetSlots.end();
    };
    auto sim = [&](const std::vector<std::pair<FieldAimStep6::Action, int>> &acts, int until, const FieldVariant6 &v) {
        FieldSim6 field(outputs, input.draws, v.timer, v.npc, input.arm);
        for (const auto &[action, frame] : acts)
        {
            if (action == FieldAimStep6::Action::Step)
            {
                field.step(frame);
            }
            else
            {
                field.turn(frame);
            }
        }
        field.run(until);
        return field;
    };

    // 1. The ramp: one step and four turns with no encounter, robust to +-4 frames and every timer variant
    std::vector<std::pair<FieldAimStep6::Action, int>> acts;
    int t = static_cast<int>(input.now - image) + 90;
    const FieldAimStep6::Action ramp[] = { FieldAimStep6::Action::Step, FieldAimStep6::Action::Turn, FieldAimStep6::Action::Turn,
                                           FieldAimStep6::Action::Turn, FieldAimStep6::Action::Turn };
    for (auto kind : ramp)
    {
        const int first = t;
        std::vector<FieldSim6> base;
        for (const auto &v : input.variants)
        {
            base.push_back(sim(acts, t - 9, v));
        }
        auto branch = [&](const FieldSim6 &from, int press, int until) {
            FieldSim6 field = from;
            if (kind == FieldAimStep6::Action::Step)
            {
                field.step(press);
            }
            else
            {
                field.turn(press);
            }
            field.run(until);
            return field;
        };
        bool placed = false;
        for (int guard = 0; guard < 4000 && !placed; guard++)
        {
            bool good = true;
            int stable = 0;
            for (const auto &from : base)
            {
                FieldSim6 ref = branch(from, t, t + 50);
                if (ref.encounter()
                    || std::any_of(ref.stretches().begin(), ref.stretches().end(), [t](int x) { return x - 6 <= t && t <= x + 125; }))
                {
                    good = false;
                    break;
                }
                bool same = true;
                for (int shift : { -4, 4, -2, 2 })
                {
                    FieldSim6 other = branch(from, t + shift, t + 50);
                    if (other.encounter())
                    {
                        good = false;
                        break;
                    }
                    same &= other.sameFuture(ref, shift);
                }
                if (!good)
                {
                    break;
                }
                stable += same;
            }
            const double need = t - first < 48 ? 1.0 : t - first < 120 ? 0.6 : 0.0;
            if (good && stable >= need * base.size())
            {
                acts.emplace_back(kind, t);
                t += MOVE_GAP;
                placed = true;
                continue;
            }
            t += 3;
            for (auto &field : base)
            {
                field.run(t - 9);
            }
        }
        if (!placed)
        {
            return std::nullopt; // no quiet frame for this move
        }
    }

    // 2. Shiny frames in order; for each, an X-menu pause that puts a wanted slot under the aimed turn
    std::vector<FieldSim6> after;
    for (const auto &v : input.variants)
    {
        after.push_back(sim(acts, t + 5, v));
    }

    auto rate = [&](int open, int close, int aim, u32 seed) {
        std::mt19937 rng(seed);
        std::uniform_int_distribution<int> common(-3, 3);
        std::normal_distribution<double> hand(0, HAND_SPREAD);
        int ok = 0;
        for (int z = 0; z < TRIALS; z++)
        {
            if ((z == 8 && ok < 5) || (z == 20 && ok < 14))
            {
                return 0.0;
            }
            const auto &v = input.variants[z % input.variants.size()];
            int shift = common(rng);
            auto error = [&] { return shift + static_cast<int>(std::lround(hand(rng))); };
            std::vector<std::pair<FieldAimStep6::Action, int>> moved;
            for (const auto &[kind, frame] : acts)
            {
                moved.emplace_back(kind, frame + error());
            }
            FieldSim6 field = sim(moved, t + 12, v);
            if (field.encounter())
            {
                continue;
            }
            int x = open + error();
            int c = close + error();
            int q = aim + error();
            field.xmenu(x, c);
            field.turn(q);
            field.run(q + 30);
            ok += wanted(field.encounter());
        }
        return static_cast<double>(ok) / TRIALS;
    };

    const double startPress = image + t + 250;
    const double endPress = input.now + input.frames;
    if (endPress <= startPress)
    {
        return std::nullopt;
    }
    const s64 firstAdvance = std::max<s64>(0, static_cast<s64>(std::ceil(startPress)) + input.offset);
    const s64 lastAdvance = static_cast<s64>(endPress) + input.offset;
    if (lastAdvance < firstAdvance)
    {
        return std::nullopt;
    }

    // MT outputs from the first advance's EC
    std::vector<u32> mt(static_cast<size_t>(lastAdvance - firstAdvance) + 200);
    {
        MT rng(input.mtSeed, static_cast<u32>(firstAdvance) + WILD6_SKIP + 1);
        for (u32 &value : mt)
        {
            value = rng.next();
        }
    }

    std::optional<FieldAimPlan6> best;
    u32 tried = 0;
    for (s64 advance = firstAdvance; advance <= lastAdvance; advance++)
    {
        size_t pointer = static_cast<size_t>(advance - firstAdvance);
        auto next = [&]() -> u32 { return pointer < mt.size() ? mt[pointer++] : 0; };
        if (Wild6Model::generate(next, input.settings).shiny == 0)
        {
            continue;
        }
        tried++;
        const double press = static_cast<double>(advance - input.offset);
        const int q = static_cast<int>(std::lround(press - image));
        const int c = q - CLOSE_TO_TURN;
        int candidates = 0;
        for (int phase = 3; phase < 16; phase += 4)
        {
            FieldSim6 advanceField = after.front();
            const int start = t + 10 + ((phase - (t + 10)) % 16 + 16) % 16;
            for (int x = start; x < q - 150; x += 16)
            {
                advanceField.run(x - 1);
                FieldSim6 field = advanceField;
                field.xmenu(x, c);
                field.turn(q);
                field.run(q + 14);
                if (!wanted(field.encounter()) || field.inStretch(x) || field.inStretch(q))
                {
                    continue;
                }
                candidates++;
                double r = rate(x, c, q, static_cast<u32>(advance));
                if (r > (best ? best->rate : 0.25))
                {
                    FieldAimPlan6 plan;
                    for (const auto &[kind, frame] : acts)
                    {
                        plan.steps.push_back({ kind, frame + image });
                    }
                    plan.steps.push_back({ FieldAimStep6::Action::OpenX, x + image });
                    plan.steps.push_back({ FieldAimStep6::Action::CloseX, c + image });
                    plan.steps.push_back({ FieldAimStep6::Action::AimTurn, q + image });
                    plan.advance = static_cast<u32>(advance);
                    plan.slot = field.encounter()->slot;
                    plan.rate = r;
                    best = plan;
                }
                if (r >= 0.95 || candidates >= 40)
                {
                    break;
                }
            }
            if ((best && best->rate >= 0.95) || candidates >= 40)
            {
                break;
            }
        }
        if (best && (best->rate >= 0.9 || (tried >= 3 && best->rate >= 0.7) || tried >= 6))
        {
            break;
        }
    }
    if (best)
    {
        best->shinyFrames = tried;
    }
    return best;
}
