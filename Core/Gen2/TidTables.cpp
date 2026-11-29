/*
 * Pokémon Crystal VC (3DS): trainer ID (TID) tables. See TidTables.hpp.
 *
 * Copyright (C) 2026 Vict0rious7. GPL-3.0-or-later (see LICENSE).
 */

#include "TidTables.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace Gen2
{
    namespace
    {
        template <typename T>
        bool readValue(const std::vector<std::uint8_t> &b, std::size_t &pos, T &out)
        {
            if (pos + sizeof(T) > b.size())
            {
                return false;
            }
            std::memcpy(&out, b.data() + pos, sizeof(T)); // the file is little-endian, like every supported platform
            pos += sizeof(T);
            return true;
        }

        bool fail(std::string *error, const std::string &message)
        {
            if (error)
            {
                *error = message;
            }
            return false;
        }
    }

    TidPrecision TidSetting::precision() const
    {
        if (kind == 0)
        {
            return TidPrecision::NewGameOnly;
        }
        if (kind == 2)
        {
            return TidPrecision::TwoFramePerfect;
        }
        return last - first + 1 < TidTables::NARROW ? TidPrecision::NarrowWindow : TidPrecision::WideWindow;
    }

    std::string TidSetting::name() const
    {
        return kind == 2 ? "Frame " + std::to_string(first) : "S" + std::to_string(index);
    }

    int TidSetting::tidForPress(std::uint32_t f) const
    {
        std::uint32_t i = f <= p0 ? 0 : (f - p0 + TidTables::PERIOD - 1) / TidTables::PERIOD;
        return i < count ? tids[i] : -1;
    }

    bool TidTables::load(const std::uint8_t *data, std::size_t size, std::string *error)
    {
        bytes.assign(data, data + size);
        langs.clear();
        if (size < 12 || std::memcmp(data, "PFT2", 4) != 0)
        {
            return fail(error, "not a TID table file");
        }
        std::size_t pos = 4;
        std::uint32_t version, nBlocks;
        if (!readValue(bytes, pos, version) || version != 1 || !readValue(bytes, pos, nBlocks))
        {
            return fail(error, "unsupported TID table version");
        }
        std::vector<std::pair<std::uint32_t, std::uint32_t>> blocks(nBlocks); // count, offset (u16 units)
        for (auto &b : blocks)
        {
            if (!readValue(bytes, pos, b.first) || !readValue(bytes, pos, b.second))
            {
                return fail(error, "truncated block table");
            }
        }
        std::uint32_t nLangs;
        if (!readValue(bytes, pos, nLangs))
        {
            return fail(error, "truncated language table");
        }
        struct Entry
        {
            std::uint8_t kind, index;
            std::uint16_t first, last;
            std::uint32_t p0, block;
        };
        std::vector<std::pair<std::string, std::vector<Entry>>> raw;
        for (std::uint32_t l = 0; l < nLangs; l++)
        {
            if (pos + 4 > size)
            {
                return fail(error, "truncated language table");
            }
            std::string code(reinterpret_cast<const char *>(bytes.data() + pos), 4);
            code.erase(code.find('\0') == std::string::npos ? code.size() : code.find('\0'));
            pos += 4;
            std::uint32_t n;
            if (!readValue(bytes, pos, n))
            {
                return fail(error, "truncated language table");
            }
            std::vector<Entry> entries(n);
            for (auto &e : entries)
            {
                if (!readValue(bytes, pos, e.kind) || !readValue(bytes, pos, e.index) || !readValue(bytes, pos, e.first)
                    || !readValue(bytes, pos, e.last) || !readValue(bytes, pos, e.p0) || !readValue(bytes, pos, e.block))
                {
                    return fail(error, "truncated setting table");
                }
                if (e.block >= nBlocks || e.kind > 2)
                {
                    return fail(error, "bad setting entry");
                }
            }
            raw.emplace_back(code, std::move(entries));
        }
        std::size_t dataStart = pos;
        for (const auto &b : blocks)
        {
            if (dataStart + 2 * (static_cast<std::size_t>(b.second) + b.first) > size || b.first == 0)
            {
                return fail(error, "TID data out of range");
            }
        }
        const auto *tids = reinterpret_cast<const std::uint16_t *>(bytes.data() + dataStart); // dataStart is even
        if (dataStart % 2 != 0)
        {
            return fail(error, "misaligned TID data");
        }
        for (auto &[code, entries] : raw)
        {
            std::vector<TidSetting> settings;
            for (const auto &e : entries)
            {
                settings.push_back(
                    TidSetting { e.kind, e.index, e.first, e.last, e.p0, blocks[e.block].first, tids + blocks[e.block].second });
            }
            langs.emplace_back(code, std::move(settings));
        }
        return true;
    }

    std::vector<std::string> TidTables::languages() const
    {
        std::vector<std::string> out;
        for (const auto &l : langs)
        {
            out.push_back(l.first);
        }
        return out;
    }

    const std::vector<TidSetting> &TidTables::settings(const std::string &lang) const
    {
        static const std::vector<TidSetting> none;
        for (const auto &l : langs)
        {
            if (l.first == lang)
            {
                return l.second;
            }
        }
        return none;
    }

    std::vector<TidPlan> TidTables::search(const std::string &lang, const std::bitset<65536> &want, double maxSeconds,
                                           unsigned classes) const
    {
        std::vector<TidPlan> out;
        const auto &all = settings(lang);
        double maxFrame = maxSeconds * FPS;
        for (std::size_t s = 0; s < all.size(); s++)
        {
            const auto &set = all[s];
            if (!(classes & (1u << static_cast<int>(set.precision()))))
            {
                continue;
            }
            for (std::uint32_t i = 0; i < set.count; i++)
            {
                std::uint32_t poll = set.p0 + PERIOD * i;
                if (aimFrame(poll) > maxFrame)
                {
                    break;
                }
                if (want.test(set.tids[i]))
                {
                    out.push_back(TidPlan { set.tids[i], static_cast<std::uint16_t>(s), poll });
                }
            }
        }
        std::stable_sort(out.begin(), out.end(), [&all](const TidPlan &a, const TidPlan &b) {
            auto pa = all[a.setting].precision(), pb = all[b.setting].precision();
            return pa != pb ? pa < pb : a.poll < b.poll;
        });
        return out;
    }

    std::vector<TidPlan> TidTables::browse(const std::string &lang, std::uint16_t setting, double fromSeconds, double toSeconds) const
    {
        std::vector<TidPlan> out;
        const auto &all = settings(lang);
        if (setting >= all.size())
        {
            return out;
        }
        const auto &set = all[setting];
        for (std::uint32_t i = 0; i < set.count; i++)
        {
            std::uint32_t poll = set.p0 + PERIOD * i;
            double t = seconds(aimFrame(poll));
            if (t < fromSeconds)
            {
                continue;
            }
            if (t > toSeconds)
            {
                break;
            }
            out.push_back(TidPlan { set.tids[i], setting, poll });
        }
        return out;
    }

    int TidTables::firstAim(const TidSetting &s)
    {
        return s.kind == 0 ? -1 : (s.first + s.last) / 2;
    }

    std::vector<int> TidTables::phases(const TidSetting &s, std::uint32_t poll)
    {
        int newGame = static_cast<int>(aimFrame(poll));
        int first = firstAim(s);
        if (first < 0)
        {
            return { newGame - TIMER_LEAD };
        }
        return { first - TIMER_LEAD, newGame - first };
    }

    std::vector<TidMatch> TidTables::find(const std::string &lang, std::uint16_t tid, std::uint32_t plannedFirst,
                                          std::uint32_t plannedNewGame, std::uint32_t maxFirstOffset) const
    {
        auto distance = [](long planned, long lo, long hi) { return planned < lo ? lo - planned : planned > hi ? hi - planned : 0L; };
        std::vector<TidMatch> out;
        const auto &all = settings(lang);
        for (std::size_t s = 0; s < all.size(); s++)
        {
            const auto &set = all[s];
            long firstOffset = distance(plannedFirst, set.first, set.last);
            if (static_cast<std::uint32_t>(std::labs(firstOffset)) > maxFirstOffset)
            {
                continue;
            }
            for (std::uint32_t i = 0; i < set.count; i++)
            {
                if (set.tids[i] == tid)
                {
                    std::uint32_t poll = set.p0 + PERIOD * i;
                    out.push_back(TidMatch { static_cast<std::uint16_t>(s), poll, static_cast<int>(firstOffset),
                                             static_cast<int>(distance(plannedNewGame, poll - 3, poll)) });
                }
            }
        }
        std::sort(out.begin(), out.end(), [](const TidMatch &a, const TidMatch &b) {
            return std::abs(a.firstOffset) + std::abs(a.newGameOffset) < std::abs(b.firstOffset) + std::abs(b.newGameOffset);
        });
        return out;
    }
}
