/*
 * PokeFinderPlus: new file (see CelebiFlowTest.hpp).
 *
 * Copyright (C) 2026 Vict0rious7. GPL-3.0-or-later (see LICENSE).
 */

#include "CelebiFlowTest.hpp"
#include <Core/Gen2/CelebiFlow.hpp>
#include <QTest>
#include <filesystem>
#include <fstream>

using namespace Gen2;
using json = nlohmann::json;
namespace fs = std::filesystem;

namespace
{
    std::shared_ptr<FlowTables> frTables()
    {
        QString dirs = qEnvironmentVariable("POKEFINDERPLUS_GEN2_PACK");
        for (const QString &d : dirs.split(':', Qt::SkipEmptyParts))
        {
            std::ifstream mf(fs::path(d.toStdString()) / "manifest.json");
            if (!mf.good())
            {
                continue;
            }
            json m = json::parse(mf);
            if (m.value("lang", "") != "fr" || m["pipeline"]["calibration"].value("kenji", json::array()).size() != 3)
            {
                continue;
            }
            Visible v;
            v.raikou = v.entei = true;
            auto [p, err] = loadPack(d.toStdString(), v);
            if (p)
            {
                return FlowTables::fromPack(*p, v);
            }
        }
        return nullptr;
    }

    // Victor's FR round 2, 2026-11-30 (in-game minute, stats), 1,594 ms, 20 s reset
    const std::vector<std::pair<int, std::array<int, 6>>> ROUND2 = { { 30, { 108, 69, 72, 69, 69, 72 } },
                                                                     { 32, { 109, 65, 72, 70, 70, 69 } },
                                                                     { 34, { 101, 69, 73, 69, 69, 72 } },
                                                                     { 36, { 106, 65, 72, 69, 69, 69 } } };
}

void CelebiFlowTest::victorRound2()
{
    auto T = frTables();
    if (!T)
    {
        QSKIP("POKEFINDERPLUS_GEN2_PACK has no final-farm FR pack");
    }
    CelebiFlow f(T, 1594);
    for (std::size_t i = 0; i < ROUND2.size(); i++)
    {
        auto [t, s] = ROUND2[i];
        CelebiFlow::Next n = f.peek(t);
        QVERIFY(n.ask == CelebiFlow::Ask::Calibrate);
        QCOMPARE(n.resetSecond, 20);
        QCOMPARE(n.timerMs, 1594);
        auto o = f.add(t, s);
        QVERIFY(!o.leftOut);
        QCOMPARE(o.accepted, i + 1 == ROUND2.size());
    }
    QVERIFY(f.hunting());
    QCOMPARE(f.calibrationKenji(), 1);
    QCOMPARE(f.huntTimer(), 1527);
    CelebiFlow::Next n = f.peek(38);
    QVERIFY(n.ask == CelebiFlow::Ask::Hunt);
    QCOMPARE(n.timerMs, 1527);
    QVERIFY(n.setup && n.setup->kenji == 1 && n.setup->status == "ok");
    // a calibration-plan Celebi in the hunt fits no plan: three of the last four => recalibrate (decision 60)
    f.add(38, { 101, 72, 67, 71, 71, 74 });
    f.add(40, { 107, 74, 66, 71, 71, 66 });
    auto o = f.add(42, { 101, 67, 73, 69, 69, 68 });
    QVERIFY(o.recalibrate);
    QVERIFY(!f.hunting());
    QCOMPARE(f.timer(), 1527);
    // a typo (no Celebi of the calibration plan has these stats) is left out
    auto l = f.add(44, { 107, 69, 72, 68, 68, 69 });
    QVERIFY(l.leftOut);
    QCOMPARE(f.attemptsInRound(), 0);
}

void CelebiFlowTest::replayAndPeek()
{
    auto T = frTables();
    if (!T)
    {
        QSKIP("POKEFINDERPLUS_GEN2_PACK has no final-farm FR pack");
    }
    CelebiFlow f(T, 1594);
    for (auto [t, s] : ROUND2)
    {
        f.add(t, s);
    }
    int before = f.peek(50).timerMs;
    for (int t = 0; t < FLOW_NIGHT_END; t++) // peek at every minute changes nothing
    {
        f.peek(t);
    }
    QCOMPARE(f.peek(50).timerMs, before);
    f.add(38, { 101, 72, 67, 71, 71, 74 });
    if (f.peek(41).ask == CelebiFlow::Ask::Resave)
    {
        f.resaved(41);
    }
    auto g = CelebiFlow::replay(T, 1594, f.events());
    QVERIFY(g.has_value());
    for (int t : { 0, 15, 41, 75, 130, 200, 239 })
    {
        CelebiFlow::Next a = f.peek(t), b = g->peek(t);
        QVERIFY(a.ask == b.ask);
        QCOMPARE(a.resetSecond, b.resetSecond);
        QCOMPARE(a.timerMs, b.timerMs);
        QCOMPARE(a.k, b.k);
        QCOMPARE(a.plan, b.plan);
    }
    QVERIFY(f.peek(FLOW_NIGHT_END).ask == CelebiFlow::Ask::NightOver);
}

void CelebiFlowTest::shinyOnEveryAttempt()
{
    auto T = frTables();
    if (!T)
    {
        QSKIP("POKEFINDERPLUS_GEN2_PACK has no final-farm FR pack");
    }
    const std::array<int, 6> SURE = { 104, 74, 71, 71, 71, 71 }; // FAAA: only a shiny has these stats
    const std::array<int, 6> TWIN = { 100, 66, 71, 71, 71, 71 }; // 2AAA (shiny) or 2AAB (not): the player tells
    auto ends = [&](CelebiFlow f, int t) {
        auto o = f.add(t, SURE);
        QVERIFY(o.shiny);
        QVERIFY(f.shiny());
        QVERIFY(f.peek(t + 2).ask == CelebiFlow::Ask::Done);
        auto g = CelebiFlow::replay(T, 1594, f.events());
        QVERIFY(g.has_value() && g->shiny());
    };
    // calibration: the night's first attempt, and one inside a round
    CelebiFlow f(T, 1594);
    ends(f, 30);
    f.add(ROUND2[0].first, ROUND2[0].second);
    f.add(ROUND2[1].first, ROUND2[1].second);
    QVERIFY(f.peek(34).ask == CelebiFlow::Ask::Calibrate);
    ends(f, 34);
    // the hunt
    f.add(ROUND2[2].first, ROUND2[2].second);
    f.add(ROUND2[3].first, ROUND2[3].second);
    QVERIFY(f.peek(38).ask == CelebiFlow::Ask::Hunt);
    ends(f, 38);
    // the calibration after a recalibration
    f.add(38, { 101, 72, 67, 71, 71, 74 });
    f.add(40, { 107, 74, 66, 71, 71, 66 });
    QVERIFY(f.add(42, { 101, 67, 73, 69, 69, 68 }).recalibrate);
    QVERIFY(f.peek(44).ask == CelebiFlow::Ask::Calibrate);
    ends(f, 44);
    // stats a non-shiny shares: an ordinary attempt
    QVERIFY(!f.add(44, TWIN).shiny);
    QVERIFY(!f.shiny());
}
