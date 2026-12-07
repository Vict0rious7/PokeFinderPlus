/*
 * GS Ball Celebi (Crystal VC): the hunt-time carry-class check. Calibration often can't tell the carry classes k apart (several
 * explain the attempts equally), and the plans of a wrong class give no shiny. The hunt attempts can: per class k' = 0..3 the
 * grids of the plans being hunted, computed on the save and clock of class k' (a pack's carry-check file), and the switch rule's
 * joint model on each. Each attempt adds to every class's log evidence; when one class's posterior stays above K_THETA for
 * K_RUN attempts in a row (from attempt K_MIN), that class is the player's.
 *
 * runs/t32 g7kid (2026-11-30, 39 simulated players of G7's model): 18 of 19 players on a wrong class moved to the true one after
 * 5.8 attempts on average; 0 of 20 players on the right class switched away.
 *
 * Copyright (C) 2026 Vict0rious7. GPL-3.0-or-later (see LICENSE).
 */

#ifndef CELEBICARRYCHECK_HPP
#define CELEBICARRYCHECK_HPP

#include <Core/Gen2/CelebiSwitchRule.hpp>
#include <Core/Gen2/CelebiTool.hpp>
#include <array>
#include <nlohmann/json.hpp>
#include <optional>

namespace Gen2
{
    constexpr double K_THETA = 0.95; // posterior a class must exceed ...
    constexpr int K_RUN = 3; // ... on this many attempts in a row ...
    constexpr int K_MIN = 3; // ... counted from this attempt on
    constexpr int K_D = 1; // carry-check grids: press errors -1..+1 (6th, YES, final), timer offsets -2..+2

    /// Key of a carry-check grid: class k', plan 0 / 1, F, timer offset X ("c<k'>_f_<plan>_<FF>[_x<X>]").
    std::string carryGridKey(int k, int plan, int F, int X);

    /// The switch rule's joint model per class, from a carry-check file's grids; a class without grids has none.
    struct CarryModels
    {
        std::array<std::optional<JointModel>, 4> m;
    };
    CarryModels carryModels(const GridCache &grids, int accuracy);

    /// Evidence over the whole hunt (it survives re-saves and setup switches: the carry class is the player's, whatever the plans).
    struct CarryEvidence
    {
        std::array<double, 4> logev {}; // log evidence per class (classes without a model: -inf)
        int attempts = 0; // attempts counted
        int streak = 0; // attempts in a row with streakClass's posterior > K_THETA
        int streakClass = -1;
        std::array<double, 4> posterior() const;
    };
    nlohmann::json toJson(const CarryEvidence &e);
    CarryEvidence carryEvidenceFromJson(const nlohmann::json &j);

    /// Adds the attempts of one hunt epoch (since the last re-save or setup switch, in order) to `start`. The (timer residual, F)
    /// posterior of each class restarts with the epoch, as the switch rule's does.
    CarryEvidence carryFold(const CarryModels &models, const CarryEvidence &start, const std::vector<HuntAttempt> &epoch);

    /// The player's class once decided (streak >= K_RUN), else none.
    std::optional<int> carryDecision(const CarryEvidence &e);
}

#endif // CELEBICARRYCHECK_HPP
