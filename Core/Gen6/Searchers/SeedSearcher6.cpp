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
    constexpr int LANES = 8;
    constexpr int EXTRA = PRE_ADVANCE + SeedSearcher6::MAX_FRAME + 6 + 8;

    /**
     * @brief 8 Mersenne Twisters side by side (seeds s .. s + 7), extended only as far as needed
     *
     * Same idea as poke6-seed-finder's MultiMT19937. The lane loops are plain so the compiler vectorizes them
     * (SSE/AVX on x86, NEON on Apple silicon).
     */
    struct MultiMT
    {
        alignas(32) u32 state[N + EXTRA][LANES];
        int index;
        int size;

        void init(u32 seed)
        {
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
            index = 0;
            size = 0;
        }

        /// Makes outputs [0, count) available
        void reserve(int count)
        {
            for (int i = size; i < count; i++)
            {
                for (int l = 0; l < LANES; l++)
                {
                    u32 y = (state[i][l] & 0x80000000) | (state[i + 1][l] & 0x7fffffff);
                    state[i + N][l] = state[i + M][l] ^ (y >> 1) ^ ((0u - (y & 1)) & 0x9908b0df);
                }
            }
            size = count;
        }

        void discard(int count)
        {
            index += count;
        }

        /// Output \p i >> 27 (an IV) of lane \p l; output i must be reserved
        u32 ivAt(int i, int l) const // PokeFinderPlus
        {
            u32 y = state[N + i][l];
            y ^= y >> 11;
            y ^= (y << 7) & 0x9d2c5680;
            y ^= (y << 15) & 0xefc60000;
            y ^= y >> 18;
            return y >> 27;
        }

        /// Next output >> 27 (an IV), for all lanes
        void nextIV(u32 *out)
        {
            const u32 *x = state[N + index++];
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
        // 8 lanes as bytes: one table lookup gives the 6 range bits of each lane's IV
        const uint8x16x2_t table = { vld1q_u8(ranges.table), vld1q_u8(ranges.table + 16) };
        const uint32x4_t c1 = vdupq_n_u32(0x9d2c5680);
        const uint32x4_t c2 = vdupq_n_u32(0xefc60000);
        const uint8x8_t one = vdup_n_u8(1);
        const uint8x8_t done = vdup_n_u8(0x20);
        uint8x8_t d = vdup_n_u8(0);
        uint8x8_t any = vdup_n_u8(0);
        for (u32 p = begin; p <= end + 5; p++)
        {
            const u32 *x = mt.state[N + mt.index++];
            uint32x4_t a = vld1q_u32(x);
            uint32x4_t b = vld1q_u32(x + 4);
            // Tempering without the last step (y ^= y >> 18 leaves the top 5 bits as they are)
            a = veorq_u32(a, vshrq_n_u32(a, 11));
            b = veorq_u32(b, vshrq_n_u32(b, 11));
            a = veorq_u32(a, vandq_u32(vshlq_n_u32(a, 7), c1));
            b = veorq_u32(b, vandq_u32(vshlq_n_u32(b, 7), c1));
            a = veorq_u32(a, vandq_u32(vshlq_n_u32(a, 15), c2));
            b = veorq_u32(b, vandq_u32(vshlq_n_u32(b, 15), c2));
            uint8x8_t iv = vmovn_u16(vcombine_u16(vmovn_u32(vshrq_n_u32(a, 27)), vmovn_u32(vshrq_n_u32(b, 27))));
            d = vand_u8(vorr_u8(vshl_n_u8(d, 1), one), vqtbl2_u8(table, iv));
            if constexpr (Record)
            {
                uint8x8_t hit = vand_u8(d, done);
                if (vget_lane_u64(vreinterpret_u64_u8(hit), 0) != 0)
                {
                    u8 lanes[LANES];
                    vst1_u8(lanes, hit);
                    for (int l = 0; l < LANES; l++)
                    {
                        if (lanes[l])
                        {
                            (*found)[l].emplace_back(p - 5);
                        }
                    }
                }
            }
            any = vorr_u8(any, d);
        }
        return vget_lane_u64(vreinterpret_u64_u8(vand_u8(any, done)), 0) != 0;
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

    /// Nature and ability of the Pokemon generated at \p frame, from the Gen 6 Static generator
    std::pair<u8, u8> generate(const StaticTemplate6 &pokemon, u32 seed, u32 frame)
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
        auto states = generator.generate(seed);
        return { states.front().getNature(), states.front().getAbility() };
    }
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
                                     std::pair<u32, u32> frame)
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
            quickSearch(baseSeed, count, ivMin, ivMax, frame);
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
    const auto frame2 = settings.frame2;
    const u32 last = settings.gap ? frame1.second + settings.gapFrames + settings.tolerance : frame2.second;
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
            mt->init(seed);
            mt->reserve(PRE_ADVANCE + frame1.second + 6);
            mt->discard(PRE_ADVANCE + frame1.first);
            for (auto &frames : found1)
            {
                frames.clear();
            }
            if (!findFrames(*mt, ranges1, frame1.first, frame1.second, found1))
            {
                continue;
            }

            mt->reserve(PRE_ADVANCE + last + 6);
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
                mt->discard(frame2.first - frame1.second - 6);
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
            // Natures (and abilities) from the Static generator; drop the hits that don't fit the filter
            std::erase_if(hits, [&settings](SeedResult6 &hit) {
                auto [nature1, ability1] = generate(*settings.pokemon, hit.seed, hit.frame1);
                auto [nature2, ability2] = generate(*settings.pokemon, hit.seed, hit.frame2);
                hit.nature1 = nature1;
                hit.nature2 = nature2;
                return (settings.nature1 < 25 && nature1 != settings.nature1) || (settings.nature2 < 25 && nature2 != settings.nature2)
                    || (settings.ability1 < 2 && ability1 != settings.ability1) || (settings.ability2 < 2 && ability2 != settings.ability2);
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

void SeedSearcher6::quickSearch(u32 baseSeed, u32 count, std::array<u8, 6> ivMin, std::array<u8, 6> ivMax, std::pair<u32, u32> frame)
{
    auto mt = std::make_unique<MultiMT>();
    constexpr u32 block = 0x10000;
    u32 iv[LANES];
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
            mt->reserve(PRE_ADVANCE + frame.second + 6);
            mt->discard(PRE_ADVANCE + frame.first);

            // 6 IVs per lane, slid one output per frame; first matching frame wins (as in GPU Tools' test_seed)
            u32 window[6][LANES];
            for (int k = 0; k < 6; k++)
            {
                mt->nextIV(window[k]);
            }
            u32 found[LANES] = { };
            int start = 0;
            for (u32 f = frame.first; f <= frame.second; f++)
            {
                for (int l = 0; l < LANES; l++)
                {
                    if (found[l] != 0)
                    {
                        continue;
                    }
                    bool valid = true;
                    for (int k = 0; k < 6 && valid; k++)
                    {
                        u32 value = window[(start + k) % 6][l];
                        valid = value >= ivMin[k] && value <= ivMax[k];
                    }
                    if (valid)
                    {
                        found[l] = f + 1;
                    }
                }
                if (f != frame.second)
                {
                    mt->nextIV(iv);
                    for (int l = 0; l < LANES; l++)
                    {
                        window[start][l] = iv[l];
                    }
                    start = (start + 1) % 6;
                }
            }
            for (int l = 0; l < LANES; l++)
            {
                if (found[l] != 0 && offset + l < end)
                {
                    hits.emplace_back(SeedResult6 { seed + l, found[l] - 1, 0 });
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
