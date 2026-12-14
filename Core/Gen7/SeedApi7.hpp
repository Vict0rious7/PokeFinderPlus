/*
 * Gen 7 (Sun/Moon, Ultra Sun/Ultra Moon): clock needles → initial SFMT seed through odanado's seed service.
 *
 * Copyright (C) 2026 Vict0rious7. GPL-3.0-or-later (see LICENSE).
 *
 * PokeFinderPlus: new file.
 *
 * The protocol is the one 3DSRNGTool uses (wwwwwwzx/3DSRNGTool, MIT, Util/SFMTSeedAPI.cs):
 *   GET {base}/{sm|usm}/sfmt/seed[/id]?needle=a,b,c,...   (needles 0–16, as read)
 *   → {"results":[{"seed":"bd1646f7","encoded_needle":"...","step":417,"add":0}, ...]}
 * The service (odanado/rng-api) looks the first 7 needles up in a table of all 2^32 seeds after `step` SFMT outputs:
 * 417 / 477 on the Continue screen (SM / USUM), 1012 / 1132 on the new-game name screen. On the name screen the needle
 * shown lags, so the service also tries a shift of up to ±2 and returns it as `add`: shown = (output % 17 + add) % 17
 * (checked against the live service, 2026-12-14). A local server (ClockDB) answers the same paths without `add`.
 *
 * Every seed the service returns is checked here against the needles with our own SFMT, so a wrong answer is caught.
 */

#ifndef SEEDAPI7_HPP
#define SEEDAPI7_HPP

#include <Core/Global.hpp>
#include <string>
#include <string_view>
#include <vector>

namespace SeedApi7
{
    /// Game pair: the service has one table set per pair
    enum class Game : u8
    {
        SM,
        USUM
    };

    /// Where the needles were read
    enum class Screen : u8
    {
        Continue, ///< Continue (save-load) screen of an existing save
        NameEntry ///< New-game name confirmation (ID RNG)
    };

    /// Outcome of one lookup
    enum class Status : u8
    {
        Ok, ///< At least one seed that reproduces the needles
        NoResult, ///< The service answered, but no seed fits (misread needle, uneven timing)
        Unavailable, ///< No answer (network, timeout, HTTP error): the service may be gone
        BadReply ///< An answer that is not the expected JSON, or seeds that don't reproduce the needles
    };

    struct Result
    {
        u32 seed;
        u8 add; ///< needle shift (name screen); 0 on the Continue screen
    };

    /// 3DSRNGTool's endpoint
    inline constexpr std::string_view DEFAULT_BASE_URL = "https://rng-api.odanado.com";

    /// SFMT outputs before the first needle
    constexpr u32 step(Game game, Screen screen)
    {
        if (screen == Screen::Continue)
        {
            return game == Game::SM ? 417 : 477;
        }
        return game == Game::SM ? 1012 : 1132;
    }

    /// Fewest needles the service accepts (3DSRNGTool's and the server's thresholds)
    constexpr u32 minNeedles(Screen screen)
    {
        return screen == Screen::Continue ? 8 : 9;
    }

    /// Needle shifts the service tries on the name screen
    inline constexpr u8 MAX_ADD_SHIFT = 2;

    /// Request URL, or an empty string if a needle is out of range or there are too few
    std::string url(std::string_view base, Game game, Screen screen, const std::vector<u8> &needles);

    /// The needles (0–16) a seed shows from its first needle, with a shift
    std::vector<u8> needles(u32 seed, Game game, Screen screen, u32 count, u8 add = 0);

    /// True if the seed reproduces every needle with this shift
    bool reproduces(u32 seed, Game game, Screen screen, const std::vector<u8> &needles, u8 add);

    /**
     * Parses the service's reply and keeps only the seeds that reproduce the needles.
     *
     * A reply without "add" (ClockDB) is accepted: on the name screen the shift is then searched locally (±2).
     *
     * @return Ok, NoResult or BadReply (never Unavailable: that is the transport's call)
     */
    Status parse(std::string_view body, Game game, Screen screen, const std::vector<u8> &needles, std::vector<Result> &results);
}

#endif // SEEDAPI7_HPP
