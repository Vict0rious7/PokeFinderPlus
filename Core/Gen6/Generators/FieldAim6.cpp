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
    constexpr int HELD_STEP = 14; ///< A held direction: one more check every 14 frames while it walks

    constexpr int MARGIN = 5; ///< Frames kept between a player's draw and the person's (the re-arm frame is 2 off at times)
    constexpr int MAX_BUMPS = 10;
    constexpr int BUMP_GAP = 24; ///< Frames between two bumps the plan counts on
    constexpr double MIN_RATE = 0.5; ///< First grass: least share of the variants and errors that give a wanted Pokemon
    constexpr int WINDOW = 1400; ///< Ramp, bumps and aim within this many frames (the plan holds for the earliest and latest releases)
}

FieldSim6::FieldSim6(std::shared_ptr<const std::vector<u32>> outputs, u32 draws, int timer, int npc, int arm, u8 hordeRate) :
    outputs(std::move(outputs)),
    n(draws),
    f(arm - 1),
    tick(timer),
    npc(npc),
    parity(timer >= 0 ? timer & 1 : arm & 1),
    hordeRate(hordeRate),
    timerOn(timer >= 0),
    hasTimer(timer >= 0)
{
    schedule(arm, Action::Arm);
}

FieldSim6 FieldSim6::afterMoves(std::shared_ptr<const std::vector<u32>> outputs, u32 draws, int npc, u8 hordeRate)
{
    FieldSim6 field(std::move(outputs), draws, -1, npc >= 0 ? npc : -1, 1, hordeRate);
    field.pending.clear();
    field.parity = 0; // stretch draws fall on the field's grid
    field.f = 0;
    field.idle = INTERVAL + 2 * field.range(90);
    field.lookPending = npc < 0 ? -npc : -1;
    field.stepped = true;
    field.safe = 0;
    field.rate = MAX_RATE;
    return field;
}

int FieldSim6::range(u32 k)
{
    n++;
    u32 value = n - 1 < outputs->size() ? (*outputs)[n - 1] : 0;
    return static_cast<int>((static_cast<u64>(value) * k) >> 32);
}

void FieldSim6::schedule(int frame, Action action, int order)
{
    pending.push_back({ frame, action, order });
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

int FieldSim6::held(int press, int hold, int maxSteps)
{
    // Measured at the first grass (emulator, 2026-12-18): check at the next grid frame after press + 7, first whenever held 6+;
    // a step for each 14 frames held past it (the first needs the press still held at the check); re-arm on release, after a
    // check of the same frame. The idle stops while the direction is held.
    const int check = onGrid(press + TURN_CHECK);
    schedule(press, Action::Stop);
    schedule(check, Action::Check);
    int steps = 0;
    while (steps < maxSteps)
    {
        int need = (check - press) + 16 * steps;
        if (hold < need)
        {
            break;
        }
        steps++;
        schedule(check + HELD_STEP * steps, Action::StepCheck);
    }
    schedule(onGrid(press + hold + 1), Action::Arm, 1);
    return steps;
}

void FieldSim6::bump(int press, int hold)
{
    schedule(press, Action::Stop);
    schedule(press + hold + 2, Action::Arm, 1);
}

std::vector<int> FieldSim6::personEvents(int until) const
{
    FieldSim6 copy = *this;
    copy.pending.clear();
    std::vector<int> events;
    for (;;)
    {
        int next = -1;
        if (copy.npc >= 0)
        {
            next = copy.npc;
        }
        if (copy.lookPending >= 0 && (next < 0 || copy.lookPending < next))
        {
            next = copy.lookPending;
        }
        if (next < 0 || next > until)
        {
            break;
        }
        copy.run(next);
        events.push_back(next);
    }
    return events;
}

bool FieldSim6::stretchDue(int from, int to) const
{
    return idleOn && idle >= from && idle <= to;
}

bool FieldSim6::sameState(const FieldSim6 &other) const
{
    return n == other.n && npc == other.npc && lookPending == other.lookPending && stepped == other.stepped && safe == other.safe
        && rate == other.rate && enc.has_value() == other.enc.has_value();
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
        timerOn = hasTimer;
        tick = onGrid(f + CLOSE_TICK);
        break;
    case Action::Resume:
        idle = f + remaining;
        idleOn = true;
        break;
    case Action::Stop:
        idle = -1;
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

        // Scheduled actions of this frame, by order, then in the order they were asked for
        std::vector<Scheduled> now;
        for (auto it = pending.begin(); it != pending.end();)
        {
            if (it->frame == f)
            {
                now.push_back(*it);
                it = pending.erase(it);
            }
            else
            {
                ++it;
            }
        }
        std::stable_sort(now.begin(), now.end(), [](const Scheduled &a, const Scheduled &b) { return a.order < b.order; });
        for (const auto &item : now)
        {
            perform(item.action);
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

namespace
{
    /// Shiny advances in order from the first press frame: calls tryAim(advance, press) until it returns a plan
    template <class Try>
    std::optional<FieldAimPlan6> scanShiny(const FieldAimInput6 &input, double startPress, Try tryAim)
    {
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
        std::vector<u32> mt(static_cast<size_t>(lastAdvance - firstAdvance) + 200);
        {
            MT rng(input.mtSeed, static_cast<u32>(firstAdvance) + WILD6_SKIP + 1);
            for (u32 &value : mt)
            {
                value = rng.next();
            }
        }
        u32 tried = 0;
        std::optional<FieldAimPlan6> best;
        for (s64 advance = firstAdvance; advance <= lastAdvance; advance++)
        {
            size_t pointer = static_cast<size_t>(advance - firstAdvance);
            auto next = [&]() -> u32 { return pointer < mt.size() ? mt[pointer++] : 0; };
            if (Wild6Model::generate(next, input.settings).shiny == 0)
            {
                continue;
            }
            tried++;
            auto plan = tryAim(static_cast<u32>(advance), static_cast<double>(advance - input.offset));
            if (plan && (!best || plan->rate > best->rate))
            {
                best = plan;
                best->shinyFrames = tried;
            }
            // As the ledge's planner: good enough now, or the best of a few shiny frames
            if (best && (best->rate >= 0.9 || (tried >= 3 && best->rate >= 0.75) || tried >= 8))
            {
                break;
            }
        }
        return best;
    }

    /// First grass from Ambrette, bottom-left tile (Route 8 has no 16-frame timer there; a wall on the left)
    std::optional<FieldAimPlan6> planFirstGrass(const FieldAimInput6 &input, const std::shared_ptr<std::vector<u32>> &outputs, double image)
    {
        auto wanted = [&input](const std::optional<FieldSim6::Encounter> &enc) {
            return enc && !enc->horde
                && std::find(input.targetSlots.begin(), input.targetSlots.end(), enc->slot) != input.targetSlots.end();
        };
        auto quiet = [](const FieldSim6 &field, int from, int to) {
            for (int e : field.personEvents(to + MARGIN))
            {
                if (e >= from - MARGIN)
                {
                    return false;
                }
            }
            return true;
        };
        // Presses may land up to LAG frames early or late on the field: the tap lag's error (the read is on taps), plus the press
        const int LAG = std::max(4, input.lag);
        const std::vector<int> errors { -LAG, -LAG / 2, 0, LAG / 2, LAG };

        std::vector<FieldSim6> states;
        for (const auto &v : input.variants)
        {
            states.emplace_back(outputs, input.draws, -1, v.npc, input.arm);
        }

        // Everything happens in the last WINDOW frames before the aimed press: no stretch can fire in between (a stretch comes 600+
        // frames after a re-arm), so the releases' spread can't reorder the draws. Before that the player stands still.
        const int now = static_cast<int>(input.now - image);
        const FieldAimStep6::Action ramp[]
            = { FieldAimStep6::Action::Right, FieldAimStep6::Action::Left, FieldAimStep6::Action::Right, FieldAimStep6::Action::Left };

        // Ramp from frame t: Right (one step), Left (into the wall), Right, Left; no encounter for any press error, hold or variant
        auto placeRamp = [&](std::vector<FieldSim6> &sts, int t, int limit, std::vector<FieldAimStep6> &steps) -> int {
            for (int m = 0; m < 4; m++)
            {
                const bool right = ramp[m] == FieldAimStep6::Action::Right;
                const std::vector<int> holds = right ? std::vector<int> { 9, 14, 19 } : std::vector<int> { 26, 40 };
                bool placed = false;
                for (; t <= limit && !placed; t += 4)
                {
                    std::vector<FieldSim6> next;
                    bool ok = true;
                    for (const auto &from : sts)
                    {
                        FieldSim6 base = from;
                        base.run(t - 12);
                        if (base.stretchDue(t - 130 - LAG, t + 30 + LAG) || !quiet(base, t - LAG, t + 46 + LAG))
                        {
                            ok = false;
                            break;
                        }
                        std::optional<FieldSim6> first;
                        std::optional<FieldSim6> last;
                        for (int e : errors)
                        {
                            for (int h : holds)
                            {
                                FieldSim6 field = base;
                                field.held(t + e, h, right ? 99 : 1);
                                field.run(t + 70 + LAG);
                                if (field.encounter() || (first && !field.sameState(*first)))
                                {
                                    ok = false;
                                    break;
                                }
                                if (!first)
                                {
                                    first = field;
                                }
                                last = field;
                            }
                            if (!ok)
                            {
                                break;
                            }
                        }
                        if (!ok)
                        {
                            break;
                        }
                        // Earliest and latest press and release: their re-arms differ, and so may later stretches
                        next.push_back(*first);
                        next.push_back(*last);
                    }
                    if (ok)
                    {
                        steps.push_back({ ramp[m], t + image });
                        sts = next;
                        placed = true;
                    }
                }
                if (!placed)
                {
                    return -1;
                }
                t += 66;
            }
            return t;
        };

        std::vector<FieldSim6> idle;
        for (const auto &v : input.variants)
        {
            idle.push_back(input.afterMoves ? FieldSim6::afterMoves(outputs, input.draws, v.npc)
                                            : FieldSim6(outputs, input.draws, -1, v.npc, input.arm));
        }

        // Shiny frames in order: the ramp, k bumps in one quiet gap, then Up held on the beep
        auto tryAim = [&](u32 advance, double press) -> std::optional<FieldAimPlan6> {
            std::optional<FieldAimPlan6> best;
            const int q = static_cast<int>(std::lround(press - image));
            const int start = std::max(now + 60, q - WINDOW);
            if (q - start < (input.afterMoves ? 160 : 400))
            {
                return std::nullopt;
            }
            for (int t0 = start; t0 < q - (input.afterMoves ? 159 : 400); t0 += input.afterMoves ? 100000 : 40)
            {
                std::vector<FieldSim6> states = idle;
                std::vector<FieldAimStep6> steps;
                // After free moves the ramp is done: only the bumps and the aim, in the last ~9 s (a stretch needs 600 frames after a
                // re-arm)
                const int t = input.afterMoves ? std::max(now + 60, q - 560) : placeRamp(states, t0, q - 330, steps);
                if (t < 0)
                {
                    return best; // later starts only leave less room
                }
                for (auto &field : states)
                {
                    field.run(t);
                }
                std::vector<int> bounds { t };
                for (int e : states.front().personEvents(q))
                {
                    if (e > t)
                    {
                        bounds.push_back(e);
                    }
                }
                bounds.push_back(q - 60);
                for (int gi = static_cast<int>(bounds.size()) - 2; gi >= 0; gi--)
                {
                    const int lo = bounds[gi] + MARGIN + 2 + LAG;
                    const int hi = bounds[gi + 1] - MARGIN - 14 - LAG;
                    const int cap = hi < lo ? -1 : (hi - lo) / BUMP_GAP + 1;
                    for (int k = 0; k <= std::min(MAX_BUMPS, cap); k++)
                    {
                        if (k == 0 && gi != static_cast<int>(bounds.size()) - 2)
                        {
                            continue;
                        }
                        // Share of the read's variants, bump placements, bump lengths and press errors that give a wanted Pokemon
                        int total = 0;
                        int hit = 0;
                        int bySlot[12] = { };
                        const int combos = static_cast<int>(states.size()) * (k ? 2 : 1) * 2 * static_cast<int>(errors.size());
                        const int allowedMisses = static_cast<int>(combos * (1 - (best ? std::max(best->rate, MIN_RATE) : MIN_RATE)));
                        for (const auto &from : states)
                        {
                            for (int place = 0; place < (k ? 2 : 1) && total - hit <= allowedMisses; place++)
                            {
                                for (int h : { 3, 12 })
                                {
                                    FieldSim6 field = from;
                                    for (int j = 0; j < k; j++)
                                    {
                                        field.bump(place == 0 ? lo + j * BUMP_GAP : hi - (k - 1 - j) * BUMP_GAP, h);
                                    }
                                    field.run(q - 12);
                                    const bool clean = !field.encounter() && quiet(field, q + 3 - LAG, q + 12 + LAG)
                                        && !field.stretchDue(q - 130 - LAG, q + 12 + LAG);
                                    for (int e : errors)
                                    {
                                        total++;
                                        if (!clean)
                                        {
                                            continue;
                                        }
                                        FieldSim6 aim = field;
                                        aim.held(q + e, 30);
                                        aim.run(q + e + 12);
                                        if (wanted(aim.encounter()))
                                        {
                                            hit++;
                                            bySlot[aim.encounter()->slot]++;
                                        }
                                    }
                                }
                            }
                            if (total - hit > allowedMisses)
                            {
                                break;
                            }
                        }
                        const double rate = static_cast<double>(hit) / combos;
                        if (total - hit <= allowedMisses && rate >= MIN_RATE && (!best || rate > best->rate))
                        {
                            FieldAimPlan6 plan;
                            plan.steps = steps;
                            if (k)
                            {
                                FieldAimStep6 bumps { FieldAimStep6::Action::Bumps, lo + image };
                                bumps.until = hi + image;
                                bumps.count = static_cast<u8>(k);
                                plan.steps.push_back(bumps);
                            }
                            plan.steps.push_back({ FieldAimStep6::Action::AimUp, q + image });
                            plan.advance = advance;
                            plan.slot = static_cast<u8>(std::max_element(bySlot, bySlot + 12) - bySlot);
                            plan.rate = rate;
                            best = plan;
                            if (rate >= 0.95)
                            {
                                return best;
                            }
                        }
                    }
                }
            }
            return best;
        };
        return scanShiny(input, image + now + (input.afterMoves ? 160 : 460), tryAim);
    }
}

std::optional<FieldAimPlan6> FieldAim6::plan(const FieldAimInput6 &input)
{
    if (input.variants.empty() || input.targetSlots.empty())
    {
        return std::nullopt;
    }

    // Field draws: enough for the read's draws and ~20 minutes of field
    std::shared_ptr<std::vector<u32>> outputs;
    if (input.outputs)
    {
        outputs = std::make_shared<std::vector<u32>>(*input.outputs);
    }
    else
    {
        outputs = std::make_shared<std::vector<u32>>(input.draws + 30000);
        TinyMT tiny(input.tinySeed);
        for (u32 &value : *outputs)
        {
            value = tiny.next();
        }
    }

    const double image = input.image + input.delay - input.visibleLag; // timer frame of model frame 0
    if (!input.timer)
    {
        return planFirstGrass(input, outputs, image);
    }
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

std::vector<int> FieldAim6::consistentLags(const FieldAimInput6 &input, const FieldAimPlan6 &plan, const FieldOutcome6 &got, int lo, int hi)
{
    std::vector<int> lags;
    if (input.timer || input.variants.empty())
    {
        return lags;
    }
    std::shared_ptr<const std::vector<u32>> outputs = input.outputs;
    if (!outputs)
    {
        auto made = std::make_shared<std::vector<u32>>(input.draws + 30000);
        TinyMT tiny(input.tinySeed);
        for (u32 &value : *made)
        {
            value = tiny.next();
        }
        outputs = made;
    }
    const double image = input.image + input.delay - input.visibleLag; // timer frame of model frame 0 with the lag set
    auto matches = [&got](const std::optional<FieldSim6::Encounter> &enc) {
        switch (got.kind)
        {
        case FieldOutcome6::Kind::NoBattle:
            return !enc.has_value();
        case FieldOutcome6::Kind::Horde:
            return enc.has_value() && enc->horde;
        case FieldOutcome6::Kind::Single:
            return enc.has_value() && !enc->horde && std::find(got.slotList.begin(), got.slotList.end(), enc->slot) != got.slotList.end();
        }
        return false;
    };
    for (int lag = lo; lag <= hi; lag++)
    {
        // A true lag larger than the one set: every press lands later on the field by the difference
        const int shift = static_cast<int>(std::lround(lag - input.visibleLag));
        bool fits = false;
        for (const auto &v : input.variants)
        {
            FieldSim6 field = input.afterMoves ? FieldSim6::afterMoves(outputs, input.draws, v.npc)
                                               : FieldSim6(outputs, input.draws, -1, v.npc, input.arm);
            int last = 0;
            for (const auto &step : plan.steps)
            {
                const int f = static_cast<int>(std::lround(step.frame - image)) + shift;
                switch (step.action)
                {
                case FieldAimStep6::Action::Right:
                    field.held(f, 14);
                    break;
                case FieldAimStep6::Action::Left:
                    field.held(f, 30, 1);
                    break;
                case FieldAimStep6::Action::Bumps:
                {
                    const int until = static_cast<int>(std::lround(step.until - image)) + shift;
                    const int mid = (f + until) / 2 - 12 * (step.count - 1);
                    for (int j = 0; j < step.count; j++)
                    {
                        field.bump(std::max(f, mid) + 24 * j, 6);
                    }
                    break;
                }
                default:
                    field.held(f, 30);
                    break;
                }
                last = f;
            }
            field.run(last + 40);
            if (matches(field.encounter()))
            {
                fits = true;
                break;
            }
        }
        if (fits)
        {
            lags.push_back(lag);
        }
    }
    return lags;
}
