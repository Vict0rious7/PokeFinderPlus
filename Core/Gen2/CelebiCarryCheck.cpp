/*
 * GS Ball Celebi: the hunt-time carry-class check (see CelebiCarryCheck.hpp).
 *
 * Copyright (C) 2026 Vict0rious7. GPL-3.0-or-later (see LICENSE).
 */

#include "CelebiCarryCheck.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>

using json = nlohmann::json;

namespace Gen2
{
    std::string carryGridKey(int k, int plan, int F, int X)
    {
        char key[40];
        if (X == 0)
        {
            std::snprintf(key, sizeof key, "c%d_f_%d_%02d", k, plan, F);
        }
        else
        {
            std::snprintf(key, sizeof key, "c%d_f_%d_%02d_x%+d", k, plan, F, X);
        }
        return key;
    }

    CarryModels carryModels(const GridCache &grids, int accuracy)
    {
        CarryModels out;
        for (int k = 0; k < 4; k++)
        {
            GridOf gridOf = [&grids, k](int plan, int F, int X) -> const Grid * {
                auto it = grids.find(carryGridKey(k, plan, F, X));
                return it == grids.end() ? nullptr : &it->second;
            };
            if (gridOf(0, 0, 0))
            {
                out.m[k] = jointModel(gridOf, errModel(0.5, accuracy, 0.05), 2);
            }
        }
        return out;
    }

    std::array<double, 4> CarryEvidence::posterior() const
    {
        std::array<double, 4> p {};
        double mx = *std::max_element(logev.begin(), logev.end()), z = 0;
        if (!std::isfinite(mx))
        {
            return p;
        }
        for (int k = 0; k < 4; k++)
        {
            z += p[k] = std::isfinite(logev[k]) ? std::exp(logev[k] - mx) : 0.0;
        }
        for (double &x : p)
        {
            x /= z;
        }
        return p;
    }

    json toJson(const CarryEvidence &e)
    {
        json lg = json::array();
        for (double x : e.logev)
        {
            lg.push_back(std::isfinite(x) ? json(x) : json(nullptr));
        }
        return { { "logev", lg }, { "attempts", e.attempts }, { "streak", e.streak }, { "streak_class", e.streakClass } };
    }

    CarryEvidence carryEvidenceFromJson(const json &j)
    {
        CarryEvidence e;
        const json &lg = j.value("logev", json::array());
        for (int k = 0; k < 4 && k < static_cast<int>(lg.size()); k++)
        {
            e.logev[k] = lg[k].is_null() ? -std::numeric_limits<double>::infinity() : lg[k].get<double>();
        }
        e.attempts = j.value("attempts", 0);
        e.streak = j.value("streak", 0);
        e.streakClass = j.value("streak_class", -1);
        return e;
    }

    CarryEvidence carryFold(const CarryModels &models, const CarryEvidence &start, const std::vector<HuntAttempt> &epoch)
    {
        CarryEvidence e = start;
        const double eps = 1e-4;
        std::array<std::array<double, 300>, 4> post {};
        for (int k = 0; k < 4; k++)
        {
            if (!models.m[k])
            {
                e.logev[k] = -std::numeric_limits<double>::infinity();
                continue;
            }
            for (int j = 0; j < 5; j++)
            {
                for (int F = 0; F < 60; F++)
                {
                    post[k][j * 60 + F] = rPrior(RS[j]) / 60;
                }
            }
        }
        for (const auto &a : epoch)
        {
            auto cands = dvCands(a.stats);
            for (int k = 0; k < 4; k++)
            {
                if (!models.m[k])
                {
                    continue;
                }
                // = jointPosterior's update; z = this attempt's likelihood under class k given the epoch so far
                const auto &lik = (*models.m[k])[a.plan - 1];
                std::array<double, 300> L {};
                for (auto cd : cands)
                {
                    auto it = lik.find(cd);
                    if (it != lik.end())
                    {
                        for (int x = 0; x < 300; x++)
                        {
                            L[x] += it->second[x];
                        }
                    }
                }
                double z = 0;
                for (int j = 0; j < 5; j++)
                {
                    int si = RS[j] - a.timerMoved + 2;
                    for (int F = 0; F < 60; F++)
                    {
                        double ls = (si >= 0 && si < 5) ? L[si * 60 + F] : 0.0;
                        double &p = post[k][j * 60 + F];
                        p *= (1 - eps) * ls + eps / 65536;
                        z += p;
                    }
                }
                for (double &p : post[k])
                {
                    p /= z;
                }
                e.logev[k] += std::log(z);
            }
            e.attempts++;
            auto p = e.posterior();
            int best = static_cast<int>(std::max_element(p.begin(), p.end()) - p.begin());
            if (e.attempts >= K_MIN && p[best] > K_THETA)
            {
                e.streak = best == e.streakClass ? e.streak + 1 : 1;
                e.streakClass = best;
            }
            else
            {
                e.streak = 0;
                e.streakClass = -1;
            }
        }
        return e;
    }

    std::optional<int> carryDecision(const CarryEvidence &e)
    {
        if (e.streak >= K_RUN && e.streakClass >= 0)
        {
            return e.streakClass;
        }
        return std::nullopt;
    }
}
