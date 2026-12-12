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

#include "SeedSearcher6.hpp"
#include <Core/Enum/Lead.hpp>
#include <Core/Gen6/Generators/StaticGenerator6.hpp>
#include <Core/Gen6/States/State6.hpp>
#include <algorithm>
#include <memory>
#if defined(__aarch64__) || defined(_M_ARM64)
#include <arm_neon.h>
#define SEEDSEARCHER6_NEON // PokeFinderPlus
#endif
#include <vector>

namespace
{
    // Misc consumption before the IVs: 60 + 1 + EC + PID (poke6-seed-finder's PRE_ADVANCE_FRAME)
    constexpr u32 PRE_ADVANCE = 63;
    constexpr int N = 624;
    constexpr int M = 397;
    constexpr int LANES = 32; // PokeFinderPlus: 8 independent init chains per row hide the multiply latency
    constexpr int ROWS = N + PRE_ADVANCE + SeedSearcher6::MAX_FRAME + 6 + 8;

    /**
     * @brief The MT state rows a search reads, computed once per search
     *
     * Row r >= N (output r - N) is twisted from rows r - N, r - N + 1 and r - N + M, so a frame window needs only part of
     * the rows before it (2DS window, frames 1090-1190: 823 of 1259).
     */
    struct Plan // PokeFinderPlus
    {
        std::vector<u16> rows; ///< Rows >= N to twist, in increasing order
        std::vector<std::array<u16, 4>> slots; ///< Where each row and its three inputs sit (see place())

        /// Rows for outputs [first, last] that \p done doesn't have yet; marks them in \p done
        Plan(u32 first, u32 last, std::vector<bool> &done)
        {
            std::vector<bool> need(ROWS, false);
            std::vector<u32> stack;
            for (u32 o = first; o <= last; o++)
            {
                stack.emplace_back(N + o);
            }
            while (!stack.empty())
            {
                u32 r = stack.back();
                stack.pop_back();
                if (r < N || done[r] || need[r])
                {
                    continue;
                }
                need[r] = true;
                stack.insert(stack.end(), { r - N, r - N + 1, r - N + M });
            }
            for (u32 r = N; r < ROWS; r++)
            {
                if (need[r])
                {
                    rows.emplace_back(static_cast<u16>(r));
                    done[r] = true;
                }
            }
            place(false);
        }

        /// Slots of the rows: row r itself, or r % N when the rows are twisted in place in an N-row ring
        void place(bool ring)
        {
            slots.clear();
            for (u32 r : rows)
            {
                auto slot = [ring](u32 row) { return static_cast<u16>(ring ? row % N : row); };
                slots.push_back({ slot(r), slot(r - N), slot(r - N + 1), slot(r - N + M) });
            }
        }
    };

    /**
     * @brief Whether every row twisted and every output read still finds its own row in an N-row ring
     *
     * Each step twists a plan, then reads outputs [first, last]. A ring keeps the rows in a core's L1 cache (80 KB instead
     * of ~185 KB for the 2DS window); windows longer than N outputs don't fit.
     */
    bool fitsRing(const std::vector<std::pair<const Plan *, std::pair<u32, u32>>> &steps)
    {
        std::array<u32, N> held;
        for (u32 i = 0; i < N; i++)
        {
            held[i] = i;
        }
        for (const auto &[plan, window] : steps)
        {
            for (u32 r : plan->rows)
            {
                for (u32 q : { r - N, r - N + 1, r - N + M })
                {
                    if (held[q % N] != q)
                    {
                        return false;
                    }
                }
                held[r % N] = r;
            }
            for (u32 o = window.first; o <= window.second; o++)
            {
                if (held[(N + o) % N] != N + o)
                {
                    return false;
                }
            }
        }
        return true;
    }

    /**
     * @brief 32 Mersenne Twisters side by side (seeds s .. s + 31), twisted only where a Plan says
     *
     * Same idea as poke6-seed-finder's MultiMT19937.
     */
    struct MultiMT
    {
        alignas(64) u32 state[ROWS][LANES];
        int index; ///< Next output scan() reads
        bool ring = false; ///< Rows twisted in place in the first N rows (Plan::place(true))

        /// Row of output \p o
        const u32 *output(u32 o) const
        {
            return state[ring ? o % N : N + o];
        }

        void init(u32 seed)
        {
#ifdef SEEDSEARCHER6_NEON
            // The 8 chains stay in registers: through memory each row waited for the previous row's store
            constexpr int G = LANES / 4;
            uint32x4_t v[G];
            const u32 offsets[4] = { 0, 1, 2, 3 };
            for (int g = 0; g < G; g++)
            {
                v[g] = vaddq_u32(vdupq_n_u32(seed + 4 * g), vld1q_u32(offsets));
                vst1q_u32(state[0] + 4 * g, v[g]);
            }
            for (int i = 1; i < N; i++)
            {
                const uint32x4_t add = vdupq_n_u32(i);
                for (int g = 0; g < G; g++)
                {
                    v[g] = vaddq_u32(vmulq_n_u32(veorq_u32(v[g], vshrq_n_u32(v[g], 30)), 1812433253), add);
                    vst1q_u32(state[i] + 4 * g, v[g]);
                }
            }
#else
            for (int l = 0; l < LANES; l++)
            {
                state[0][l] = seed + l;
            }
            for (int i = 1; i < N; i++)
            {
                for (int l = 0; l < LANES; l++)
                {
                    state[i][l] = 1812433253 * (state[i - 1][l] ^ (state[i - 1][l] >> 30)) + i;
                }
            }
#endif
            index = 0;
        }

        /// Twists the rows of \p plan
        void twist(const Plan &plan)
        {
            for (const auto &slot : plan.slots)
            {
                u32 *out = state[slot[0]];
                const u32 *a = state[slot[1]];
                const u32 *b = state[slot[2]];
                const u32 *c = state[slot[3]];
#ifdef SEEDSEARCHER6_NEON
                const uint32x4_t one = vdupq_n_u32(1);
                for (int l = 0; l < LANES; l += 4)
                {
                    uint32x4_t x = vld1q_u32(b + l);
                    // y >> 1 with y = (a & 0x80000000) | (b & 0x7fffffff): a's top bit to bit 30, b's bits 30..1 below it
                    uint32x4_t half = vsriq_n_u32(vshrq_n_u32(vld1q_u32(a + l), 1), vshlq_n_u32(x, 1), 2);
                    uint32x4_t mag = vmulq_n_u32(vandq_u32(x, one), 0x9908b0df); // b's low bit (= y's) times the matrix
#ifdef __ARM_FEATURE_SHA3
                    vst1q_u32(out + l, veor3q_u32(vld1q_u32(c + l), half, mag));
#else
                    vst1q_u32(out + l, veorq_u32(veorq_u32(vld1q_u32(c + l), half), mag));
#endif
                }
#else
                for (int l = 0; l < LANES; l++)
                {
                    u32 y = (a[l] & 0x80000000) | (b[l] & 0x7fffffff);
                    out[l] = c[l] ^ (y >> 1) ^ ((0u - (y & 1)) & 0x9908b0df);
                }
#endif
            }
        }

        /// Output \p i >> 27 (an IV) of lane \p l; output i must be twisted
        u32 ivAt(int i, int l) const // PokeFinderPlus
        {
            u32 y = output(i)[l];
            y ^= y >> 11;
            y ^= (y << 7) & 0x9d2c5680;
            y ^= (y << 15) & 0xefc60000;
            y ^= y >> 18;
            return y >> 27;
        }

        /// Next output >> 27 (an IV), for all lanes
        void nextIV(u32 *out)
        {
            const u32 *x = output(index++);
            for (int l = 0; l < LANES; l++)
            {
                u32 y = x[l];
                y ^= y >> 11;
                y ^= (y << 7) & 0x9d2c5680;
                y ^= (y << 15) & 0xefc60000;
                y ^= y >> 18;
                out[l] = y >> 27;
            }
        }
    };

    // PokeFinderPlus: IV ranges for the full search
    struct Ranges
    {
        u32 min[6];
        u32 width[6];
        alignas(16) u8 table[32]; ///< Bit k of table[iv] set if iv fits IV k's range

        Ranges(const std::array<u8, 6> &low, const std::array<u8, 6> &high)
        {
            for (int k = 0; k < 6; k++)
            {
                min[k] = low[k];
                width[k] = high[k] - low[k];
            }
            for (u32 iv = 0; iv < 32; iv++)
            {
                table[iv] = 0;
                for (int k = 0; k < 6; k++)
                {
                    table[iv] |= static_cast<u8>(iv - min[k] <= width[k]) << k;
                }
            }
        }

        bool fits(const MultiMT &mt, u32 frame, int l) const
        {
            for (int k = 0; k < 6; k++)
            {
                if (mt.ivAt(PRE_ADVANCE + frame + k, l) - min[k] > width[k])
                {
                    return false;
                }
            }
            return true;
        }
    };

    /**
     * @brief Slides over frames [begin, end] (inclusive) with Shift-And: bit k of a lane's state = outputs p - k .. p fit IVs 0 .. k
     *
     * Advances end + 6 - begin outputs. With \p Record, every matching frame goes to \p found; returns whether any lane matched.
     */
    template <bool Record>
    bool scan(MultiMT &mt, const Ranges &ranges, u32 begin, u32 end, std::array<std::vector<u32>, LANES> *found)
    {
#ifdef SEEDSEARCHER6_NEON
        // 16 lanes as bytes per half: one table lookup gives the 6 range bits of each lane's IV
        static_assert(LANES == 32);
        const uint8x16x2_t table = { vld1q_u8(ranges.table), vld1q_u8(ranges.table + 16) };
        const uint32x4_t c1 = vdupq_n_u32(0x9d2c5680);
        const uint32x4_t c2 = vdupq_n_u32(0xefc60000);
        const uint8x16_t one = vdupq_n_u8(1);
        const uint8x16_t done = vdupq_n_u8(0x20);
        uint8x16_t d[2] = { vdupq_n_u8(0), vdupq_n_u8(0) };
        uint8x16_t any = vdupq_n_u8(0);
        auto temper = [&](uint32x4_t y) {
            // Tempering without the last step (y ^= y >> 18 leaves the top 5 bits as they are), then the top 16 bits
            y = veorq_u32(y, vshrq_n_u32(y, 11));
            y = veorq_u32(y, vandq_u32(vshlq_n_u32(y, 7), c1));
            y = veorq_u32(y, vandq_u32(vshlq_n_u32(y, 15), c2));
            return vshrn_n_u32(y, 16);
        };
        for (u32 p = begin; p <= end + 5; p++)
        {
            const u32 *x = mt.output(mt.index++);
            for (int h = 0; h < 2; h++)
            {
                const u32 *q = x + 16 * h;
                uint16x8_t lo = vcombine_u16(temper(vld1q_u32(q)), temper(vld1q_u32(q + 4)));
                uint16x8_t hi = vcombine_u16(temper(vld1q_u32(q + 8)), temper(vld1q_u32(q + 12)));
                uint8x16_t iv = vshrq_n_u8(vcombine_u8(vshrn_n_u16(lo, 8), vshrn_n_u16(hi, 8)), 3); // top 5 bits
                d[h] = vandq_u8(vorrq_u8(vshlq_n_u8(d[h], 1), one), vqtbl2q_u8(table, iv));
                if constexpr (Record)
                {
                    uint8x16_t hit = vandq_u8(d[h], done);
                    if (vmaxvq_u8(hit) != 0)
                    {
                        u8 lanes[16];
                        vst1q_u8(lanes, hit);
                        for (int l = 0; l < 16; l++)
                        {
                            if (lanes[l])
                            {
                                (*found)[16 * h + l].emplace_back(p - 5);
                            }
                        }
                    }
                }
                any = vorrq_u8(any, d[h]);
            }
        }
        return vmaxvq_u8(vandq_u8(any, done)) != 0;
#else
        u32 d[LANES] = { };
        u32 iv[LANES];
        u32 any = 0;
        for (u32 p = begin; p <= end + 5; p++)
        {
            mt.nextIV(iv);
            u32 m[LANES] = { };
            for (int k = 0; k < 6; k++)
            {
                u32 min = ranges.min[k];
                u32 width = ranges.width[k];
                for (int l = 0; l < LANES; l++)
                {
                    m[l] |= static_cast<u32>(iv[l] - min <= width) << k;
                }
            }
            u32 hit = 0;
            for (int l = 0; l < LANES; l++)
            {
                d[l] = ((d[l] << 1) | 1) & m[l];
                hit |= d[l] & 0x20;
            }
            if constexpr (Record)
            {
                if (hit != 0)
                {
                    for (int l = 0; l < LANES; l++)
                    {
                        if (d[l] & 0x20)
                        {
                            (*found)[l].emplace_back(p - 5);
                        }
                    }
                }
            }
            any |= hit;
        }
        return any != 0;
#endif
    }

    /**
     * @brief Every frame in [begin, end] (inclusive) whose 6 IVs fit \p ranges, per lane
     *
     * Advances end + 6 - begin outputs. Returns whether any lane matched. Matches are rare: a fast pass first, then a recording one.
     */
    bool findFrames(MultiMT &mt, const Ranges &ranges, u32 begin, u32 end, std::array<std::vector<u32>, LANES> &found)
    {
        int start = mt.index;
        if (!scan<false>(mt, ranges, begin, end, nullptr))
        {
            return false;
        }
        mt.index = start;
        scan<true>(mt, ranges, begin, end, &found);
        return true;
    }

    /// Generator advance whose IVs are the seed finder's frame \p frame (MT outputs 63 + frame ..)
    u32 advanceOf(const StaticTemplate6 &pokemon, u32 frame)
    {
        // Static generator: advance n draws its EC at output n + 1, + 60 without always sync; one PID roll
        return frame + PRE_ADVANCE - 3 - (pokemon.getAlwaysSync() ? 0 : 60);
    }

    /// Traits of the Pokemon generated at \p frame, from the Gen 6 Static generator
    SeedTraits6 traitsOf(const StaticTemplate6 &pokemon, u32 seed, u32 frame)
    {
        static const Profile6 profile("", pokemon.getVersion(), 0, 0, false);
        std::array<u8, 6> min { };
        std::array<u8, 6> max;
        max.fill(31);
        std::array<bool, 25> natures;
        natures.fill(true);
        std::array<bool, 16> powers;
        powers.fill(true);
        StateFilter filter(255, 255, 255, 0, 255, 0, 255, 0, 255, true, min, max, natures, powers);
        StaticGenerator6 generator(advanceOf(pokemon, frame), 0, 0, Lead::None, false, pokemon, profile, filter);
        const State6 state = generator.generate(seed).front();
        return { state.getNature(), state.getAbility(), state.getGender(), state.getCharacteristic() };
    }
}

u32 SeedSearcher6::staticAdvance(const StaticTemplate6 &pokemon, u32 frame)
{
    return advanceOf(pokemon, frame) - pokemon.getDelay(); // fossils: delay 80, so frame - 20
}

bool SeedSearcher6::startFullSearch(int threads, const std::array<u8, 6> &ivs1, std::pair<u32, u32> frame1, const std::array<u8, 6> &ivs2,
                                    std::pair<u32, u32> frame2, std::pair<u32, u32> seedHigh)
{
    FullSearch6 settings;
    settings.min1 = settings.max1 = ivs1;
    settings.frame1 = frame1;
    settings.min2 = settings.max2 = ivs2;
    settings.frame2 = frame2;
    settings.seedHigh = seedHigh;
    return startFullSearch(threads, settings);
}

bool SeedSearcher6::startFullSearch(int threads, const FullSearch6 &settings)
{
    for (int i = 0; i < 6; i++)
    {
        if (settings.min1[i] > settings.max1[i] || settings.max1[i] > 31 || settings.min2[i] > settings.max2[i] || settings.max2[i] > 31)
        {
            return false;
        }
    }
    const auto &frame1 = settings.frame1;
    const auto &frame2 = settings.frame2;
    if (frame1.first > frame1.second || settings.seedHigh.first >= settings.seedHigh.second || settings.seedHigh.second > 0x10000)
    {
        return false;
    }
    if (settings.gap)
    {
        // Frame 2 at least 6 after frame 1 (no shared IV), and within MAX_FRAME
        if (settings.gapFrames < settings.tolerance + 6 || frame1.second + settings.gapFrames + settings.tolerance > MAX_FRAME)
        {
            return false;
        }
    }
    else if (frame1.second + 6 > frame2.first || frame2.first > frame2.second || frame2.second > MAX_FRAME)
    {
        return false;
    }

    setMaxProgress(settings.seedHigh.second - settings.seedHigh.first);
    index = settings.seedHigh.first;
    threads = std::max(1, threads);
    activeThreads.store(threads);
    for (int i = 0; i < threads; i++)
    {
        threadContainer.emplace_back([=, this] {
            fullSearch(settings);
            activeThreads.fetch_sub(1);
        });
    }
    return true;
}

bool SeedSearcher6::startQuickSearch(int threads, u32 baseSeed, u32 count, const std::array<u8, 6> &ivMin, const std::array<u8, 6> &ivMax,
                                     std::pair<u32, u32> frame, const StaticTemplate6 *pokemon)
{
    for (int i = 0; i < 6; i++)
    {
        if (ivMin[i] > ivMax[i] || ivMax[i] > 31)
        {
            return false;
        }
    }
    if (frame.first > frame.second || frame.second > MAX_FRAME || count == 0)
    {
        return false;
    }

    constexpr u32 block = 0x10000;
    setMaxProgress((static_cast<u64>(count) + block - 1) / block);
    index = 0;
    threads = std::max(1, threads);
    activeThreads.store(threads);
    for (int i = 0; i < threads; i++)
    {
        threadContainer.emplace_back([=, this] {
            quickSearch(baseSeed, count, ivMin, ivMax, frame, pokemon);
            activeThreads.fetch_sub(1);
        });
    }
    return true;
}

void SeedSearcher6::fullSearch(FullSearch6 settings)
{
    auto mt = std::make_unique<MultiMT>();
    const Ranges ranges1(settings.min1, settings.max1);
    const Ranges ranges2(settings.min2, settings.max2);
    const auto frame1 = settings.frame1;
    const auto frame2 = settings.gap ? std::pair<u32, u32>(frame1.first + settings.gapFrames - settings.tolerance,
                                                           frame1.second + settings.gapFrames + settings.tolerance)
                                     : settings.frame2;
    // PokeFinderPlus: only the rows each window reads; frame 2's only for seeds with a frame 1 match
    std::vector<bool> done(ROWS, false);
    const std::pair<u32, u32> window1(PRE_ADVANCE + frame1.first, PRE_ADVANCE + frame1.second + 5);
    const std::pair<u32, u32> window2(PRE_ADVANCE + frame2.first, PRE_ADVANCE + frame2.second + 5);
    const Plan plan1(window1.first, window1.second, done);
    const Plan plan2(window2.first, window2.second, done);
    // Frame 1 in the ring when it fits; a group with a frame 1 match is twisted again in full rows for frame 2
    std::vector<bool> ringDone(ROWS, false);
    Plan ring1(window1.first, window1.second, ringDone);
    const bool ring = fitsRing({ { &ring1, window1 } });
    ring1.place(true);
    std::array<std::vector<u32>, LANES> found1;
    std::array<std::vector<u32>, LANES> found2;
    for (u64 high = index.fetch_add(1); high < settings.seedHigh.second; high = index.fetch_add(1))
    {
        if (cancelled.load(std::memory_order_relaxed))
        {
            return;
        }

        std::vector<SeedResult6> hits;
        u32 start = static_cast<u32>(high) << 16;
        for (u32 low = 0; low < 0x10000; low += LANES)
        {
            u32 seed = start | low;
            mt->ring = ring;
            mt->init(seed);
            mt->twist(ring ? ring1 : plan1);
            mt->index = PRE_ADVANCE + frame1.first;
            for (auto &frames : found1)
            {
                frames.clear();
            }
            if (!findFrames(*mt, ranges1, frame1.first, frame1.second, found1))
            {
                continue;
            }

            if (ring)
            {
                mt->ring = false;
                mt->init(seed);
                mt->twist(plan1);
            }
            mt->twist(plan2);
            if (settings.gap)
            {
                // Frame 2 only around frame 1 + gap, for each frame 1 (scalar: frame 1 matches are rare)
                for (int l = 0; l < LANES; l++)
                {
                    for (u32 f1 : found1[l])
                    {
                        u32 center = f1 + settings.gapFrames;
                        for (u32 f2 = center - settings.tolerance; f2 <= center + settings.tolerance; f2++)
                        {
                            if (ranges2.fits(*mt, f2, l))
                            {
                                hits.emplace_back(SeedResult6 { seed + l, f1, f2 });
                            }
                        }
                    }
                }
            }
            else
            {
                for (auto &frames : found2)
                {
                    frames.clear();
                }
                mt->index = PRE_ADVANCE + frame2.first;
                if (findFrames(*mt, ranges2, frame2.first, frame2.second, found2))
                {
                    for (int l = 0; l < LANES; l++)
                    {
                        for (u32 f1 : found1[l])
                        {
                            for (u32 f2 : found2[l])
                            {
                                hits.emplace_back(SeedResult6 { seed + l, f1, f2 });
                            }
                        }
                    }
                }
            }
        }

        if (settings.pokemon && !hits.empty())
        {
            // Traits from the Static generator; drop the hits that don't fit the filter
            std::erase_if(hits, [&settings](SeedResult6 &hit) {
                hit.traits[0] = traitsOf(*settings.pokemon, hit.seed, hit.frame1);
                hit.traits[1] = traitsOf(*settings.pokemon, hit.seed, hit.frame2);
                return !hit.traits[0].fits(settings.filter[0]) || !hit.traits[1].fits(settings.filter[1]);
            });
        }

        if (!hits.empty())
        {
            std::lock_guard<std::mutex> lock(mutex);
            results.insert(results.end(), hits.begin(), hits.end());
        }
        progress++;
    }
}

void SeedSearcher6::quickSearch(u32 baseSeed, u32 count, std::array<u8, 6> ivMin, std::array<u8, 6> ivMax, std::pair<u32, u32> frame,
                                const StaticTemplate6 *pokemon)
{
    // PokeFinderPlus: the full search's scan (every matching frame, not only the first) and the traits of each row
    auto mt = std::make_unique<MultiMT>();
    const Ranges ranges(ivMin, ivMax);
    std::vector<bool> done(ROWS, false);
    const std::pair<u32, u32> window(PRE_ADVANCE + frame.first, PRE_ADVANCE + frame.second + 5);
    Plan plan(window.first, window.second, done);
    mt->ring = fitsRing({ { &plan, window } });
    plan.place(mt->ring);
    constexpr u32 block = 0x10000;
    std::array<std::vector<u32>, LANES> found;
    for (u64 b = index.fetch_add(1); b * block < count; b = index.fetch_add(1))
    {
        if (cancelled.load(std::memory_order_relaxed))
        {
            return;
        }

        std::vector<SeedResult6> hits;
        u32 end = static_cast<u32>(std::min<u64>(count, (b + 1) * block));
        for (u32 offset = static_cast<u32>(b * block); offset < end; offset += LANES)
        {
            u32 seed = baseSeed + offset;
            mt->init(seed);
            mt->twist(plan);
            mt->index = PRE_ADVANCE + frame.first;
            for (auto &frames : found)
            {
                frames.clear();
            }
            if (!findFrames(*mt, ranges, frame.first, frame.second, found))
            {
                continue;
            }
            for (int l = 0; l < LANES && offset + l < end; l++)
            {
                for (u32 f : found[l])
                {
                    SeedResult6 hit { seed + l, f, 0 };
                    if (pokemon)
                    {
                        hit.traits[0] = traitsOf(*pokemon, hit.seed, f);
                    }
                    hits.emplace_back(hit);
                }
            }
        }

        if (!hits.empty())
        {
            std::lock_guard<std::mutex> lock(mutex);
            results.insert(results.end(), hits.begin(), hits.end());
        }
        progress++;
    }
}
