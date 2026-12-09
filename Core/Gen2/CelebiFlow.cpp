/*
 * GS Ball Celebi: the release hunt logic (see CelebiFlow.hpp). The arithmetic is the simulator's, in the same order, so that
 * the simulator driving this class reproduces its own players (runs/t56 parity gate).
 *
 * Copyright (C) 2026 Vict0rious7. GPL-3.0-or-later (see LICENSE).
 */

#include "CelebiFlow.hpp"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <stdexcept>

using json = nlohmann::json;

namespace Gen2
{
    namespace
    {
        // the accepted knobs (CelebiFlow.hpp)
        constexpr int BMIN = 2;
        constexpr double BCAL = 0.9, BKEN = 0.999;
        constexpr int BAGREE = 1, MISFITN = 2, MISRECK = 3, MISRECN = 4;
        constexpr double HTHETA = 0.5;
        constexpr double LEPS = 10 / 100.0, LFIT = 97 / 100.0, LWFIT = 55 / 100.0;
        constexpr int SKIPK2 = 10;

        bool riskyAt(double W, int Os)
        {
            return Os >= W + 13.8 && Os <= W + 24; // the read window [W + 13.8, W + 24] (FULL-SWEEP Fix 3)
        }

        int hypCount(int Oh, int Om, int Os, double T)
        {
            long ig = static_cast<long>(std::floor(T));
            long chip = ((ig - (Oh * 3600 + Om * 60 + Os)) % 86400 + 86400) % 86400;
            int cs = chip % 60, cm = (chip / 60) % 60, ch = chip / 3600;
            int c_s = cs + Os >= 60, c_m = cm + Om + c_s >= 60, c_h = ch + Oh + c_m >= 24;
            return c_s + c_m + c_h;
        }

        std::string key4(const char *fmt, int a, int b, int c, int d)
        {
            char key[40];
            std::snprintf(key, sizeof key, fmt, a, b, c, d);
            return key;
        }

        // the band model at the round's reset second (the core's mlSeconds / bandOf / bandPosterior / bandAdvice with waitA)
        std::pair<double, double> mlSec2(char rule, double timerMs, double waitA)
        {
            double w = (rule == 'B' ? 0.0 : waitA) + timerMs / 1000.0;
            return { w + ML_DELAY[0] + REACTION[0], w + ML_DELAY[1] + REACTION[1] };
        }

        std::vector<int> bandOf2(char rule, double timerMs, double waitA, double eps = 0.05)
        {
            auto [lo, hi] = mlSec2(rule, timerMs, waitA);
            std::vector<int> out;
            for (int o = 0; o < 60; o++)
            {
                if (double p = pCarry(o, lo, hi); eps < p && p < 1 - eps)
                {
                    out.push_back(o);
                }
            }
            return out;
        }

        std::vector<double> bandPosterior2(const std::vector<BandObs> &obs, double timerMs, double waitA, double eps = BAND_EPS)
        {
            std::array<std::array<double, 60>, 2> pv {};
            for (int r = 0; r < 2; r++)
            {
                auto [lo, hi] = mlSec2(r ? 'B' : 'A', timerMs, waitA);
                for (int o = 0; o < 60; o++)
                {
                    pv[r][o] = pCarry(o, lo, hi);
                }
            }
            std::vector<double> post(60 * 60 * 2, 1.0);
            for (const auto &ob : obs)
            {
                if (ob.ks.empty() || ob.ks.size() == 4)
                {
                    continue;
                }
                const auto &p = pv[ob.rule == 'B' ? 1 : 0];
                double extra = eps * static_cast<double>(ob.ks.size()) / 4;
                for (int o = 0; o < 60; o++)
                {
                    for (int om = 0; om < 60; om++)
                    {
                        int c0 = ob.minute < om, c1 = ob.minute < om + 1;
                        for (int h = 0; h < 2; h++)
                        {
                            double lk = 0;
                            for (int y : ob.ks)
                            {
                                lk += p[o] * (1 + c1 + h == y) + (1 - p[o]) * (c0 + h == y);
                            }
                            post[(o * 60 + om) * 2 + h] *= (1 - eps) * lk + extra;
                        }
                    }
                }
            }
            double z = 0;
            for (double v : post)
            {
                z += v;
            }
            std::vector<double> m(60, 1.0 / 60);
            if (z > 0)
            {
                for (int o = 0; o < 60; o++)
                {
                    double s = 0;
                    for (int i = 0; i < 120; i++)
                    {
                        s += post[o * 120 + i] / z;
                    }
                    m[o] = s;
                }
            }
            return m;
        }

        BandAdvice bandAdvice2(const std::vector<BandObs> &obs, double timerMs, double waitA, double margin = 0.01, double vmin = 0.99)
        {
            auto post = bandPosterior2(obs, timerMs, waitA);
            auto [aLo, aHi] = mlSec2('A', timerMs, waitA);
            auto [bLo, bHi] = mlSec2('B', timerMs, waitA);
            std::vector<int> singleA, singleB;
            std::set<int> seen;
            for (const auto &o : obs)
            {
                if (o.ks.size() == 1)
                {
                    (o.rule == 'B' ? singleB : singleA).push_back(*o.ks.begin());
                    seen.insert(*o.ks.begin());
                }
            }
            double vA = 0, vB = 0;
            for (int o = 0; o < 60; o++)
            {
                double pA = pCarry(o, aLo, aHi), pB = pCarry(o, bLo, bHi);
                vA += post[o] * std::max(pA, 1 - pA);
                vB += post[o] * (singleB.empty() ? pB : std::max(pB, 1 - pB));
            }
            BandAdvice a;
            a.bandA = bandOf2('A', timerMs, waitA);
            a.bandB = bandOf2('B', timerMs, waitA);
            a.pBand = 0;
            for (int o : a.bandA)
            {
                a.pBand += post[o];
            }
            auto mode = [](const std::vector<int> &v) -> std::optional<int> {
                if (v.empty())
                {
                    return std::nullopt;
                }
                std::vector<std::pair<int, int>> cnt;
                for (int x : v)
                {
                    auto it = std::find_if(cnt.begin(), cnt.end(), [&](const auto &c) { return c.first == x; });
                    if (it == cnt.end())
                    {
                        cnt.emplace_back(x, 1);
                    }
                    else
                    {
                        it->second++;
                    }
                }
                auto best = cnt.begin();
                for (auto it = cnt.begin(); it != cnt.end(); ++it)
                {
                    if (it->second > best->second)
                    {
                        best = it;
                    }
                }
                return best->first;
            };
            if (vB > vA + margin)
            {
                a.rule = 'B';
                a.value = vB;
                a.kPlan = !singleB.empty() ? mode(singleB) : (!seen.empty() ? std::optional<int>(*seen.rbegin()) : std::nullopt);
            }
            else
            {
                a.rule = 'A';
                a.value = vA;
                a.kPlan = mode(singleA);
            }
            a.confirm = a.rule == 'B' && singleB.size() < 2;
            a.more = a.value < vmin || a.confirm;
            a.mixed = std::set<int>(singleA.begin(), singleA.end()).size() > 1;
            return a;
        }

        std::string fgridKey(int plan, int F, int X)
        {
            char key[32];
            if (X == 0)
            {
                std::snprintf(key, sizeof key, "f_%d_%02d", plan, F);
            }
            else
            {
                std::snprintf(key, sizeof key, "f_%d_%02d_x%+d", plan, F, X);
            }
            return key;
        }
    }

    std::string flowLabel(int tmin)
    {
        int h = tmin / 60;
        char b[8];
        std::snprintf(b, sizeof b, "%02d:%02d", h == 0 ? 1 : h, tmin % 60); // decision 34 (c): hour 00 is planned as 01
        return b;
    }

    // ====================================================================== tables

    const PackSetup *FlowTables::setup(int kenji, int k, bool hour00) const
    {
        const PackSetup *found = nullptr;
        for (const auto &s : setups)
        {
            if (s.kenji != std::min(kenji, 2) || s.k != k)
            {
                continue;
            }
            if (hour00 && k == 0 && s.clock == "00:30") // decision 40: IT count 0 at hour 00
            {
                return &s;
            }
            if (s.clock == "02:30")
            {
                found = &s;
            }
        }
        return found;
    }

    std::shared_ptr<const FlowTables::Rates> FlowTables::rates(const PackSetup &s) const
    {
        std::lock_guard<std::mutex> l(mu);
        auto &p = cache[&s];
        if (p)
        {
            return p;
        }
        p = std::make_shared<Rates>();
        GridCache g;
        if (!s.switchFile.empty())
        {
            g = loadGrids((std::filesystem::path(dir) / variant / s.switchFile).string());
        }
        GridOf gridOf = [&](int plan, int F, int X) -> const Grid * {
            auto it = g.find(fgridKey(plan, F, X));
            return it == g.end() ? nullptr : &it->second;
        };
        p->lik = jointModel(gridOf, errModel(0.5, 3, 0.05), 2);
        for (const auto &[key, gr] : g)
        {
            if (key.size() > 2 && (key[2] == '0' || key[2] == '1'))
            {
                for (auto d : gr.dv)
                {
                    p->dvs[key[2] - '0'].insert(d);
                }
            }
        }
        if (s.plans.size() >= 2)
        {
            p->S1 = std::set<int>(s.plans[0].fOk.begin(), s.plans[0].fOk.end());
            p->S2 = std::set<int>(s.plans[1].fOk.begin(), s.plans[1].fOk.end());
        }
        return p;
    }

    std::shared_ptr<FlowTables> FlowTables::fromPack(const Pack &pk, const Visible &v)
    {
        auto t = std::make_shared<FlowTables>();
        t->plan = pk.plan;
        t->v = v;
        t->lang = pk.lang;
        t->dir = pk.dir;
        t->variant = pk.variant;
        t->itSkip = pk.lang == "it";
        for (const auto &[k, g] : pk.cal)
        {
            if (!k.starts_with("g_0_"))
            {
                t->cal.emplace(k, g);
            }
        }
        for (const auto &[k, g] : pk.flag)
        {
            if (!k.starts_with("g_0_"))
            {
                t->flag.emplace(k, g);
            }
        }
        for (const auto &s : pk.setups)
        {
            if (s.kenji >= 1) // decision 73: the raw Kenji 0 setups stay in the pack, unused
            {
                t->setups.push_back(s);
            }
        }
        return t;
    }

    // ====================================================================== the flow

    CelebiFlow::CelebiFlow(std::shared_ptr<const FlowTables> t, int timer) : T(std::move(t)), timerMs(timer)
    {
        startCalibration(false);
    }

    void CelebiFlow::learnInit()
    {
        lw.assign(5 * 3600, 0.0);
        for (int oh = 0; oh < 5; oh++)
        {
            for (int i = 0; i < 3600; i++)
            {
                lw[oh * 3600 + i] = std::log(oh < 4 ? 1.0 / 24 : 20.0 / 24);
            }
        }
    }

    void CelebiFlow::learnCal(const CalOutcome &r)
    {
        if (lw.empty())
        {
            learnInit();
        }
        const double le = std::log(LEPS);
        for (std::size_t i = 0; i < r.carries.size() && i < calT.size(); i++)
        {
            const auto &S = r.carries[i];
            if (S.empty())
            {
                continue;
            }
            for (int oh = 0; oh < 5; oh++)
            {
                for (int om = 0; om < 60; om++)
                {
                    for (int os = 0; os < 60; os++)
                    {
                        if (!S.contains(hypCount(oh, om, os, calT[i])))
                        {
                            lw[hIdx(oh, om, os)] += le;
                        }
                    }
                }
            }
        }
    }

    std::array<double, 4> CelebiFlow::countPosterior(double T) const
    {
        std::array<double, 4> p {};
        if (lw.empty())
        {
            CelebiFlow &self = const_cast<CelebiFlow &>(*this); // the uniform prior; same values as learnInit
            std::vector<double> keep;
            keep.swap(self.lw);
            self.learnInit();
            auto q = countPosterior(T);
            self.lw.swap(keep);
            return q;
        }
        double mx = *std::max_element(lw.begin(), lw.end());
        for (int oh = 0; oh < 5; oh++)
        {
            for (int om = 0; om < 60; om++)
            {
                for (int os = 0; os < 60; os++)
                {
                    p[hypCount(oh, om, os, T)] += std::exp(lw[hIdx(oh, om, os)] - mx);
                }
            }
        }
        double s = p[0] + p[1] + p[2] + p[3];
        for (auto &x : p)
        {
            x /= s;
        }
        return p;
    }

    void CelebiFlow::learnHunt(double T, int k, bool fit)
    {
        const double a = std::log(fit ? LFIT : 1 - LFIT), b = std::log(fit ? LWFIT : 1 - LWFIT);
        for (int oh = 0; oh < 5; oh++)
        {
            for (int om = 0; om < 60; om++)
            {
                for (int os = 0; os < 60; os++)
                {
                    lw[hIdx(oh, om, os)] += hypCount(oh, om, os, T) == k ? a : b;
                }
            }
        }
    }

    CelebiFlow::BPost CelebiFlow::bcalPost(const std::vector<Attempt> &a)
    {
        static const ErrModel em = errModel(0.5, 3, 0.05);
        auto L = [&](int e) {
            auto it = em.find(e);
            return it == em.end() ? 0.0 : it->second;
        };
        const auto &info = infoModel();
        constexpr int XL = -40, XH = 40, NX = XH - XL + 1;
        const std::vector<int> KS = calKenjis(T->cal);
        std::vector<double> lp(3 * NX, -1e300);
        for (int ke : KS)
        {
            std::fill(lp.begin() + ke * NX, lp.begin() + (ke + 1) * NX, 0.0);
        }
        for (std::size_t i = 0; i < a.size(); i++)
        {
            const auto &cands = dvCands(a[i].stats);
            int hh = std::stoi(a[i].ingame.substr(0, 2));
            std::array<double, 4> pk { .25, .25, .25, .25 };
            if (i < calT.size())
            {
                if (lw.empty())
                {
                    learnInit();
                }
                pk = countPosterior(calT[i]);
            }
            for (int ke : KS)
            {
                std::vector<double> like(NX, 0.0);
                for (int k = 0; k < 4; k++)
                {
                    if (pk[k] < 1e-6)
                    {
                        continue;
                    }
                    for (int Xg = XL - 2; Xg <= XH + 2; Xg++)
                    {
                        auto it = T->cal.find(key4("g_%d_%d_%02d_%+03d", ke, k, hh, Xg));
                        if (it == T->cal.end())
                        {
                            continue;
                        }
                        const Grid &g = it->second;
                        for (auto [d, wd] : info)
                        {
                            int x = Xg - d;
                            if (x < XL || x > XH)
                            {
                                continue;
                            }
                            double sum = 0;
                            for (int e1 = -g.D; e1 <= g.D; e1++)
                            {
                                for (int e2 = -g.D; e2 <= g.D; e2++)
                                {
                                    for (int e3 = -g.D; e3 <= g.D; e3++)
                                    {
                                        if (cands.contains(g.at(e1, e2, e3)))
                                        {
                                            sum += L(e1 + d) * L(e2 + d) * L(e3 + d);
                                        }
                                    }
                                }
                            }
                            like[x - XL] += pk[k] * wd * sum;
                        }
                    }
                }
                const double eps = 0.02 * static_cast<double>(cands.size()) / 65536.0;
                for (int xi = 0; xi < NX; xi++)
                {
                    lp[ke * NX + xi] += 1000 / 1000.0 * std::log(0.98 * like[xi] + eps);
                }
            }
        }
        double mx = *std::max_element(lp.begin(), lp.end()), z = 0;
        std::vector<double> p(lp.size());
        for (std::size_t q = 0; q < p.size(); q++)
        {
            z += p[q] = std::exp(lp[q] - mx);
        }
        for (auto &v : p)
        {
            v /= z;
        }
        BPost o;
        double best = -1;
        for (int ke : KS)
        {
            for (int xi = 0; xi < NX; xi++)
            {
                double m = 0;
                for (int dx = -2; dx <= 2; dx++)
                {
                    if (xi + dx >= 0 && xi + dx < NX)
                    {
                        m += p[ke * NX + xi + dx];
                    }
                }
                // centre on the window's best point: largest mass, then the largest single cell
                if (m > best + 1e-12 || (std::abs(m - best) <= 1e-12 && p[ke * NX + xi] > p[o.ke * NX + o.x - XL]))
                {
                    best = m, o.ke = ke, o.x = xi + XL;
                }
            }
        }
        int xs = o.x; // x* = the single most likely X of that Kenji near the window centre
        for (int dx = -2; dx <= 2; dx++)
        {
            int xi = o.x - XL + dx;
            if (xi >= 0 && xi < NX && p[o.ke * NX + xi] > p[o.ke * NX + xs - XL])
            {
                xs = xi + XL;
            }
        }
        o.x = xs;
        for (int xi = 0; xi < NX; xi++)
        {
            o.kmass += p[o.ke * NX + xi];
        }
        o.mass = p[o.ke * NX + xs - XL]; // BWIN 0
        double zr = 0;
        std::array<double, 5> pr {};
        for (int j = 0; j < 5; j++)
        {
            int xi = xs - XL + RS[j];
            pr[j] = (xi >= 0 && xi < NX) ? p[o.ke * NX + xi] : 0;
            zr += pr[j];
        }
        for (int j = 0; j < 5; j++)
        {
            rPri[j] = 0.95 * (zr > 0 ? pr[j] / zr : 0.2) + 0.05 * (j == 2 ? .8 : std::abs(RS[j]) == 1 ? .08 : .02);
        }
        return o;
    }

    void CelebiFlow::fixBand(CalOutcome &r) const
    {
        if (!r.band)
        {
            return;
        }
        std::vector<BandObs> obs;
        for (std::size_t i = 0; i < att.size(); i++)
        {
            int t = std::stoi(att[i].ingame.substr(0, 2)) * 60 + std::stoi(att[i].ingame.substr(3, 2));
            obs.push_back({ r.carries[i], t % 60, att[i].reset });
        }
        r.band = bandAdvice2(obs, timerMs, resetSecond);
    }

    void CelebiFlow::roundBegin()
    {
        att.clear();
        calT.clear();
        want = BMIN;
        rule = 'A';
        last.reset();
    }

    void CelebiFlow::startCalibration(bool recal)
    {
        phase = Phase::Calibrate;
        stage = Stage::RoundA;
        firstW = recal ? resetSecond : FLOW_W1;
        resetSecond = firstW;
        roundBegin();
    }

    void CelebiFlow::startHunt(const CalOutcome &r)
    {
        phase = Phase::Hunt;
        kenji = r.verdict.best.kenji;
        calX = r.verdict.best.X;
        moved = 0;
        huntRule = r.band ? r.band->rule : 'A';
        hist.clear();
        gmis.clear();
        calibrations++;
    }

    void CelebiFlow::recalibrate()
    {
        recalibrations++;
        timerMs = timerFor(timerMs, calX, moved);
        startCalibration(true);
    }

    namespace
    {
        bool has3(const std::optional<CalOutcome> &r)
        {
            if (!r || r->rank.empty())
            {
                return false;
            }
            const auto &c = r->verdict.best.carries;
            return std::find(c.begin(), c.end(), 3) != c.end();
        }
    }

    void CelebiFlow::roundAccepted(const CalOutcome &r)
    {
        // TWOSEC 6: a 3-carry in round 1's fit at 20 s => the save's seconds carry is late (Os >= 34 likely) => hunt at 8 s
        if (stage == Stage::RoundA && firstW == FLOW_W1 && has3(last))
        {
            resetSecond = FLOW_W2;
        }
        startHunt(r);
    }

    void CelebiFlow::roundEnded(Outcome &o)
    {
        o.newRound = true;
        if (stage == Stage::RoundA && firstW == FLOW_W1 && has3(last)) // a round at 8 s
        {
            stage = Stage::RoundB;
            resetSecond = FLOW_W2;
            roundBegin();
            return;
        }
        timerMs += framesToMs(SHIFT); // New Round: timer +5 frames, at the same reset second
        stage = Stage::Free;
        roundBegin();
    }

    void CelebiFlow::evaluate(Outcome &o)
    {
        CalOutcome r = calibrate(nullptr, T->plan, T->v, att, 3, timerMs, const_cast<GridCache &>(T->cal));
        fixBand(r);
        if (!r.rank.empty())
        {
            const int N = static_cast<int>(att.size());
            BPost bp = bcalPost(att);
            bool rival = false;
            for (const Fit &q : r.rank)
            {
                if ((q.kenji != bp.ke || std::abs(q.X - bp.x) > 2) && q.explained > N - BAGREE)
                {
                    rival = true;
                    break;
                }
            }
            if (N >= BMIN && bp.mass >= BCAL && bp.kmass >= BKEN && !rival)
            {
                Fit f = r.rank[0];
                f.kenji = bp.ke, f.X = bp.x, f.explained = N;
                std::set<int> un;
                r.carries.clear();
                for (const auto &a : att)
                {
                    std::set<int> ks;
                    const auto &cands = dvCands(a.stats);
                    int hh = std::stoi(a.ingame.substr(0, 2));
                    for (int k = 0; k < 4; k++)
                    {
                        for (int x = bp.x - 2; x <= bp.x + 2 && !ks.contains(k); x++)
                        {
                            auto it = T->cal.find(key4("g_%d_%d_%02d_%+03d", bp.ke, k, hh, x));
                            if (it == T->cal.end())
                            {
                                continue;
                            }
                            for (auto d : it->second.dv)
                            {
                                if (cands.contains(d))
                                {
                                    ks.insert(k);
                                    break;
                                }
                            }
                        }
                    }
                    r.carries.push_back(ks);
                    un.insert(ks.begin(), ks.end());
                }
                f.carries.assign(un.begin(), un.end());
                for (const Fit &q : r.rank) // the core's carry set of its best fit at this Kenji / X +-2 (the TWOSEC 6 trigger reads it)
                {
                    if (q.kenji == bp.ke && std::abs(q.X - bp.x) <= 2)
                    {
                        f.carries = q.carries;
                        break;
                    }
                }
                r.verdict.best = f, r.verdict.accepted = true, r.state = CalState::Accepted;
                r.band.reset();
            }
            else if (N < MAX_ATT)
            {
                r.state = CalState::NeedMore;
                r.band.reset();
            }
        }
        if (stage != Stage::Free)
        {
            last = r;
        }
        if (r.state == CalState::Accepted)
        {
            if (r.band && r.band->confirm)
            {
                rule = 'B';
                want = att.size() + 2;
                return;
            }
            if (r.band && r.band->more)
            {
                want = att.size() + 2;
                return;
            }
            learnCal(r);
            o.accepted = true;
            roundAccepted(r);
            return;
        }
        if (r.state == CalState::AddTwo)
        {
            want = att.size() + 2;
            return;
        }
        if (r.state == CalState::ShiftTimer)
        {
            if (stage != Stage::Free)
            {
                roundEnded(o);
                return;
            }
            timerMs += framesToMs(SHIFT); // New Round: timer +5 frames, 6 new attempts
            att.clear();
            calT.clear();
            want = MIN_ATT;
            rule = 'A';
            o.newRound = true;
            return;
        }
        want = att.size() + 1; // NeedMore: one more at a time
    }

    int CelebiFlow::lresetChoice() const
    {
        if (lw.empty())
        {
            return resetSecond;
        }
        std::array<double, 60> po {};
        double mx = *std::max_element(lw.begin(), lw.end());
        for (int oh = 0; oh < 5; oh++)
        {
            for (int om = 0; om < 60; om++)
            {
                for (int os = 0; os < 60; os++)
                {
                    po[os] += std::exp(lw[hIdx(oh, om, os)] - mx);
                }
            }
        }
        auto risk = [&](int Wc) {
            double q = 0;
            for (int os = 0; os < 60; os++)
            {
                q += po[os] * riskyAt(Wc, os);
            }
            return q;
        };
        int bestW = resetSecond;
        double br = risk(resetSecond);
        for (int Wc : { FLOW_W1, FLOW_W2 })
        {
            if (double q = risk(Wc); q < br - 1e-9 * (1 + br))
            {
                br = q, bestW = Wc;
            }
        }
        return bestW;
    }

    CelebiFlow::HuntPlan CelebiFlow::huntPlan(int tmin) const
    {
        HuntPlan hp;
        Next &n = hp.n;
        n.rule = huntRule;
        int W = huntRule == 'B' ? 1 : lresetChoice();
        n.resetSecond = W;
        hp.Tn = tmin * 60.0 + W + FLOW_DELAY + FLOW_READ;
        const int hour = tmin / 60 == 0 ? 1 : tmin / 60, minute = tmin % 60; // decision 34 (c)
        auto setupOf = [&](int kk) -> const PackSetup * {
            if (!carryRepNear(hour, minute, kk)) // huntSetup's check (the class can't occur at this clock)
            {
                return nullptr;
            }
            return T->setup(kenji, kk, tmin < 60);
        };
        auto p = countPosterior(hp.Tn);
        int best = -1;
        double bs = -1;
        for (int kk = 0; kk < 4; kk++)
        {
            const PackSetup *q = setupOf(kk);
            if (!q || q->status != "ok")
            {
                continue;
            }
            if (p[kk] > bs)
            {
                bs = p[kk], best = kk;
            }
        }
        if (best < 0)
        {
            n.ask = Ask::Wait;
            n.why = "no setup";
            return hp;
        }
        const PackSetup *ps = setupOf(best);
        n.kenji = std::min(kenji, 2);
        n.k = best;
        n.setup = ps;
        if (T->itSkip && best == 2 && tmin / 60 >= 1 && tmin % 60 < SKIPK2) // decision 57 (IT)
        {
            n.ask = Ask::Wait;
            n.why = "count 2 at :00-:09";
            return hp;
        }
        hp.histKey = best + (ps->clock != "02:30" ? 10 : 0);
        hp.rt = T->rates(*ps);
        const auto &rt = *hp.rt;
        static const std::vector<HuntAttempt> none;
        auto hit = hist.find(hp.histKey);
        const auto &ha = hit == hist.end() ? none : hit->second;
        // HPOL 2: the core's switch rule with the residual prior rPri
        JointPosterior jp;
        for (int j = 0; j < 5; j++)
        {
            for (int F = 0; F < 60; F++)
            {
                jp.post[j * 60 + F] = rPri[j] / 60;
            }
        }
        for (const auto &o : ha)
        {
            std::array<double, 300> Lk {};
            bool h = false;
            for (auto cd : dvCands(o.stats))
            {
                auto it = rt.lik[o.plan - 1].find(cd);
                if (it == rt.lik[o.plan - 1].end())
                {
                    continue;
                }
                h = true;
                for (int x = 0; x < 300; x++)
                {
                    Lk[x] += it->second[x];
                }
            }
            jp.misfit.push_back(!h);
            double z = 0;
            for (int j = 0; j < 5; j++)
            {
                int si = RS[j] - o.timerMoved + 2;
                for (int F = 0; F < 60; F++)
                {
                    double ls = (si >= 0 && si < 5) ? Lk[si * 60 + F] : 0.0;
                    z += jp.post[j * 60 + F] *= (1 - 1e-4) * ls + 1e-4 / 65536;
                }
            }
            for (auto &v : jp.post)
            {
                v /= z;
            }
        }
        int on = ha.empty() ? 0 : ha.back().plan - 1, c = ha.empty() ? 0 : ha.back().timerMoved, mis = 0;
        for (std::size_t i = jp.misfit.size() >= 3 ? jp.misfit.size() - 3 : 0; i < jp.misfit.size(); i++)
        {
            mis += jp.misfit[i];
        }
        SwitchAdvice a = jointAdvise(jp, rt.S1, rt.S2, on, c);
        int ri = static_cast<int>(std::max_element(a.pr.begin(), a.pr.end()) - a.pr.begin());
        a.move = (RS[ri] != c && a.pr[ri] > HTHETA) ? RS[ri] - c : 0;
        if (mis >= MISFITN)
        {
            n.ask = Ask::Recalibrate;
            return hp;
        }
        if (a.advice == "re-save")
        {
            n.ask = Ask::Resave;
            return hp;
        }
        n.ask = Ask::Hunt;
        n.move = a.move;
        n.plan = (a.advice == "stay on plan 2" || a.advice == "switch to plan 2") ? 2 : 1;
        n.timerMs = timerFor(timerMs, calX, moved + a.move);
        return hp;
    }

    CelebiFlow::Next CelebiFlow::peek(int tmin) const
    {
        Next n;
        if (phase == Phase::Shiny)
        {
            n.ask = Ask::Done;
            return n;
        }
        if (tmin >= FLOW_NIGHT_END)
        {
            n.ask = Ask::NightOver;
            return n;
        }
        if (phase == Phase::Calibrate)
        {
            n.ask = Ask::Calibrate;
            n.rule = rule;
            n.resetSecond = rule == 'B' ? 1 : resetSecond;
            n.timerMs = timerMs;
            return n;
        }
        return huntPlan(tmin).n;
    }

    CelebiFlow::Outcome CelebiFlow::add(int tmin, const std::array<int, 6> &stats)
    {
        Outcome o;
        Next n = peek(tmin);
        if (n.ask != Ask::Calibrate && n.ask != Ask::Hunt)
        {
            throw std::logic_error("CelebiFlow::add: no attempt is asked at this minute");
        }
        log.push_back({ { "e", "att" }, { "t", tmin }, { "s", stats } });
        if (shinyStats(stats)) // first, on every attempt (calibration ones included)
        {
            phase = Phase::Shiny;
            o.shiny = true;
            return o;
        }
        if (phase == Phase::Calibrate)
        {
            Attempt a;
            a.reset = rule;
            a.stats = stats;
            a.ingame = flowLabel(tmin);
            att.push_back(a);
            calT.push_back(tmin * 60.0 + (rule == 'B' ? 1.0 : resetSecond) + FLOW_DELAY + FLOW_READ);
            auto fits = attemptsFit(att, T->cal, T->flag);
            if (fits.back() == false) // "No Celebi fits these stats": left out
            {
                att.pop_back();
                calT.pop_back();
                o.leftOut = true;
                return o;
            }
            if (calibrationTodo(T->plan, T->v, att, 3, T->cal) > 0)
            {
                throw std::runtime_error("the pack misses calibration grids for this attempt");
            }
            if (att.size() >= want)
            {
                evaluate(o);
            }
            return o;
        }
        HuntPlan hp = huntPlan(tmin);
        if (huntRule != 'B')
        {
            resetSecond = hp.n.resetSecond; // LRESET
        }
        moved += hp.n.move;
        bool fit = false;
        for (auto cc : dvCands(stats))
        {
            fit |= hp.rt->dvs[hp.n.plan - 1].contains(cc);
        }
        learnHunt(hp.Tn, hp.n.k, fit);
        gmis.push_back(!fit);
        if (static_cast<int>(gmis.size()) > MISRECN)
        {
            gmis.pop_front();
        }
        if (std::count(gmis.begin(), gmis.end(), 1) >= MISRECK) // decision 60: 3 of the last 4 fit no plan DV
        {
            recalibrate();
            o.recalibrate = true;
            return o;
        }
        if (!fit && countPosterior(hp.Tn)[hp.n.k] < 0.5) // LHIST: put on a count change, not a misfit of the setup
        {
            return o;
        }
        HuntAttempt x;
        x.plan = hp.n.plan;
        x.stats = stats;
        x.timerMoved = moved;
        hist[hp.histKey].push_back(x);
        return o;
    }

    void CelebiFlow::acknowledge(int tmin)
    {
        if (peek(tmin).ask != Ask::Recalibrate)
        {
            throw std::logic_error("CelebiFlow::acknowledge: no recalibration is asked at this minute");
        }
        log.push_back({ { "e", "ack" }, { "t", tmin } });
        if (huntRule != 'B')
        {
            resetSecond = lresetChoice();
        }
        recalibrate();
    }

    void CelebiFlow::resaved(int tmin)
    {
        log.push_back({ { "e", "resave" }, { "t", tmin } });
        if (phase == Phase::Hunt && huntRule != 'B')
        {
            resetSecond = lresetChoice();
        }
        hist.clear();
        resaves++;
        if (!keepKenji)
        {
            kenji = 2;
        }
    }

    std::optional<CelebiFlow> CelebiFlow::replay(std::shared_ptr<const FlowTables> t, int timer, const json &events)
    {
        CelebiFlow f(std::move(t), timer);
        try
        {
            for (const auto &e : events)
            {
                std::string k = e.at("e");
                int tmin = e.at("t");
                if (k == "att")
                {
                    f.add(tmin, e.at("s").get<std::array<int, 6>>());
                }
                else if (k == "ack")
                {
                    f.acknowledge(tmin);
                }
                else if (k == "resave")
                {
                    f.resaved(tmin);
                }
            }
        } catch (const std::exception &)
        {
            return std::nullopt;
        }
        return f;
    }
}
