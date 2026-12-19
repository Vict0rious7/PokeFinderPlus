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
 * PokeFinderPlus: new file, X/Y field TinyMT read from the player's idle stretches.
 */

#include "FieldSearcher6.hpp"
#include <Core/RNG/TinyMT.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <sstream>

namespace
{
    /// Draws simulated per candidate: enough for ten stretches and the walkers' moves in between (solve.c's NO)
    constexpr int OUTPUTS = 1400;

    /// Stretch timer: first one after the arm, then each next one (frames, plus 2 * range(90))
    constexpr int LAB_FIRST = 601;
    constexpr int ROUTE8_FIRST = 600;
    constexpr int INTERVAL = 720;

    /// Waits of a walker's move (frames / 2)
    constexpr std::array<int, 4> WAITS = { 16, 32, 48, 64 };

    /// Frames after a walker's move during which a film may still show it between two tiles
    constexpr int VISIBLE_SETTLE = 16;

    inline int range(u32 output, u32 k)
    {
        return static_cast<int>((static_cast<u64>(output) * k) >> 32);
    }

    /// Walker A: 3 tiles in a column (directions 0 and 1 move along it)
    inline int moveA(int tile, int direction)
    {
        if (direction == 0)
        {
            return tile > 0 ? tile - 1 : -1;
        }
        if (direction == 1)
        {
            return tile < 2 ? tile + 1 : -1;
        }
        return -1;
    }

    /// Walker B: 2 x 2 tiles, tile = x + 2 * z
    inline int moveB(int tile, int direction)
    {
        int x = tile & 1;
        int z = tile >> 1;
        switch (direction)
        {
        case 0:
            return z ? tile - 2 : -1;
        case 1:
            return z ? -1 : tile + 2;
        case 2:
            return x ? tile - 1 : -1;
        default:
            return x ? -1 : tile + 1;
        }
    }

    /// Saved states a walker can be in: facing a wall it couldn't step through, or just after a step
    template <class Move>
    std::vector<FieldWanderer6> states(int tiles, bool aFamily, Move move)
    {
        std::vector<FieldWanderer6> out;
        for (int tile = 0; tile < tiles; tile++)
        {
            for (int direction = 0; direction < 4; direction++)
            {
                if (move(tile, direction) < 0)
                {
                    out.push_back({ static_cast<u8>(tile), static_cast<u8>(direction), false, 0 });
                }
                if ((!aFamily || direction < 2) && move(tile, direction ^ 1) >= 0)
                {
                    out.push_back({ static_cast<u8>(tile), static_cast<u8>(direction), true, 0 });
                }
            }
        }
        return out;
    }

    /// Common delay window: every stretch must fit it within the tolerance
    struct Fit
    {
        double lo = -1e9;
        double hi = 1e9;

        bool add(double delay, double tolerance, double min, double max)
        {
            lo = std::max(lo, delay - tolerance);
            hi = std::min(hi, delay + tolerance);
            return lo <= hi && lo <= max && hi >= min;
        }

        double middle(double min, double max) const
        {
            return (std::max(lo, min) + std::min(hi, max)) / 2;
        }
    };
}

int FieldModel6::armFrame(FieldSpot6 spot)
{
    switch (spot)
    {
    case FieldSpot6::AmbretteLab:
        return 7; // first lab image at Continue + 243, arm at + 250 (emulator, card speed 3.87; films 1-3 fit)
    case FieldSpot6::Route8:
    case FieldSpot6::Route8First: // the first patch fits the same arms (R8L1 film, 2026-12-18)
        return 5;
    case FieldSpot6::Route8Read:
    case FieldSpot6::Route8FirstRead:
        return 9;
    case FieldSpot6::Route8FirstFree:
        return 0;
    }
    return 0;
}

bool FieldModel6::hasTimer(FieldSpot6 spot)
{
    return spot == FieldSpot6::Route8 || spot == FieldSpot6::Route8Read;
}

bool FieldModel6::afterRead(FieldSpot6 spot)
{
    return spot == FieldSpot6::Route8Read || spot == FieldSpot6::Route8FirstRead;
}

std::pair<double, double> FieldModel6::filmDelay(FieldSpot6 spot)
{
    // Lab: the research solver allowed the arm at the first image + 8 +- 10 frames for onsets read from a film
    // Route 8: stretch.c, onsets seen 5 frames after the draw, +- 7
    return spot == FieldSpot6::AmbretteLab ? std::make_pair(-9.0, 11.0) : std::make_pair(-2.0, 12.0);
}

u8 FieldModel6::visibilityCode(u8 tileB)
{
    return (tileB & 1) ? ((tileB >> 1) ? 2 : 1) : 0;
}

std::string FieldModel6::wanderersText(const FieldWanderer6 &a, const FieldWanderer6 &b)
{
    std::ostringstream text;
    text << "A " << +a.tile << ' ' << +a.direction << ' ' << +a.moved << ' ' << +a.wait << " B " << +b.tile << ' ' << +b.direction << ' '
         << +b.moved << ' ' << +b.wait;
    return text.str();
}

std::optional<std::pair<FieldWanderer6, FieldWanderer6>> FieldModel6::parseWanderers(const std::string &text)
{
    std::istringstream in(text);
    std::string tagA, tagB;
    int v[8];
    if (!(in >> tagA >> v[0] >> v[1] >> v[2] >> v[3] >> tagB >> v[4] >> v[5] >> v[6] >> v[7]) || (tagA != "A" && tagA != "a")
        || (tagB != "B" && tagB != "b"))
    {
        return std::nullopt;
    }
    std::string rest;
    if (in >> rest)
    {
        return std::nullopt;
    }
    if (v[0] < 0 || v[0] >= WANDERER_A_TILES || v[4] < 0 || v[4] >= WANDERER_B_TILES)
    {
        return std::nullopt;
    }
    for (int i : { 1, 5 })
    {
        if (v[i] < 0 || v[i] > 3)
        {
            return std::nullopt;
        }
    }
    for (int i : { 2, 6 })
    {
        if (v[i] < 0 || v[i] > 1)
        {
            return std::nullopt;
        }
    }
    for (int i : { 3, 7 })
    {
        if (v[i] < 1 || v[i] > 64)
        {
            return std::nullopt;
        }
    }
    auto walker
        = [](const int *w) { return FieldWanderer6 { static_cast<u8>(w[0]), static_cast<u8>(w[1]), w[2] != 0, static_cast<u8>(w[3]) }; };
    return std::make_pair(walker(v), walker(v + 4));
}

FieldSearcher6::FieldSearcher6(const FieldInput6 &input) : input(input)
{
    if (!input.visible.empty())
    {
        u32 last = 0;
        for (const auto &sample : input.visible)
        {
            last = std::max(last, sample.first);
        }
        for (auto &prefix : visiblePrefix)
        {
            prefix.assign(last + 2, 0);
        }
        for (const auto &sample : input.visible)
        {
            if (sample.second < 4)
            {
                visiblePrefix[sample.second][sample.first + 1]++;
            }
        }
        for (auto &prefix : visiblePrefix)
        {
            for (size_t i = 1; i < prefix.size(); i++)
            {
                prefix[i] += prefix[i - 1];
            }
        }
    }
}

u64 FieldSearcher6::seedCount() const
{
    return input.seedMax >= input.seedMin ? input.seedMax - input.seedMin + 1 : 0;
}

bool FieldSearcher6::startSearch(int threads)
{
    if (input.stretches.size() < 2 || seedCount() == 0 || input.drawsMin > input.drawsMax || input.delayMin > input.delayMax)
    {
        return false;
    }

    setMaxProgress(seedCount());
    index = 0;
    progress = 0;
    threads = std::max(1, threads);
    activeThreads.store(threads);
    for (int i = 0; i < threads; i++)
    {
        threadContainer.emplace_back([this] {
            search();
            activeThreads.fetch_sub(1);
        });
    }
    return true;
}

std::vector<FieldResult6> FieldSearcher6::searchAll()
{
    std::vector<FieldResult6> out;
    if (input.stretches.size() < 2 || seedCount() == 0)
    {
        return out;
    }
    for (u64 seed = input.seedMin; seed <= input.seedMax; seed++)
    {
        searchSeed(static_cast<u32>(seed), out);
    }
    return out;
}

void FieldSearcher6::search()
{
    const u64 count = seedCount();
    std::vector<FieldResult6> hits;
    for (u64 i = index.fetch_add(1); i < count; i = index.fetch_add(1))
    {
        if (cancelled.load(std::memory_order_relaxed))
        {
            return;
        }
        hits.clear();
        searchSeed(static_cast<u32>(input.seedMin + i), hits);
        if (!hits.empty())
        {
            std::lock_guard<std::mutex> guard(mutex);
            results.insert(results.end(), hits.begin(), hits.end());
        }
        progress++;
    }
}

void FieldSearcher6::searchSeed(u32 seed, std::vector<FieldResult6> &out) const
{
    // outputs[0] is the first output after the seed's 8 warm-up steps
    thread_local std::vector<u32> outputs;
    const size_t needed = static_cast<size_t>(input.drawsMax) + OUTPUTS + 64;
    if (outputs.size() < needed)
    {
        outputs.resize(needed);
    }
    if (input.outputs)
    {
        for (size_t i = 0; i < needed; i++)
        {
            outputs[i] = i < input.outputs->size() ? (*input.outputs)[i] : 0;
        }
    }
    else
    {
        TinyMT tiny(seed);
        for (size_t i = 0; i < needed; i++)
        {
            outputs[i] = tiny.next();
        }
    }
    if (input.spot == FieldSpot6::Route8FirstFree)
    {
        searchFree(outputs.data(), seed, out);
    }
    else if (input.spot == FieldSpot6::AmbretteLab)
    {
        searchLab(outputs.data(), seed, out);
    }
    else
    {
        searchRoute8(outputs.data(), seed, out);
    }
}

bool FieldSearcher6::visibleAgrees(u8 code, int from, int to) const
{
    if (visiblePrefix[0].empty())
    {
        return true;
    }
    const int last = static_cast<int>(visiblePrefix[0].size()) - 1;
    from = std::max(from, 0);
    to = std::min(to, last);
    if (to <= from)
    {
        return true;
    }
    for (u8 other = 0; other < 4; other++)
    {
        // Code 3 (in view, row unknown) agrees with 1 and 2
        if (other == code || (other == 3 && code > 0))
        {
            continue;
        }
        if (visiblePrefix[other][to] - visiblePrefix[other][from])
        {
            return false;
        }
    }
    return true;
}

void FieldSearcher6::searchLab(const u32 *outputs, u32 seed, std::vector<FieldResult6> &out) const
{
    static const std::vector<FieldWanderer6> allA = states(FieldModel6::WANDERER_A_TILES, true, moveA);
    static const std::vector<FieldWanderer6> allB = states(FieldModel6::WANDERER_B_TILES, false, moveB);

    const int arm = FieldModel6::armFrame(input.spot);
    const auto &T = input.stretches;
    const int want = static_cast<int>(T.size());
    const double u = input.tolerance;
    const double dMin = input.delayMin;
    const double dMax = input.delayMax;
    const bool fixed = input.wanderers.has_value();
    const bool vis = !visiblePrefix[0].empty();

    std::vector<FieldWanderer6> listA = fixed ? std::vector<FieldWanderer6> { input.wanderers->first } : allA;
    std::vector<FieldWanderer6> listB = fixed ? std::vector<FieldWanderer6> { input.wanderers->second } : allB;

    // One candidate: draws from o (o[0] = the look-around person's first draw), walkers a and b, look offset dl
    auto simulate = [&](const u32 *o, int dl, FieldWanderer6 a, FieldWanderer6 b, FieldResult6 &result) {
        int n = 1;
        const int c = range(o[0], 60);
        int look = -11 + dl + 2 * (60 + c);
        int lookPending = 1 << 29;
        int idle = 0;
        bool armed = false;
        int at = -5 + 2 * a.wait;
        int bt = -5 + 2 * b.wait;
        int ta = a.tile, da = a.direction, ma = a.moved;
        int tb = b.tile, db = b.direction, mb = b.moved;
        int k = 0;
        int lastB = -30;
        double armObserved = 0; // observed frame (after the map image) of the arm, from the first stretch
        Fit fit;

        for (;;)
        {
            int f = std::min({ idle, look, lookPending, at, bt });
            if (n > OUTPUTS - 12)
            {
                return false;
            }
            if (idle == f && !armed)
            {
                armed = true;
                int r = range(o[n++], 90);
                idle = LAB_FIRST + 2 * r;
                armObserved = T[0] - idle;
                double delay = armObserved - arm;
                if (delay < dMin - u || delay > dMax + u)
                {
                    return false;
                }
            }
            else if (idle == f)
            {
                if (!fit.add(T[k] - (arm + f), u, dMin, dMax))
                {
                    return false;
                }
                k++;
                int r = range(o[n++], 90);
                idle = f + INTERVAL + 2 * r;
                if (k >= want)
                {
                    result.delay = static_cast<float>(fit.middle(dMin, dMax));
                    result.next = static_cast<u32>(std::lround(arm + idle + result.delay));
                    return true;
                }
            }
            if (at == f)
            {
                int d = range(o[n++], 4);
                if (ma)
                {
                    n++;
                }
                int t = moveA(ta, d);
                int w = WAITS[range(o[n++], 4)];
                if (t >= 0)
                {
                    ta = t;
                    ma = 1;
                    at = f + 2 * w + 12;
                }
                else
                {
                    at = f + 2 * w + (d == da ? 0 : d == (da ^ 1) ? 10 : 4);
                    ma = 0;
                }
                da = d;
            }
            if (bt == f)
            {
                if (vis && armed
                    && !visibleAgrees(FieldModel6::visibilityCode(tb), static_cast<int>(armObserved + lastB + VISIBLE_SETTLE),
                                      static_cast<int>(armObserved + f - 2)))
                {
                    return false;
                }
                lastB = f;
                int d = range(o[n++], 4);
                if (mb)
                {
                    n++;
                }
                int t = moveB(tb, d);
                int w = WAITS[range(o[n++], 4)];
                if (t >= 0)
                {
                    tb = t;
                    mb = 1;
                    bt = f + 2 * w + 12;
                }
                else
                {
                    bt = f + 2 * w + (d == db ? 0 : d == (db ^ 1) ? 10 : 4);
                    mb = 0;
                }
                db = d;
            }
            if (look == f)
            {
                int x = range(o[n++], 3);
                if (x == 0)
                {
                    int y = range(o[n++], 3);
                    lookPending = f + (y == 0 ? 20 : 12);
                    look = 1 << 29;
                }
                else
                {
                    look = f + 124 + 2 * range(o[n++], 60);
                }
            }
            if (lookPending == f)
            {
                look = f + 124 + 2 * range(o[n++], 60);
                lookPending = 1 << 29;
            }
        }
    };

    for (u32 p = input.drawsMin; p <= input.drawsMax; p++)
    {
        const u32 *o = outputs + p;
        // Arm draw if no walker moves before the arm: the first stretch then fixes the arm's observed frame
        int r = range(o[1], 90);
        double armObserved = T[0] - (LAB_FIRST + 2 * r);
        double delay = armObserved - arm;
        bool fast = delay >= dMin - u && delay <= dMax + u;

        for (int dl = input.lookMin; dl <= input.lookMax; dl += 2)
        {
            for (const auto &baseA : listA)
            {
                for (const auto &baseB : listB)
                {
                    // Walker B's place in the first lab images
                    bool bStartOk = !vis || fixed
                        || visibleAgrees(FieldModel6::visibilityCode(baseB.tile), static_cast<int>(armObserved - 6),
                                         static_cast<int>(armObserved - 1));
                    const int wbFrom = fixed ? baseB.wait : 1;
                    const int wbTo = fixed ? baseB.wait : 64;
                    const int waFrom = fixed ? baseA.wait : 1;
                    const int waTo = fixed ? baseA.wait : 64;
                    for (int wb = wbFrom; wb <= wbTo; wb++)
                    {
                        for (int wa = waFrom; wa <= waTo; wa++)
                        {
                            // Both walkers move after the arm: the arm draw is o[1], so the first stretch must fit
                            if (wa > 2 && wb > 2 && !fast)
                            {
                                continue;
                            }
                            if (wb > 2 && fast && wa > 2 && !bStartOk)
                            {
                                continue;
                            }
                            FieldWanderer6 a = baseA;
                            FieldWanderer6 b = baseB;
                            a.wait = static_cast<u8>(wa);
                            b.wait = static_cast<u8>(wb);
                            FieldResult6 result { };
                            if (simulate(o, dl, a, b, result))
                            {
                                result.seed = seed;
                                result.draws = p;
                                result.look = static_cast<s16>(dl);
                                result.timer = 0;
                                result.a = a;
                                result.b = b;
                                out.push_back(result);
                            }
                        }
                    }
                }
            }
        }
    }
}

void FieldSearcher6::searchFree(const u32 *outputs, u32 seed, std::vector<FieldResult6> &out) const
{
    // 1-based outputs: O[i] = outputs[i - 1]. Frame 0 = the first stretch's draw (index n1); the person's next event e in 1..260, or a
    // pending turn resuming at 1..20. Every later stretch must fit one common delay (the observed frame of frame 0).
    auto O = [outputs](int i) { return outputs[i - 1]; };
    const auto &T = input.stretches;
    const int want = static_cast<int>(T.size());
    const double u = input.tolerance;
    const int limit = static_cast<int>(input.drawsMax) + OUTPUTS - 200;
    for (u32 n1 = std::max<u32>(input.drawsMin, 2); n1 <= input.drawsMax; n1++)
    {
        // The first gap alone already fixes the first draw's value
        if (720 + 2 * range(O(static_cast<int>(n1)), 90) < (T[1] - T[0]) - 2 * u - 1
            || 720 + 2 * range(O(static_cast<int>(n1)), 90) > (T[1] - T[0]) + 2 * u + 1)
        {
            continue;
        }
        for (int pend = 0; pend <= 1; pend++)
        {
            for (int e = 1; e <= (pend ? 20 : 260); e++)
            {
                int npc = pend ? -1 : e;
                int pending = pend ? e : -1;
                int n = static_cast<int>(n1);
                int idle = INTERVAL + 2 * range(O(n), 90);
                int k = 1;
                Fit fit;
                fit.add(T[0], u, -1e9, 1e9);
                bool ok = true;
                while (k < want)
                {
                    int f = idle;
                    if (npc > 0)
                    {
                        f = std::min(f, npc);
                    }
                    if (pending > 0)
                    {
                        f = std::min(f, pending);
                    }
                    if (f == idle)
                    {
                        if (!fit.add(T[k] - f, u, -1e9, 1e9))
                        {
                            ok = false;
                            break;
                        }
                        k++;
                        idle = f + INTERVAL + 2 * range(O(++n), 90);
                    }
                    if (f == npc)
                    {
                        int a = range(O(++n), 3);
                        if (a == 0)
                        {
                            int b = range(O(++n), 3);
                            pending = f + (b == 0 ? 20 : 12);
                            npc = -1;
                        }
                        else
                        {
                            npc = f + 124 + 2 * range(O(++n), 60);
                        }
                    }
                    if (f == pending)
                    {
                        npc = f + 124 + 2 * range(O(++n), 60);
                        pending = -1;
                    }
                    if (n > limit)
                    {
                        ok = false;
                        break;
                    }
                }
                if (ok)
                {
                    FieldResult6 result { };
                    result.seed = seed;
                    result.draws = n1 - 1;
                    result.look = static_cast<s16>(pend ? -e : e);
                    result.timer = 0;
                    result.a = result.b = FieldWanderer6 { 0, 0, false, 0 };
                    result.delay = static_cast<float>(fit.middle(-1e9, 1e9));
                    result.next = static_cast<u32>(std::lround(idle + result.delay));
                    out.push_back(result);
                }
            }
        }
    }
}

void FieldSearcher6::searchRoute8(const u32 *outputs, u32 seed, std::vector<FieldResult6> &out) const
{
    // 1-based outputs as in stretch.c: O[i] = outputs[i - 1]
    auto O = [outputs](int i) { return outputs[i - 1]; };
    const bool battle = !FieldModel6::afterRead(input.spot);
    // Where there is no 16-frame timer, the person's first event comes from the draw just before the arm (the timer's draw sat in between)
    const bool timer = FieldModel6::hasTimer(input.spot);
    const int arm = FieldModel6::armFrame(input.spot);
    const auto &T = input.stretches;
    const int want = static_cast<int>(T.size());
    const double u = input.tolerance;
    const double dMin = input.delayMin;
    const double dMax = input.delayMax;
    const int limit = static_cast<int>(input.drawsMax) + OUTPUTS - 200;
    const int phaseFirst = !timer ? 0 : battle ? 7 : 23;
    const int phaseLast = !timer ? 0 : battle ? 21 : 23;
    const int backFirst = !timer ? 0 : battle ? 2 : 1;
    const int backLast = !timer ? 0 : 1;

    for (u32 n0 = input.drawsMin; n0 <= input.drawsMax; n0++)
    {
        for (int phase = phaseFirst; phase <= phaseLast; phase += 2)
        {
            for (int back = backFirst; back >= backLast; back--)
            {
                if (static_cast<int>(n0) - back < 1)
                {
                    continue;
                }
                const int c = range(O(static_cast<int>(n0) - back), 60);
                for (int offset = 95; offset <= 109; offset += 2)
                {
                    int npc = 2 * c + offset;
                    const int npcStart = npc;
                    int pending = -1;
                    int n = static_cast<int>(n0);
                    int tick = timer ? phase : std::numeric_limits<int>::max();
                    int idle = arm + ROUTE8_FIRST + 2 * range(O(++n), 90);
                    int k = 0;
                    Fit fit;
                    bool ok = true;
                    FieldResult6 result { };
                    while (k < want)
                    {
                        int f = std::min(idle, tick);
                        if (npc > 0)
                        {
                            f = std::min(f, npc);
                        }
                        if (pending > 0)
                        {
                            f = std::min(f, pending);
                        }
                        if (f == idle)
                        {
                            if (!fit.add(T[k] - f, u, dMin, dMax))
                            {
                                ok = false;
                                break;
                            }
                            k++;
                            idle = f + INTERVAL + 2 * range(O(++n), 90);
                        }
                        if (f == tick)
                        {
                            n++;
                            tick += 16;
                        }
                        if (f == npc)
                        {
                            int a = range(O(++n), 3);
                            if (a == 0)
                            {
                                int b = range(O(++n), 3);
                                pending = f + (b == 0 ? 20 : 12);
                                npc = -1;
                            }
                            else
                            {
                                npc = f + 124 + 2 * range(O(++n), 60);
                            }
                        }
                        if (f == pending)
                        {
                            npc = f + 124 + 2 * range(O(++n), 60);
                            pending = -1;
                        }
                        if (n > limit)
                        {
                            ok = false;
                            break;
                        }
                    }
                    if (ok)
                    {
                        result.seed = seed;
                        result.draws = n0;
                        result.look = static_cast<s16>(npcStart);
                        result.timer = static_cast<u8>(timer ? phase : 0);
                        result.a = result.b = FieldWanderer6 { 0, 0, false, 0 };
                        result.delay = static_cast<float>(fit.middle(dMin, dMax));
                        result.next = static_cast<u32>(std::lround(idle + result.delay));
                        out.push_back(result);
                    }
                }
            }
        }
    }
}
