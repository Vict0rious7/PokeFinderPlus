/*
 * PokeFinderPlus: new file. Gen 2 TID tables tests (see TidTablesTest.hpp). Golden values: the research tables
 * (set60_<lang>_S<i>.json, t2b/<lang>_<k>.json) read in Python, independent of the packer and of this loader.
 *
 * Copyright (C) 2026 Vict0rious7. GPL-3.0-or-later (see LICENSE).
 */

#include "TidTablesTest.hpp"
#include <Core/Gen2/TidTables.hpp>
#include <QFile>
#include <QTest>
#include <cstdlib>

using namespace Gen2;

namespace
{
    const TidTables &tables()
    {
        static TidTables t = [] {
            TidTables out;
            QFile f(POKEFINDERPLUS_TID_TABLES);
            if (f.open(QIODevice::ReadOnly))
            {
                QByteArray b = f.readAll();
                out.load(reinterpret_cast<const std::uint8_t *>(b.constData()), b.size());
            }
            return out;
        }();
        return t;
    }

    int settingIndex(const std::vector<TidSetting> &s, const QString &kind, int k)
    {
        for (std::size_t i = 0; i < s.size(); i++)
        {
            if ((kind == "T2" && s[i].kind == 2 && s[i].first == k)
                || (kind != "T2" && s[i].kind != 2 && QString("S%1").arg(s[i].index) == kind))
            {
                return static_cast<int>(i);
            }
        }
        return -1;
    }

    int tidAtPoll(const TidSetting &s, std::uint32_t poll)
    {
        if (poll < s.p0 || (poll - s.p0) % TidTables::PERIOD != 0 || (poll - s.p0) / TidTables::PERIOD >= s.count)
        {
            return -1;
        }
        return s.tids[(poll - s.p0) / TidTables::PERIOD];
    }
}

void TidTablesTest::loads()
{
    QVERIFY(tables().loaded());
    QCOMPARE(tables().languages(), (std::vector<std::string> { "fr", "de", "it", "es", "en", "jp" }));
    for (const auto &l : tables().languages())
    {
        const auto &s = tables().settings(l);
        QCOMPARE(s.size(), 12u + 376u);
        for (int i = 0; i < 12; i++)
        {
            QCOMPARE(s[i].kind, i == 0 ? 0 : 1);
            QCOMPARE(s[i].index, i);
            QCOMPARE(s[i].count, 53848u); // 60 min of polls
        }
        for (int i = 12; i < 388; i++)
        {
            QCOMPARE(s[i].kind, 2);
            QCOMPARE(int(s[i].first), 219 + i - 12);
            QCOMPARE(s[i].count, 1795u); // 120 s of polls
        }
    }
    // the S2 window starts at 615 (2026-11-29 correction); S1 is the only narrow window
    const auto &fr = tables().settings("fr");
    QCOMPARE(int(fr[2].first), 615);
    QCOMPARE(fr[1].precision(), TidPrecision::NarrowWindow);
    QCOMPARE(fr[0].precision(), TidPrecision::NewGameOnly);
    QCOMPARE(fr[5].precision(), TidPrecision::WideWindow);
    QCOMPARE(fr[12].precision(), TidPrecision::TwoFramePerfect);
    QCOMPARE(fr[12].name(), std::string("Frame 219"));
    QVERIFY(tables().settings("xx").empty());
}

void TidTablesTest::rejectsBadFiles()
{
    TidTables t;
    std::string error;
    const std::uint8_t junk[16] = { 'P', 'K', 'M', 'N' };
    QVERIFY(!t.load(junk, sizeof(junk), &error));
    QVERIFY(!error.empty());
    QFile f(POKEFINDERPLUS_TID_TABLES);
    QVERIFY(f.open(QIODevice::ReadOnly));
    QByteArray b = f.readAll();
    QVERIFY(!t.load(reinterpret_cast<const std::uint8_t *>(b.constData()), b.size() / 2, &error)); // truncated
    QVERIFY(!t.loaded());
}

void TidTablesTest::goldens_data()
{
    QTest::addColumn<QString>("lang");
    QTest::addColumn<QString>("kind");
    QTest::addColumn<int>("k");
    QTest::addColumn<int>("index");
    QTest::addColumn<int>("tid");
    struct G
    {
        const char *lang;
        int tids[7];
    };
    // table index checks: S0 #200 (FR poll 1146), S4 #150 (1765), S1 #1227 (5638), S11 #53000, frame 400 #120 (1008),
    // frame 219 #0 (347), frame 594 #1794 (7898)
    const G golden[]
        = { { "fr", { 41282, 28228, 12345, 17645, 8260, 44595, 27233 } }, { "de", { 41282, 28228, 12345, 54331, 8260, 44595, 27233 } },
            { "it", { 63011, 16964, 12545, 17417, 8297, 40007, 12698 } }, { "es", { 41282, 28228, 12345, 17645, 8260, 44595, 27233 } },
            { "en", { 41282, 28228, 12345, 17916, 8516, 44595, 27233 } }, { "jp", { 25103, 42087, 46078, 42283, 48211, 27139, 32465 } } };
    const char *kinds[] = { "S0", "S4", "S1", "S11", "T2", "T2", "T2" };
    const int ks[] = { 0, 0, 0, 0, 400, 219, 594 };
    const int index[] = { 200, 150, 1227, 53000, 120, 0, 1794 };
    for (const auto &g : golden)
    {
        for (int i = 0; i < 7; i++)
        {
            QTest::newRow(QString("%1 %2 %3").arg(g.lang, kinds[i]).arg(ks[i]).toUtf8())
                << QString(g.lang) << QString(kinds[i]) << ks[i] << index[i] << g.tids[i];
        }
    }
}

void TidTablesTest::goldens()
{
    QFETCH(QString, lang);
    QFETCH(QString, kind);
    QFETCH(int, k);
    QFETCH(int, index);
    QFETCH(int, tid);
    const auto &s = tables().settings(lang.toStdString());
    int i = settingIndex(s, kind, k);
    QVERIFY(i >= 0);
    QCOMPARE(int(s[i].tids[index]), tid);
    // first polls: S0 346 (JP 347), frame k at k + 128 (JP k + 129)
    const bool jp = lang == "jp";
    if (kind == "S0")
    {
        QCOMPARE(s[i].p0, jp ? 347u : 346u);
    }
    if (kind == "T2")
    {
        QCOMPARE(int(s[i].p0), k + (jp ? 129 : 128));
    }
}

void TidTablesTest::coverage_data()
{
    QTest::addColumn<QString>("lang");
    QTest::addColumn<int>("onePress");
    QTest::addColumn<int>("s0");
    QTest::addColumn<int>("windows");
    QTest::addColumn<int>("exact");
    // one-press coverage (S0-S11, 60 min) and the number of plans for TID 12345 per kind, from the Python tables
    QTest::newRow("fr") << "fr" << 65532 << 1 << 11 << 17;
    QTest::newRow("de") << "de" << 65534 << 1 << 10 << 16;
    QTest::newRow("it") << "it" << 65531 << 0 << 13 << 17;
    QTest::newRow("es") << "es" << 65532 << 1 << 11 << 17;
    QTest::newRow("en") << "en" << 65533 << 1 << 9 << 20;
    QTest::newRow("jp") << "jp" << 65531 << 0 << 8 << 11;
}

void TidTablesTest::coverage()
{
    QFETCH(QString, lang);
    QFETCH(int, onePress);
    QFETCH(int, s0);
    QFETCH(int, windows);
    QFETCH(int, exact);
    const auto &s = tables().settings(lang.toStdString());
    std::bitset<65536> one, all;
    for (const auto &set : s)
    {
        for (std::uint32_t i = 0; i < set.count; i++)
        {
            all.set(set.tids[i]);
            if (set.kind != 2)
            {
                one.set(set.tids[i]);
            }
        }
    }
    QCOMPARE(int(all.count()), 65536); // every TID has a plan (2026-11-29)
    QCOMPARE(int(one.count()), onePress);

    std::bitset<65536> want;
    want.set(12345);
    auto plans = tables().search(lang.toStdString(), want, 1e9);
    int n[3] = {};
    for (const auto &p : plans)
    {
        QCOMPARE(int(p.tid), 12345);
        QCOMPARE(tidAtPoll(s[p.setting], p.poll), 12345);
        n[s[p.setting].kind]++;
    }
    QCOMPARE(n[0], s0);
    QCOMPARE(n[1], windows);
    QCOMPARE(n[2], exact);
    // class filter: exact frames only
    auto exactOnly = tables().search(lang.toStdString(), want, 1e9, 1u << int(TidPrecision::TwoFramePerfect));
    QCOMPARE(int(exactOnly.size()), exact);
}

void TidTablesTest::searchOrder()
{
    std::bitset<65536> want;
    want.set(12345);
    const auto &s = tables().settings("fr");
    auto plans = tables().search("fr", want, 1e9);
    QVERIFY(plans.size() > 1);
    for (std::size_t i = 1; i < plans.size(); i++)
    {
        auto a = s[plans[i - 1].setting].precision(), b = s[plans[i].setting].precision();
        QVERIFY(a < b || (a == b && plans[i - 1].poll <= plans[i].poll));
    }
    // FR 12345 (research example): S1 at NEW GAME poll 5638 (94.20 s); frame 462 at poll 674 (11.23 s)
    bool s1 = false, f462 = false;
    for (const auto &p : plans)
    {
        s1 |= s[p.setting].name() == "S1" && p.poll == 5638;
        f462 |= s[p.setting].name() == "Frame 462" && p.poll == 674;
    }
    QVERIFY(s1);
    QVERIFY(f462);
    QCOMPARE(QString::number(TidTables::seconds(TidTables::aimFrame(5638)), 'f', 3), QString("94.198"));
    // time limit: the 94 s plan is out at 90 s
    auto quick = tables().search("fr", want, 90);
    for (const auto &p : quick)
    {
        QVERIFY(TidTables::seconds(TidTables::aimFrame(p.poll)) <= 90);
    }
    QVERIFY(quick.size() < plans.size());
}

void TidTablesTest::pressWindow()
{
    // a press read in frames poll-3..poll is taken at poll; poll-4 is the previous poll
    const auto &s0 = tables().settings("fr")[0];
    QCOMPARE(s0.tidForPress(1146), 41282);
    QCOMPARE(s0.tidForPress(1143), 41282);
    QCOMPARE(s0.tidForPress(1142), 39427); // research card: one poll early
    QCOMPARE(s0.tidForPress(1147), 33958); // one poll late
    QCOMPARE(s0.tidForPress(0), int(s0.tids[0]));
    QCOMPARE(s0.tidForPress(s0.lastPoll() + 1), -1);
}

void TidTablesTest::browse()
{
    auto rows = tables().browse("fr", 0, 10, 11.5);
    QCOMPARE(int(rows.size()), 23); // research tool: 23 IDs from 10.028 s to 11.499 s
    QCOMPARE(int(rows.front().tid), 55190);
    QCOMPARE(rows.front().poll, 602u);
    QCOMPARE(int(rows.back().tid), 24353);
    QVERIFY(tables().browse("fr", 999, 0, 10).empty());
}

void TidTablesTest::phases()
{
    // PokeTimerPlus phases, beeps 12 frames before each press (as the Celebi window)
    const auto &fr = tables().settings("fr");
    int k545 = settingIndex(fr, "T2", 545);
    QCOMPARE(TidTables::phases(fr[k545], 789), (std::vector<int> { 533, 242 })); // FR 6969: press 545, NEW GAME 787
    QCOMPARE(TidTables::phases(fr[0], 1146), (std::vector<int> { 1132 })); // hold A from Reset: one phase
    QCOMPARE(TidTables::phases(fr[2], 1000), (std::vector<int> { 647 - 12, 998 - 647 })); // window 615-680: centre 647
}

void TidTablesTest::finder()
{
    // Victor 2026-11-29: plan FR 6969 (frame 545, NEW GAME 787) typed as phases 545 / 787 -> TID 38908. The finder
    // explains it: first press at 554 (+9), NEW GAME at 1339-1342 (545 + 787 = 1332, +9 late on both presses)
    const auto &fr = tables().settings("fr");
    auto m = tables().find("fr", 38908, 545, 787, 60);
    QVERIFY(!m.empty());
    QCOMPARE(fr[m[0].setting].name(), std::string("Frame 554"));
    QCOMPARE(m[0].poll, 1342u);
    QCOMPARE(m[0].firstOffset, 9);
    QCOMPARE(m[0].newGameOffset, 1339 - 787);
    for (std::size_t i = 1; i < m.size(); i++)
    {
        QVERIFY(std::abs(m[i - 1].firstOffset) + std::abs(m[i - 1].newGameOffset)
                <= std::abs(m[i].firstOffset) + std::abs(m[i].newGameOffset));
    }
    // the plan itself is found with offsets 0
    auto self = tables().find("fr", 6969, 545, 787, 0);
    QVERIFY(!self.empty());
    QCOMPARE(fr[self[0].setting].name(), std::string("Frame 545"));
    QCOMPARE(self[0].poll, 789u);
    QCOMPARE(self[0].newGameOffset, 0);
    // a press inside a window counts as offset 0 for that window
    auto win = tables().find("fr", fr[2].tids[10], 650, fr[2].p0 + 40 - 2, 0);
    QVERIFY(!win.empty());
    QCOMPARE(int(win[0].setting), 2);
    QCOMPARE(win[0].firstOffset, 0);
}
