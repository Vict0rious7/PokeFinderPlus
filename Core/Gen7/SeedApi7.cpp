/*
 * Gen 7 (Sun/Moon, Ultra Sun/Ultra Moon): clock needles → initial SFMT seed through odanado's seed service.
 *
 * Copyright (C) 2026 Vict0rious7. GPL-3.0-or-later (see LICENSE).
 *
 * PokeFinderPlus: new file.
 */

#include "SeedApi7.hpp"
#include <Core/RNG/SFMT.hpp>
#include <charconv>
#include <nlohmann/json.hpp>

namespace SeedApi7
{
    std::string url(std::string_view base, Game game, Screen screen, const std::vector<u8> &needles)
    {
        if (needles.size() < minNeedles(screen))
        {
            return { };
        }

        std::string out(base);
        while (!out.empty() && out.back() == '/')
        {
            out.pop_back();
        }
        out += game == Game::SM ? "/sm" : "/usm";
        out += "/sfmt/seed";
        if (screen == Screen::NameEntry)
        {
            out += "/id";
        }
        out += "?needle=";
        for (size_t i = 0; i < needles.size(); i++)
        {
            if (needles[i] > 16)
            {
                return { };
            }
            if (i != 0)
            {
                out += ',';
            }
            out += std::to_string(needles[i]);
        }
        return out;
    }

    std::vector<u8> needles(u32 seed, Game game, Screen screen, u32 count, u8 add)
    {
        SFMT rng(seed, step(game, screen));
        std::vector<u8> out;
        out.reserve(count);
        for (u32 i = 0; i < count; i++)
        {
            out.emplace_back(static_cast<u8>((rng.next() % 17 + add) % 17));
        }
        return out;
    }

    bool reproduces(u32 seed, Game game, Screen screen, const std::vector<u8> &shown, u8 add)
    {
        return needles(seed, game, screen, static_cast<u32>(shown.size()), add) == shown;
    }

    Status parse(std::string_view body, Game game, Screen screen, const std::vector<u8> &shown, std::vector<Result> &results)
    {
        results.clear();

        auto json = nlohmann::json::parse(body, nullptr, false);
        if (json.is_discarded() || !json.is_object() || !json.contains("results") || !json["results"].is_array())
        {
            return Status::BadReply;
        }

        bool anyReturned = false;
        for (const auto &item : json["results"])
        {
            if (!item.is_object() || !item.contains("seed") || !item["seed"].is_string())
            {
                return Status::BadReply;
            }
            anyReturned = true;

            auto text = item["seed"].get<std::string>();
            u32 seed = 0;
            auto [ptr, ec] = std::from_chars(text.data(), text.data() + text.size(), seed, 16);
            if (ec != std::errc() || ptr != text.data() + text.size())
            {
                return Status::BadReply;
            }

            if (screen == Screen::Continue)
            {
                if (reproduces(seed, game, screen, shown, 0))
                {
                    results.emplace_back(Result { seed, 0 });
                }
                continue;
            }

            // Name screen: trust the service's shift if it sends one, else search ±MAX_ADD_SHIFT (ClockDB sends none)
            std::vector<u8> shifts;
            if (item.contains("add") && item["add"].is_number_unsigned() && item["add"].get<u32>() < 17)
            {
                shifts.emplace_back(item["add"].get<u8>());
            }
            else
            {
                for (int d = -MAX_ADD_SHIFT; d <= MAX_ADD_SHIFT; d++)
                {
                    shifts.emplace_back(static_cast<u8>((d + 17) % 17));
                }
            }
            for (u8 add : shifts)
            {
                if (reproduces(seed, game, screen, shown, add))
                {
                    results.emplace_back(Result { seed, add });
                    break;
                }
            }
        }

        if (!results.empty())
        {
            return Status::Ok;
        }
        // Seeds came back but none reproduces the needles: the service is answering wrongly
        return anyReturned ? Status::BadReply : Status::NoResult;
    }
}
