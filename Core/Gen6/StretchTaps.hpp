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
 * PokeFinderPlus: new file. Stretch taps from PokeTimerPlus (Field TinyMT, Gen 6), socket PokeTimerPlus-XYTID:
 *   "taps"                         -> "taps start=<HH:MM:SS.mmm or -> now=<frame> frames=<f1>,<f2>,..." (timer frames since the timer's
 * zero) "targets frames=<f1>,<f2>,..." -> "OK" (added to the running timer), "BUSY" (no continuous 3DS timer running), "ERROR" Same lines
 * in PokeTimerPlus (Core/Util/StretchTaps.hpp): change both.
 */

#ifndef STRETCHTAPS_HPP
#define STRETCHTAPS_HPP

#include <cstdio>
#include <cstdlib>
#include <optional>
#include <string>
#include <vector>

struct StretchTapsReply
{
    std::string start; ///< The 3DS clock at the timer's zero, "HH:MM:SS.mmm", empty if PokeTimerPlus's clock wasn't set
    double now = 0; ///< PokeTimerPlus's timer frame when it answered
    std::vector<double> frames; ///< Timer frames of the taps, in order
};

namespace StretchTaps
{
    /// Reads PokeTimerPlus's reply to "taps"; nullopt if it isn't one
    inline std::optional<StretchTapsReply> parseTaps(const std::string &line)
    {
        const std::string head = "taps start=";
        if (line.rfind(head, 0) != 0)
        {
            return std::nullopt;
        }
        const size_t nowAt = line.find(" now=", head.size());
        const size_t framesAt = line.find(" frames=", head.size());
        if (nowAt == std::string::npos || framesAt == std::string::npos || framesAt < nowAt)
        {
            return std::nullopt;
        }
        StretchTapsReply reply;
        reply.start = line.substr(head.size(), nowAt - head.size());
        reply.now = std::strtod(line.substr(nowAt + 5, framesAt - nowAt - 5).c_str(), nullptr);
        if (reply.start == "-")
        {
            reply.start.clear();
        }
        size_t pos = framesAt + 8;
        while (pos < line.size())
        {
            size_t end = line.find(',', pos);
            if (end == std::string::npos)
            {
                end = line.size();
            }
            const std::string item = line.substr(pos, end - pos);
            char *stop = nullptr;
            const double value = std::strtod(item.c_str(), &stop);
            if (item.empty() || stop != item.c_str() + item.size())
            {
                return std::nullopt;
            }
            reply.frames.push_back(value);
            pos = end + 1;
        }
        return reply;
    }

    inline std::string targetsLine(const std::vector<double> &frames)
    {
        std::string line = "targets frames=";
        for (size_t i = 0; i < frames.size(); i++)
        {
            char text[32];
            std::snprintf(text, sizeof(text), "%s%.0f", i ? "," : "", frames[i]);
            line += text;
        }
        return line;
    }
}

#endif // STRETCHTAPS_HPP
