/*
 * PokeFinderPlus: new file (see CelebiPackTest.hpp).
 *
 * Copyright (C) 2026 Vict0rious7. GPL-3.0-or-later (see LICENSE).
 */

#include "CelebiPackTest.hpp"
#include <Core/Gen2/CelebiPack.hpp>
#include <Core/Gen2/CelebiTool.hpp>
#include <Core/Gen2/VcInputs.hpp>
#include <QTemporaryDir>
#include <QTest>
#include <filesystem>
#include <fstream>
#include <iterator>

using namespace Gen2;
using json = nlohmann::json;
namespace fs = std::filesystem;

namespace
{
    std::string sha1Of(const fs::path &p)
    {
        std::ifstream f(p, std::ios::binary);
        Bytes b(std::istreambuf_iterator<char>(f), {});
        return sha1Hex(b);
    }

    Visible standard()
    {
        Visible v;
        v.textSpeed = TextSpeed::Fast;
        v.stereo = false;
        v.frame = 1;
        return v;
    }

    /// A one-variant pack (r00) with a known core and pipeline; returns its manifest.
    json makePack(const fs::path &dir)
    {
        fs::create_directories(dir / "r00");
        json plan { { "lang", "fr" },
                    { "events", json::array({ json::array({ 0, 5, 1 }) }) },
                    { "presses", json::array({ { { "earliest", 1350 }, { "final_min", 1351 } } }) },
                    { "final_min", 1351 } };
        std::ofstream(dir / "r00" / "plan.json") << plan.dump();
        GridCache cal, flag, sw;
        Grid g;
        g.X = 0;
        g.D = 3;
        g.dv.assign(343, 0x1234);
        cal["g_1_0_02_+00"] = g;
        flag["g_1_1_02_+00"] = g;
        sw["f_0_00"] = g;
        saveGrids((dir / "r00" / "cal.grids").string(), cal);
        saveGrids((dir / "r00" / "flag.grids").string(), flag);
        saveGrids((dir / "r00" / "switch_ke1_k0.grids").string(), sw);
        json hit { { "d6", 0 },
                   { "dyes", -1 },
                   { "final", 2309 },
                   { "rtc", { 30, 30, 2, 117, 0 } },
                   { "enemy", "fb00000000002aaa" },
                   { "F_ok", { 1, 2, 3 } },
                   { "s_ok", json::array() } };
        json setups = json::array({ { { "kenji", 1 },
                                      { "k", 0 },
                                      { "status", "ok" },
                                      { "D_search", 3 },
                                      { "D_used", 3 },
                                      { "chosen", "ranked" },
                                      { "plans", { hit, hit } },
                                      { "E3", { { "mean", 13.21 }, { "se", 0.18 }, { "median", 10 }, { "p90", 30 } } },
                                      { "switch", "switch_ke1_k0.grids" } } });
        std::ofstream(dir / "r00" / "setups.json") << setups.dump();
        json files;
        for (const char *f : { "plan.json", "cal.grids", "flag.grids", "setups.json", "switch_ke1_k0.grids" })
        {
            files[f] = sha1Of(dir / "r00" / f);
        }
        json m { { "format", PACK_FORMAT },
                 { "lang", "fr" },
                 { "rom_sha1", "abc" },
                 { "core_hash", knownPackCores().front() },
                 { "pipeline_hash", knownPackPipelines().front() },
                 { "standard", { { "textspeed", "fast" }, { "sound", "mono" }, { "frame", 1 } } },
                 { "variants", { { "r00", { { "files", files } } } } } };
        std::ofstream(dir / "manifest.json") << m.dump();
        return m;
    }
}

void CelebiPackTest::loadAndRefuse()
{
    QTemporaryDir tmp;
    fs::path dir = tmp.path().toStdString();
    json m = makePack(dir);

    auto [p, err] = loadPack(dir.string(), standard(), "abc");
    QVERIFY2(p.has_value(), err.c_str());
    QCOMPARE(p->variant, std::string("r00"));
    QCOMPARE(p->cal.size(), std::size_t(1));
    QCOMPARE(p->flag.size(), std::size_t(1));
    QCOMPARE(p->plan.finalMin, 1351);
    const PackSetup *s = p->setup(1, 0);
    QVERIFY(s && s->plans.size() == 2 && s->plans[0].final == 2309 && s->e3 == 13.21);
    QVERIFY(p->setup(2, 0) == nullptr);
    QVERIFY(p->setup(3, 0) == nullptr); // Kenji class >= 2 reads the class-2 setup
    QCOMPARE(p->switchGrids(*s).size(), std::size_t(1));
    GridCache c;
    QCOMPARE(seedCache(c, p->cal), 1);
    QCOMPARE(seedCache(c, p->cal), 0);

    auto refuse = [&](const json &mm, const std::string &rom, const Visible &v, const std::string &why) {
        std::ofstream(dir / "manifest.json") << mm.dump();
        auto [q, e] = loadPack(dir.string(), v, rom);
        QVERIFY2(!q.has_value(), why.c_str());
        QVERIFY2(e.find(why) != std::string::npos, e.c_str());
    };
    json bad = m;
    bad["core_hash"] = "0000/0000";
    refuse(bad, "abc", standard(), "core version");
    bad = m;
    bad["pipeline_hash"] = "ffff";
    refuse(bad, "abc", standard(), "pipeline version");
    refuse(m, "other", standard(), "another game");
    Visible v7 = standard();
    v7.frame = 7;
    refuse(m, "abc", v7, "standard setup");
    Visible sw = standard();
    sw.swarm = true;
    refuse(m, "abc", sw, "standard setup");
    std::ofstream(dir / "manifest.json") << m.dump();
    {
        std::ofstream f(dir / "r00" / "cal.grids", std::ios::binary | std::ios::app);
        f << 'x';
    }
    auto [q, e] = loadPack(dir.string(), standard(), "abc");
    QVERIFY(!q.has_value());
    QVERIFY2(e.find("damaged") != std::string::npos, e.c_str());
}

void CelebiPackTest::variants()
{
    json m { { "standard", { { "textspeed", "fast" }, { "sound", "mono" }, { "frame", 1 } } } };
    Visible v = standard();
    QCOMPARE(packVariant(m, v), std::string("r00"));
    v.raikou = true;
    QCOMPARE(packVariant(m, v), std::string("r10")); // Raikou only: own variant (calibration grids differ from Entei only)
    v.raikou = false;
    v.entei = true;
    QCOMPARE(packVariant(m, v), std::string("r01"));
    v.raikou = true;
    QCOMPARE(packVariant(m, v), std::string("r11"));
    v.lass = false;
    QCOMPARE(packVariant(m, v), std::string(""));
}

void CelebiPackTest::realPack()
{
    // one pack folder, or several separated by ':' (e.g. all five languages)
    QString dirs = qEnvironmentVariable("POKEFINDERPLUS_GEN2_PACK");
    if (dirs.isEmpty())
    {
        QSKIP("POKEFINDERPLUS_GEN2_PACK not set");
    }
    for (const QString &d : dirs.split(':', Qt::SkipEmptyParts))
    {
        std::string dir = d.toStdString();
        std::ifstream mf(fs::path(dir) / "manifest.json");
        QVERIFY2(mf.good(), dir.c_str());
        json manifest = json::parse(mf);
        std::string lang = manifest.value("lang", "");
        // the SHA-1 the Gen 2 window identifies for the VC title of that language (a ROM, or the ROM of a CIA's romfs): the
        // cartridge ROM; English = Rev A (the VC title = Rev A + the VC patch, runs/t32). A pack naming another ROM is refused there.
        std::string title, other; // other: English Rev 0 for an English pack, else the first other language's ROM
        for (const auto &k : KNOWN_ROMS)
        {
            std::string kl = k.lang, rev = k.revision;
            if (kl == lang && (lang != "en" || rev == "Rev A"))
            {
                title = k.sha1;
            }
            else if (other.empty() || kl == lang)
            {
                other = k.sha1;
            }
        }
        QVERIFY2(!title.empty(), ("no known ROM for the pack's language " + lang).c_str());
        for (auto [ra, en] : { std::pair { false, false }, std::pair { false, true }, std::pair { true, false }, std::pair { true, true } })
        {
            Visible v = standard();
            v.frame = lang == "de" ? 3 : 1; // night standard (decision 10): German fast / mono / 3
            v.raikou = ra;
            v.entei = en;
            std::string var = packVariant(manifest, v);
            auto [p, err] = loadPack(dir, v, title);
            if (!manifest["variants"].contains(var))
            {
                // a pack without this roamer state (the t31 FR pack has no r10): refused, not served another state's data
                QVERIFY(!p.has_value());
                qInfo("%s: no %s variant in this pack (%s)", lang.c_str(), var.c_str(), err.c_str());
                continue;
            }
            QVERIFY2(p.has_value(), (lang + ": " + err).c_str());
            QCOMPARE(p->lang, lang);
            // PokeFinderPlus: final-farm packs (decision 41) also hold raw Kenji 0 grids and setups: 3 Kenji classes, not 2
            const std::size_t nk = manifest["pipeline"]["calibration"].value("kenji", json::array({ 1, 2 })).size();
            std::size_t at0230 = 0;
            for (const auto &s : p->setups)
            {
                at0230 += s.clock == "02:30";
            }
            QCOMPARE(at0230, 4 * nk);
            QCOMPARE(p->cal.size(), nk * (4 * 3 + 3) * 81); // Kenji x (k 0-3 at hours 01-03 + k 0/1/3 at 00) x X
            QCOMPARE(p->flag.size(), nk * (3 * 3 + 2) * 81); // k 1-3 at hours 01-03, k 1/3 at 00
            for (const auto &s : p->setups)
            {
                if (s.status == "ok")
                {
                    QCOMPARE(s.plans.size(), std::size_t(2));
                    QCOMPARE(p->switchGrids(s).size(), std::size_t(600));
                }
                else
                {
                    qInfo("%s %s Kenji %d k %d: %s", lang.c_str(), p->variant.c_str(), s.kenji, s.k, s.status.c_str());
                }
            }
            // another known ROM (for English: Rev 0) is refused
            QVERIFY(!loadPack(dir, v, other).first.has_value());
        }
    }
}

void CelebiPackTest::phasesTable()
{
    // The no-ROM path takes the PokeTimerPlus phases of a pack's plans from a table made here with the title ROM.
    QString dirs = qEnvironmentVariable("POKEFINDERPLUS_GEN2_PACK");
    QString roms = qEnvironmentVariable("POKEFINDERPLUS_GBC_ROMS");
    if (dirs.isEmpty() || roms.isEmpty())
    {
        QSKIP("POKEFINDERPLUS_GEN2_PACK / POKEFINDERPLUS_GBC_ROMS not set");
    }
    json table = json::object();
    int checked = 0;
    for (const QString &d : dirs.split(':', Qt::SkipEmptyParts))
    {
        std::string dir = d.toStdString();
        std::ifstream mf(fs::path(dir) / "manifest.json");
        json manifest = json::parse(mf);
        std::string lang = manifest["lang"], want = manifest["rom_sha1"];
        RomPtr rom;
        for (const QString &r : roms.split(':', Qt::SkipEmptyParts))
        {
            std::error_code ec;
            for (const auto &e : fs::recursive_directory_iterator(r.toStdString(), ec))
            {
                if (!rom && e.is_regular_file() && e.file_size() >= 0x100000 && e.file_size() <= 0x200000)
                {
                    std::ifstream f(e.path(), std::ios::binary);
                    auto b = std::make_shared<const Bytes>(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
                    if (sha1Hex(*b) == want)
                    {
                        rom = b;
                    }
                }
            }
        }
        if (!rom)
        {
            QSKIP(("no ROM with the pack's SHA-1 for " + lang).c_str());
        }
        auto rowsJson = [](const std::vector<TimerRow> &rows) {
            json a = json::array();
            for (const auto &r : rows)
            {
                a.push_back({ r.press, r.vbc, r.gbFrame });
            }
            return a;
        };
        for (const auto &[var, vj] : manifest["variants"].items())
        {
            Visible v = standard();
            v.frame = manifest["standard"].value("frame", 1);
            v.raikou = vj["raikou"].get<bool>();
            v.entei = vj["entei"].get<bool>();
            auto [p, err] = loadPack(dir, v, want);
            QVERIFY2(p.has_value(), err.c_str());
            json &t = table[lang][var];
            t["cal"] = rowsJson(timer(rom, toolSave(v, 2), p->plan, 0, 0, CAL_FINAL));
            for (const auto &s : p->setups)
            {
                for (std::size_t i = 0; i < s.plans.size(); i++)
                {
                    const Hit &h = s.plans[i];
                    json rows;
                    for (int hour = 0; hour < 4; hour++)
                    {
                        HuntSetup hs;
                        try
                        {
                            hs = huntSetup(v, s.kenji, s.k, hour, 30);
                        } catch (const std::runtime_error &)
                        {
                            continue; // this carry class can't occur at this hour (k 2 at 00)
                        }
                        json r = rowsJson(timer(rom, hs.sram, p->plan, h.d6, h.dyes, h.final));
                        if (rows.is_null())
                        {
                            rows = r;
                        }
                        QVERIFY2(r == rows, "phases differ between in-game hours"); // one entry per plan for the night block
                    }
                    std::string key
                        = "ke" + std::to_string(s.kenji) + "_k" + std::to_string(s.k); // PokeFinderPlus: + the setup clock when not 02:30
                    if (s.clock != "02:30")
                    {
                        key += "_t" + s.clock.substr(0, 2) + s.clock.substr(3, 2);
                    }
                    t[key][std::to_string(i + 1)] = { { "d6", h.d6 }, { "dyes", h.dyes }, { "final", h.final }, { "rows", rows } };
                    checked++;
                }
            }
        }
    }
    QString out = qEnvironmentVariable("POKEFINDERPLUS_GEN2_PHASES_OUT");
    if (!out.isEmpty())
    {
        std::ofstream(out.toStdString()) << table.dump(1) << "\n";
        qInfo("wrote %d plan phase lists to %s", checked, qPrintable(out));
        return;
    }
    std::ifstream f(fs::path(__FILE__).parent_path() / "../../Core/Resources/Gen2/celebi_phases.json");
    QVERIFY2(f.good(), "Core/Resources/Gen2/celebi_phases.json not found");
    json shipped = json::parse(f);
    for (const auto &[lang, lj] : table.items())
    {
        QVERIFY2(shipped.contains(lang) && shipped[lang] == lj, ("shipped phases table differs for " + lang).c_str());
    }
    qInfo("phases table: %d plan phase lists identical to timer() on the title ROM", checked);
}

void CelebiPackTest::timerDirection()
{
    // Victor's FR RC hunt (2026-12-01, retail 3DS, save re-saved after the shiny): round 1 at 1,510 ms (10 attempts, not
    // conclusive), then the +84 ms shift, round 2 at 1,594 ms (6 attempts, accepted at X +4). Both rounds measure the same
    // timer only if a late fit (X > 0) lowers it: 1,510 + 0..1 frame vs 1,594 - 4 frames = 1,527. The old window added X
    // (1,661 ms) and both hunt attempts at 1,661 fit plan 1 only 5-9 frames late (runs/t34).
    QCOMPARE(timerFor(1594, 4), 1527);
    QCOMPARE(timerFor(1594, 4, 1), 1510);
    QCOMPARE(timerFor(1594, 0, -1), 1611);
    QString dirs = qEnvironmentVariable("POKEFINDERPLUS_GEN2_PACK");
    std::string dir;
    for (const QString &d : dirs.split(':', Qt::SkipEmptyParts))
    {
        std::ifstream mf(fs::path(d.toStdString()) / "manifest.json");
        if (mf.good() && json::parse(mf).value("lang", "") == "fr")
        {
            dir = d.toStdString();
        }
    }
    if (dir.empty())
    {
        QSKIP("POKEFINDERPLUS_GEN2_PACK has no FR pack");
    }
    Visible v = standard();
    v.raikou = v.entei = true;
    auto [p, err] = loadPack(dir, v);
    QVERIFY2(p, err.c_str());
    auto attempts = [](const std::vector<std::pair<const char *, std::array<int, 6>>> &l) {
        std::vector<Attempt> a;
        for (const auto &[t, st] : l)
        {
            Attempt x;
            x.ingame = t;
            x.stats = st;
            a.push_back(x);
        }
        return a;
    };
    auto r1 = attempts({ { "00:03", { 103, 66, 70, 71, 71, 71 } },
                         { "00:06", { 106, 65, 73, 73, 73, 70 } },
                         { "00:08", { 109, 65, 74, 74, 74, 70 } },
                         { "00:10", { 106, 65, 73, 73, 73, 70 } },
                         { "00:13", { 101, 72, 67, 69, 69, 68 } },
                         { "00:16", { 100, 66, 65, 65, 65, 71 } },
                         { "00:19", { 104, 69, 67, 71, 71, 66 } },
                         { "00:21", { 108, 65, 71, 67, 67, 72 } },
                         { "00:24", { 104, 70, 71, 72, 72, 66 } },
                         { "00:27", { 103, 66, 66, 68, 68, 71 } } });
    auto r2 = attempts({ { "00:30", { 108, 69, 72, 69, 69, 72 } },
                         { "00:32", { 109, 65, 72, 70, 70, 69 } },
                         { "00:34", { 101, 69, 73, 69, 69, 72 } },
                         { "00:36", { 106, 65, 72, 69, 69, 69 } },
                         { "00:38", { 101, 72, 67, 71, 71, 74 } },
                         { "00:40", { 107, 74, 66, 71, 71, 66 } } });
    auto fit = [&](const std::vector<Attempt> &a, int timerMs) {
        GridCache cache;
        seedCache(cache, p->cal);
        return calibrate(nullptr, p->plan, v, a, 3, timerMs, cache);
    };
    CalOutcome o1 = fit(r1, 1510), o2 = fit(r2, 1594);
    QCOMPARE(o1.state, CalState::ShiftTimer);
    QCOMPARE(o1.verdict.best.kenji, 1);
    QVERIFY(o1.verdict.best.X == 0 || o1.verdict.best.X == 1);
    QCOMPARE(o2.state, CalState::Accepted);
    QCOMPARE(o2.verdict.best.kenji, 1);
    QCOMPARE(o2.verdict.best.X, 4);
    QCOMPARE(o2.verdict.best.explained, 6);
    int t1 = timerFor(1510, o1.verdict.best.X), t2 = timerFor(1594, o2.verdict.best.X);
    QVERIFY2(std::abs(t1 - t2) <= framesToMs(2), (std::to_string(t1) + " vs " + std::to_string(t2)).c_str());
    int old1 = 1510 + framesToMs(o1.verdict.best.X), old2 = 1594 + framesToMs(o2.verdict.best.X);
    QVERIFY(std::abs(old1 - old2) > framesToMs(5)); // the old sign: 1,510 vs 1,661
    qInfo("timer direction: round 1 -> %d ms, round 2 -> %d ms (old sign: %d vs %d)", t1, t2, old1, old2);
}

void CelebiPackTest::misfitAttempts()
{
    // attemptsFit: no grid of the hour -> unknown
    Attempt a;
    a.ingame = "00:03";
    a.stats = { 103, 66, 70, 71, 71, 71 };
    QVERIFY(!attemptsFit({ a }, {})[0].has_value());
    QString dirs = qEnvironmentVariable("POKEFINDERPLUS_GEN2_PACK");
    std::string dir;
    for (const QString &d : dirs.split(':', Qt::SkipEmptyParts))
    {
        std::ifstream mf(fs::path(d.toStdString()) / "manifest.json");
        if (mf.good() && json::parse(mf).value("lang", "") == "fr")
        {
            dir = d.toStdString();
        }
    }
    if (dir.empty())
    {
        QSKIP("POKEFINDERPLUS_GEN2_PACK has no FR pack");
    }
    Visible v = standard();
    v.raikou = v.entei = true;
    auto [p, err] = loadPack(dir, v);
    QVERIFY2(p, err.c_str());
    // Victor's round 1 (2026-12-01, 1,510 ms): 00:06, 00:08 and 00:10 fit no Celebi at any X -40..+40, any class, with or without
    // the day-140 flag, within the grids' +-3 press errors (00:13 fits only at +-3 errors, 00:13 to 00:10 none at +-2); without
    // them the round is accepted at X 0 (it was not conclusive at 10 and moved the timer)
    const std::vector<std::pair<const char *, std::array<int, 6>>> r1
        = { { "00:03", { 103, 66, 70, 71, 71, 71 } }, { "00:06", { 106, 65, 73, 73, 73, 70 } }, { "00:08", { 109, 65, 74, 74, 74, 70 } },
            { "00:10", { 106, 65, 73, 73, 73, 70 } }, { "00:13", { 101, 72, 67, 69, 69, 68 } }, { "00:16", { 100, 66, 65, 65, 65, 71 } },
            { "00:19", { 104, 69, 67, 71, 71, 66 } }, { "00:21", { 108, 65, 71, 67, 67, 72 } }, { "00:24", { 104, 70, 71, 72, 72, 66 } },
            { "00:27", { 103, 66, 66, 68, 68, 71 } } };
    std::vector<Attempt> all, kept;
    for (const auto &[t, st] : r1)
    {
        Attempt x;
        x.ingame = t;
        x.stats = st;
        all.push_back(x);
    }
    auto fits = attemptsFit(all, p->cal, p->flag);
    QString got;
    for (std::size_t i = 0; i < all.size(); i++)
    {
        QVERIFY(fits[i].has_value());
        if (!*fits[i])
        {
            got += QString::fromStdString(all[i].ingame) + " ";
        }
        else
        {
            kept.push_back(all[i]);
        }
    }
    QCOMPARE(got, QString("00:06 00:08 00:10 "));
    GridCache cache;
    seedCache(cache, p->cal);
    CalOutcome o = calibrate(nullptr, p->plan, v, kept, 3, 1510, cache);
    QCOMPARE(o.state, CalState::Accepted);
    QCOMPARE(o.verdict.best.kenji, 1);
    QCOMPARE(o.verdict.best.X, 0);
    qInfo("misfits: %s; the other %d attempts: accepted at X 0 (Kenji 1, %d explained)", qPrintable(got), int(kept.size()),
          o.verdict.best.explained);
}

void CelebiPackTest::twoCarryClocks()
{
    // every representative clock has exactly its carries (the clock rule of carryRep), at minutes :01-:58 of hour 00
    for (int p = 0; p < 2; p++)
    {
        for (int m = 0; m < 60; m++)
        {
            auto cr = carryRepPattern(0, m, CARRY2[p]);
            if (m == 0 || m == 59) // s1m0h1 can't occur at :00 (as k 1), s0m1h1 at :59 (a minute carry needs c_s there)
            {
                continue;
            }
            QVERIFY(cr);
            int Oh = cr->offset[0], Om = cr->offset[1], Os = cr->offset[2];
            int cs = cr->rtc[0], cm = cr->rtc[1], ch = cr->rtc[2];
            int c_s = cs + Os >= 60, c_m = cm + Om + c_s >= 60, c_h = ch + Oh + c_m >= 24;
            QVERIFY(c_s == CARRY2[p][0] && c_m == CARRY2[p][1] && c_h == CARRY2[p][2]);
            int t = (ch * 3600 + cm * 60 + cs + Oh * 3600 + Om * 60 + Os) % 86400;
            QCOMPARE(t / 60, m); // in-game 00:m
        }
    }
    // the tool's own classes are unchanged by the refactor (CARRY[k] through carryRepNear)
    for (int k : { 0, 1, 3 })
    {
        QVERIFY(carryRepNear(0, 13, k));
    }
    QVERIFY(!carryRepNear(0, 13, 2));
    CrystalSave tpl(toolSave(standard(), 2));
    auto jobs = twoCarryJobs(tpl, readMinimal(tpl), { 1, 2 }, -40, 40, 3);
    QCOMPARE(jobs.size(), std::size_t(2 * 2 * 81));
    QCOMPARE(jobs.front().key, std::string("c2_1_0_00_-40"));
    QCOMPARE(jobs.back().key, std::string("c2_2_1_00_+40"));
    // attempts at another hour, or no grids: unknown
    Attempt a;
    a.ingame = "01:03";
    QVERIFY(!attemptsTwoCarry({ a }, { { "c2_1_0_00_+00", Grid { 0, 0, { 0x1234 } } } })[0].has_value());
    a.ingame = "00:03";
    QVERIFY(!attemptsTwoCarry({ a }, {})[0].has_value());
}

void CelebiPackTest::twoCarryAttempts()
{
    QString dirs = qEnvironmentVariable("POKEFINDERPLUS_GEN2_PACK");
    std::string dir;
    for (const QString &d : dirs.split(':', Qt::SkipEmptyParts))
    {
        std::ifstream mf(fs::path(d.toStdString()) / "manifest.json");
        if (mf.good() && json::parse(mf).value("lang", "") == "fr" && fs::exists(fs::path(d.toStdString()) / "r11" / "twocarry.grids"))
        {
            dir = d.toStdString();
        }
    }
    if (dir.empty())
    {
        QSKIP("POKEFINDERPLUS_GEN2_PACK has no FR pack with r11/twocarry.grids");
    }
    Visible v = standard();
    v.raikou = v.entei = true;
    auto [p, err] = loadPack(dir, v);
    QVERIFY2(p, err.c_str());
    // PokeFinderPlus: 2 patterns x the pack's Kenji classes (final farm: 0 / 1 / 2) x 81 X
    std::size_t nk = p->manifest["pipeline"]["calibration"].value("kenji", json::array({ 1, 2 })).size();
    QCOMPARE(p->twoCarry.size(), std::size_t(2 * nk * 81));
    const std::vector<std::pair<const char *, std::array<int, 6>>> r1
        = { { "00:03", { 103, 66, 70, 71, 71, 71 } }, { "00:06", { 106, 65, 73, 73, 73, 70 } }, { "00:08", { 109, 65, 74, 74, 74, 70 } },
            { "00:10", { 106, 65, 73, 73, 73, 70 } }, { "00:13", { 101, 72, 67, 69, 69, 68 } }, { "00:16", { 100, 66, 65, 65, 65, 71 } },
            { "00:19", { 104, 69, 67, 71, 71, 66 } }, { "00:21", { 108, 65, 71, 67, 67, 72 } }, { "00:24", { 104, 70, 71, 72, 72, 66 } },
            { "00:27", { 103, 66, 66, 68, 68, 71 } } };
    std::vector<Attempt> all;
    for (const auto &[t, st] : r1)
    {
        Attempt x;
        x.ingame = t;
        x.stats = st;
        all.push_back(x);
    }
    // the three misfits fit no calibration grid but a two-carry one (t36 S1: s1m0h1 / s0m1h1 at X 0, errors <= 1)
    auto fits = attemptsFit(all, p->cal, p->flag);
    auto two = attemptsTwoCarry(all, p->twoCarry);
    QString line;
    for (std::size_t i = 0; i < all.size(); i++)
    {
        QVERIFY(two[i].has_value());
        if (fits[i] == false && two[i] == true)
        {
            line += QString::fromStdString(all[i].ingame) + " ";
        }
    }
    QCOMPARE(line, QString("00:06 00:08 00:10 "));
    // one grid recomputed from the title ROM equals the pack's, and gives 00:08 with exact presses (t36: s1m0h1 X 0 (0, 0, 0))
    QString roms = qEnvironmentVariable("POKEFINDERPLUS_GBC_ROMS");
    RomPtr rom;
    for (const QString &r : roms.split(':', Qt::SkipEmptyParts))
    {
        std::error_code ec;
        for (const auto &e : fs::recursive_directory_iterator(r.toStdString(), ec))
        {
            if (!rom && e.is_regular_file() && e.file_size() >= 0x100000 && e.file_size() <= 0x200000)
            {
                std::ifstream f(e.path(), std::ios::binary);
                auto b = std::make_shared<const Bytes>(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
                if (sha1Hex(*b) == p->manifest.value("rom_sha1", ""))
                {
                    rom = b;
                }
            }
        }
    }
    if (!rom)
    {
        qInfo("two-carry: misfits %s fit the pack's grids (no FR ROM: grid not recomputed)", qPrintable(line));
        return;
    }
    CrystalSave tpl(toolSave(v, 2));
    for (const auto &j : twoCarryJobs(tpl, readMinimal(tpl), { 1 }, 0, 0, 3))
    {
        Grid g = gridX(rom, j.sram, j.rtc, p->plan, 0, 0, CAL_FINAL, j.X, j.D);
        QVERIFY(p->twoCarry.contains(j.key));
        QVERIFY(g.dv == p->twoCarry.at(j.key).dv);
        if (j.k == 0)
        {
            QVERIFY(dvCands(all[2].stats).contains(g.at(0, 0, 0)));
        }
    }
    qInfo("two-carry: misfits %s fit the pack's grids; K1 X 0 grids recomputed from the ROM = the pack's; 00:08 at exact presses",
          qPrintable(line));
}

void CelebiPackTest::farmPack()
{
    // PokeFinderPlus: a final-farm pack (gpurunner farm/, pipeline T50): raw Kenji 0 grids and setups (decision 41), a 00:30 setup
    // (IT count 0, decision 40) and hour-00 two-carry grids for Kenji 0 / 1 / 2 (decision 34, twocarry.grids, in the manifest)
    QTemporaryDir tmp;
    fs::path dir = tmp.path().toStdString();
    json m = makePack(dir);
    fs::path vd = dir / "r00";
    {
        auto [p, err] = loadPack(dir.string(), standard(), "abc"); // the pre-farm pack: two Kenji classes, as before
        QVERIFY2(p.has_value(), err.c_str());
        QCOMPARE(calKenjis(p->cal), std::vector<int>({ 1, 2 }));
        QVERIFY(p->twoCarry.empty());
        QCOMPARE(p->setup(1, 0)->clock, std::string("02:30"));
    }
    GridCache cal = loadGrids((vd / "cal.grids").string()), two;
    Grid g = cal.begin()->second;
    cal["g_0_0_02_+00"] = g;
    saveGrids((vd / "cal.grids").string(), cal);
    for (int ke : { 0, 1, 2 })
    {
        for (int p = 0; p < 2; p++)
        {
            char key[32];
            std::snprintf(key, sizeof key, "c2_%d_%d_00_%+03d", ke, p, 0);
            two[key] = g;
        }
    }
    saveGrids((vd / "twocarry.grids").string(), two);
    json setups = json::parse(std::ifstream(vd / "setups.json"));
    json s0 = setups[0], s1 = setups[0];
    s0["kenji"] = 0;
    s0["plans"][0]["final"] = 2310;
    s1["clock"] = "00:30";
    s1["plans"][0]["final"] = 2311;
    setups.push_back(s0);
    setups.push_back(s1);
    std::ofstream(vd / "setups.json") << setups.dump();
    json files;
    for (const char *f : { "plan.json", "cal.grids", "flag.grids", "setups.json", "switch_ke1_k0.grids", "twocarry.grids" })
    {
        files[f] = sha1Of(vd / f);
    }
    m["variants"]["r00"]["files"] = files;
    m["pipeline_hash"] = knownPackPipelines().back();
    std::ofstream(dir / "manifest.json") << m.dump();

    auto [p, err] = loadPack(dir.string(), standard(), "abc");
    QVERIFY2(p.has_value(), err.c_str());
    QCOMPARE(calKenjis(p->cal), std::vector<int>({ 1, 2 })); // decision 73: the Kenji 0 grids are not ranked
    QCOMPARE(p->setup(1, 0)->plans[0].final, 2309); // the 02:30 setup, not the 00:30 one
    QCOMPARE(p->setup(0, 0)->plans[0].final, 2310); // the pack still reads a raw Kenji 0 setup (no hunt path asks for it)
    QCOMPARE(p->setupAt(1, 0, "00:30")->plans[0].final, 2311);
    QVERIFY(p->setupAt(0, 0, "00:30") == nullptr);
    QCOMPARE(p->twoCarry.size(), std::size_t(6));
    Attempt a;
    a.ingame = "00:12";
    a.stats = dvStats(0x1234);
    auto fit = attemptsTwoCarry({ a }, p->twoCarry);
    QVERIFY(fit[0].has_value() && *fit[0]);
    {
        std::ofstream f(vd / "twocarry.grids", std::ios::binary | std::ios::app); // listed in the manifest: checked like any file
        f << 'x';
    }
    auto [q, e] = loadPack(dir.string(), standard(), "abc");
    QVERIFY(!q.has_value());
    QVERIFY2(e.find("twocarry.grids") != std::string::npos, e.c_str());
}
