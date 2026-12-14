/*
 * Copyright (C) 2026 Vict0rious7. GPL-3.0-or-later (see LICENSE).
 *
 * PokeFinderPlus: new file. Sends Gen 7 needles to the seed service (Core/Gen7/SeedApi7) and returns the checked seeds.
 * The service address is the setting "gen7/seedApiUrl" (odanado's by default; a local ClockDB server answers the same
 * paths). Status::Unavailable means no answer at all: if it lasts, the service is gone and players need a local table.
 */

#ifndef SEEDAPICLIENT7_HPP
#define SEEDAPICLIENT7_HPP

#include <Core/Gen7/SeedApi7.hpp>
#include <QString>

namespace SeedApiClient7
{
    /// Setting key of the service address
    inline constexpr const char *SETTING_URL = "gen7/seedApiUrl";

    /// Seconds before a request counts as unanswered
    inline constexpr int TIMEOUT_SECONDS = 15;

    /// Service address from the settings, or the default
    QString baseUrl();

    /**
     * Looks the needles up (blocks with a local event loop, as MainWindow::downloadFile does).
     *
     * @return Ok, NoResult, BadReply, or Unavailable when the request fails or times out
     */
    SeedApi7::Status lookup(SeedApi7::Game game, SeedApi7::Screen screen, const std::vector<u8> &needles,
                            std::vector<SeedApi7::Result> &results);
}

#endif // SEEDAPICLIENT7_HPP
