/*
 * GS Ball Celebi (Crystal VC): standard-setup packs. Precomputed data for players on the standard setup (night block,
 * fast / mono / frame 1, no swarm, Lass present): per roamer variant, the plan, the calibration grids (in-game hours 00-03),
 * the day-140 flag grids (k 1-3), and per (Kenji class, carry count k) the plans 1 / 2 and their switch-rule grids.
 * The tool pre-seeds its grid caches from a pack (same keys, same bytes as it would compute) and takes plans 1 / 2 from it.
 *
 * Copyright (C) 2026 Vict0rious7. GPL-3.0-or-later (see LICENSE).
 *
 * Generator: the research workspace's runs/t31 (pgen = this core, ranking = the prototype's lattice + pair ranking).
 */

#ifndef CELEBIPACK_HPP
#define CELEBIPACK_HPP

#include <Core/Gen2/CelebiTool.hpp>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace Gen2
{
    constexpr const char *PACK_FORMAT = "celebi-pack-1";

    /// Core versions whose packs this build accepts: "<git tree of Core/Gen2>/<git tree of Test/Gen2/golden2>" of the commit
    /// the packs were generated from. A core change that alters any grid needs new packs (or a parity re-run, then this list).
    const std::vector<std::string> &knownPackCores();
    /// Pipeline versions (generator files, ranking constants, laws, seeds, search rules) this build accepts.
    const std::vector<std::string> &knownPackPipelines();

    struct PackSetup
    {
        int kenji = 1, k = 0;
        std::string status; // "ok", "one plan", "no plan"
        int dSearch = 3, dUsed = 3; // fsearch width reached / of the plans shipped
        std::string chosen; // "today" (the fsearch pair) or "ranked" (the pair ranking's pick)
        std::vector<Hit> plans; // plan 1, plan 2 (fewer when status != "ok")
        double e3 = 0, e3se = 0, e3median = 0, e3p90 = 0; // effort per player (attempts + 3 x re-saves), P1 law
        std::string switchFile; // switch-rule grids of the two plans (G2GRID), relative to the variant dir
        std::string kcheckFile; // carry-check grids of the two plans (CelebiCarryCheck), relative to the variant dir; empty = none
        std::string clock = "02:30"; // PokeFinderPlus: the setup's search / save clock (final farm: IT count 0 also at "00:30")
    };

    struct Pack
    {
        std::string dir, lang, variant;
        nlohmann::json manifest;
        Plan plan;
        GridCache cal, flag;
        GridCache twoCarry; // PokeFinderPlus: <variant>/twocarry.grids when the pack has it (hour-00 two-carry clocks; empty if not)
        std::vector<PackSetup> setups;
        const PackSetup *setup(int kenji, int k) const; // the 02:30 setup of this Kenji class (0, 1, >= 2) and carry count
        const PackSetup *setupAt(int kenji, int k, const std::string &clock) const; // PokeFinderPlus: a setup at another clock
        GridCache switchGrids(const PackSetup &s) const;
        GridCache kcheckGrids(const PackSetup &s) const; // empty when the pack has none for this setup
    };

    /// The pack variant for these visible values: "r00" (no roamers), "r01" (Entei only), "r10" (Raikou only), "r11" (both);
    /// empty when the values aren't the standard setup of `lang` (options, no swarm, Lass present).
    std::string packVariant(const nlohmann::json &manifest, const Visible &v);

    /// Reads <dir>/manifest.json and the variant's files. Refuses (empty pack + the reason) a pack of another format, an unknown
    /// core or pipeline version, another ROM than `romSha1` (when given), or a file whose SHA-1 differs from the manifest.
    std::pair<std::optional<Pack>, std::string> loadPack(const std::string &dir, const Visible &v, const std::string &romSha1 = "");

    /// Copies the pack's grids into the cache where the key is missing (the tool would compute the same bytes).
    int seedCache(GridCache &cache, const GridCache &from);

    /**
     * @brief Rule M1 (decision 11): "save once in game, then calibrate again" iff the best day-140 flag hypothesis explains at
     * least N - 2 of the N attempts and beats every normal hypothesis (any Kenji class, carry set, X) by at least 1 attempt.
     * Flag hypotheses: the flag grids for k 1-3, the normal grids for k 0 (the flag changes nothing without clock carries).
     * Needs every calibration grid of the attempts' hours in `cal`; returns false otherwise.
     */
    struct M1Result
    {
        bool fires = false;
        int normal = 0, flag = 0, N = 0; // attempts explained by the best normal / flag hypothesis
    };
    M1Result ruleM1(const Visible &v, const std::vector<Attempt> &attempts, int accuracy, const GridCache &cal, const GridCache &flag);
}

#endif // CELEBIPACK_HPP
