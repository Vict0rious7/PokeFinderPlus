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
 * PokeFinderPlus: new file. "Seed after a save" for X/Y (harness-RESULTS §7), and its base seed mode (PART3-ROUTE8-PLAN §6.1).
 */

#include "SaveSeedSearcher6.hpp"
#include <Core/RNG/MT.hpp>
#include <algorithm>
#include <cmath>

namespace SaveSeedMath6
{
    u32 frames(const SaveSeedConstants6 &constants, u64 ms)
    {
        return static_cast<u32>(std::llround(static_cast<double>(ms) * constants.frameRate / 1000.0));
    }

    s64 encounterAdvance(const SaveSeedConstants6 &constants, u32 framesAfterPress)
    {
        // Emulator: EC output = frames after the press - 50 = advance + 62 (85 to the reseed, 27 load frames without a draw)
        return static_cast<s64>(framesAfterPress) - constants.pressToReseed - constants.loadNoDraw;
    }

    s64 secondDelta(const SaveSeedConstants6 &constants, u32 framesBetween)
    {
        // One draw per frame, the battle's fixed draws, minus the frames of the fled battle without a draw
        return static_cast<s64>(framesBetween) + constants.battleDraws - constants.fleeNoDraw;
    }

    std::pair<s64, s64> timedSaveOutput(const SaveSeedConstants6 &constants, u32 advance, u32 framesToSave)
    {
        // Outputs before the encounter frame (advance), one per frame from the encounter to the decision frame except the
        // frames without a draw, the battle's fixed draws, and the save draw itself
        s64 base
            = static_cast<s64>(advance) + framesToSave + 1 - constants.fleeNoDraw - constants.saveMenuNoDraw + constants.battleDraws + 1;
        return { base + constants.saveLatencyMin, base + constants.saveLatencyMax };
    }

    u64 untimedSaveOutput(const SaveSeedConstants6 &constants, u32 seconds, u32 battles)
    {
        return frames(constants, static_cast<u64>(seconds) * 1000) + static_cast<u64>(battles) * constants.battleDraws + 1;
    }

    u32 timeFromTiny(const SaveSeedConstants6 &constants, u32 tinySeed)
    {
        return tinySeed + constants.tinyToReseedMs;
    }

    u32 timeFromClock(const SaveSeedConstants6 &constants, u64 clockMs)
    {
        return static_cast<u32>(clockMs) + constants.launchToTinyMs + constants.tinyToReseedMs;
    }

    std::pair<u32, u32> baseSeedWindow(u32 base, u64 baseStartMs, u64 startMs, std::pair<s32, s32> clock)
    {
        u32 predicted = base + static_cast<u32>(startMs - baseStartMs);
        return { predicted + static_cast<u32>(clock.first), predicted + static_cast<u32>(clock.second) };
    }
}

double SaveSeedPokemon6::bits() const
{
    double bits = 0;
    for (int i = 0; i < 6; i++)
    {
        bits += std::log2(32.0 / (ivMax[i] - ivMin[i] + 1));
    }
    bits += std::log2(25.0);
    if (ability != 255)
    {
        bits += settings.hiddenAbility ? std::log2(3.0) : 1;
    }
    u8 ratio = settings.genderRatio;
    if (gender < 2 && ratio != 0 && ratio < 254)
    {
        double female = (ratio - 1) / 252.0;
        bits -= std::log2(gender == 1 ? female : 1 - female);
    }
    return bits;
}

bool SaveSeedPokemon6::matches(const Wild6Pokemon &pokemon) const
{
    if (pokemon.nature != nature)
    {
        return false;
    }
    for (int i = 0; i < 6; i++)
    {
        if (pokemon.ivs[i] < ivMin[i] || pokemon.ivs[i] > ivMax[i])
        {
            return false;
        }
    }
    return (ability == 255 || pokemon.ability == ability) && (gender == 255 || pokemon.gender == gender);
}

namespace
{
    /**
     * @brief MT outputs from one advance's EC onward, generated as needed
     */
    class Outputs
    {
    public:
        Outputs(u32 seed, u32 advance, size_t reserve) : mt(seed, advance + SaveSeedMath6::EC_OFFSET - 1)
        {
            buffer.reserve(reserve);
        }

        /// Output at \p index, 0 = the EC of the window's first advance
        u32 at(size_t index)
        {
            while (buffer.size() <= index)
            {
                buffer.push_back(mt.next());
            }
            return buffer[index];
        }

        /// The Pokemon of advance \p offset in the window
        Wild6Pokemon pokemon(size_t offset, const Wild6Settings &settings)
        {
            size_t pointer = offset;
            return Wild6Model::generate([this, &pointer] { return at(pointer++); }, settings);
        }

    private:
        MT mt;
        std::vector<u32> buffer;
    };
}

SaveSeedSearcher6::SaveSeedSearcher6(u32 previousSeed, std::pair<u32, u32> n, std::pair<u32, u32> t, std::pair<u32, u32> advance,
                                     const SaveSeedPokemon6 &first) :
    n(n), t(t), advance(advance), delta(0, 0), first(first), previousSeed(previousSeed), base(false), chunks(1)
{
}

SaveSeedSearcher6::SaveSeedSearcher6(std::pair<u32, u32> seeds, std::pair<u32, u32> advance, const SaveSeedPokemon6 &first) :
    n(0, 0), t(seeds), advance(advance), delta(0, 0), first(first), previousSeed(0), base(true), chunks(1)
{
}

void SaveSeedSearcher6::setSecond(std::pair<u32, u32> delta, const SaveSeedPokemon6 &second)
{
    this->delta = delta;
    this->second = second;
}

u64 SaveSeedSearcher6::seedCount() const
{
    u64 nCount = base ? 1 : n.second >= n.first ? static_cast<u64>(n.second - n.first) + 1 : 0;
    return nCount * (static_cast<u64>(static_cast<u32>(t.second - t.first)) + 1);
}

double SaveSeedSearcher6::expectedFalseMatches() const
{
    double expected
        = static_cast<double>(seedCount()) * (static_cast<double>(advance.second) - advance.first + 1) * std::exp2(-first.bits());
    if (second)
    {
        expected *= (static_cast<double>(delta.second) - delta.first + 1) * std::exp2(-second->bits());
    }
    return expected;
}

bool SaveSeedSearcher6::startSearch(int threads)
{
    auto valid = [](const SaveSeedPokemon6 &pokemon) {
        for (int i = 0; i < 6; i++)
        {
            if (pokemon.ivMin[i] > pokemon.ivMax[i] || pokemon.ivMax[i] > 31)
            {
                return false;
            }
        }
        return pokemon.nature < 25;
    };
    if ((!base && (n.first == 0 || n.first > n.second || n.second - n.first >= 0x10000000)) || advance.first > advance.second
        || advance.second > 0x7fffffff || !valid(first)
        || (second && (delta.first > delta.second || delta.second > 0x7fffffff || !valid(*second))))
    {
        return false;
    }

    if (base)
    {
        // seed = 0 + t: one save variable, the seed window split so that every thread gets a share
        saveVariables = { 0 };
        chunks = (static_cast<u64>(static_cast<u32>(t.second - t.first)) + 1 + 15) / 16;
    }
    else
    {
        // Outputs n of the previous seed (1-based): the save variables
        saveVariables.resize(static_cast<size_t>(n.second - n.first) + 1);
        MT previous(previousSeed, n.first - 1);
        for (u32 &saveVariable : saveVariables)
        {
            saveVariable = previous.next();
        }
        chunks = 1;
    }

    setMaxProgress(saveVariables.size() * chunks);
    index = 0;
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

void SaveSeedSearcher6::search()
{
    const u64 units = saveVariables.size() * chunks;
    const u64 tCount = static_cast<u64>(static_cast<u32>(t.second - t.first)) + 1;
    const u64 chunkSize = (tCount + chunks - 1) / chunks;
    const u32 window = advance.second - advance.first;
    const size_t reserve = window + 64;

    for (u64 unit = index.fetch_add(1); unit < units; unit = index.fetch_add(1))
    {
        if (cancelled.load(std::memory_order_relaxed))
        {
            return;
        }

        u64 i = unit / chunks;
        u32 saveVariable = saveVariables[i];
        u32 resultN = base ? 0 : n.first + static_cast<u32>(i);

        std::vector<SaveSeedResult6> hits;
        u64 kEnd = std::min(tCount, (unit % chunks + 1) * chunkSize);
        for (u64 k = (unit % chunks) * chunkSize; k < kEnd; k++)
        {
            u32 time = t.first + static_cast<u32>(k);
            u32 seed = saveVariable + time;
            Outputs outputs(seed, advance.first, reserve);
            for (u32 offset = 0; offset <= window; offset++)
            {
                if (!first.matches(outputs.pokemon(offset, first.settings)))
                {
                    continue;
                }

                u32 advance1 = advance.first + offset;
                if (!second)
                {
                    hits.emplace_back(SaveSeedResult6 { seed, resultN, time, advance1, 0 });
                    continue;
                }

                Outputs later(seed, advance1 + delta.first, delta.second - delta.first + 64);
                for (u32 d = 0; d <= delta.second - delta.first; d++)
                {
                    if (second->matches(later.pokemon(d, second->settings)))
                    {
                        hits.emplace_back(SaveSeedResult6 { seed, resultN, time, advance1, advance1 + delta.first + d });
                    }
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
