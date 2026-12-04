/*
 * GS Ball Celebi: standard-setup packs (see CelebiPack.hpp).
 *
 * Copyright (C) 2026 Vict0rious7. GPL-3.0-or-later (see LICENSE).
 */

#include "CelebiPack.hpp"
#include <Core/Gen2/VcInputs.hpp>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>

using json = nlohmann::json;

namespace Gen2
{
    namespace
    {
        // runs/t31 mkpack.py "pipeline" section hash (2026-11-29)
        constexpr const char *PACK_PIPELINE_T31 = "ccc35cf007ef5e6238a91cf29676d25f45444cc86a0cf8fea78c915e630518ef";
        // runs/t32 mkpack.py "pipeline" section hash (2026-11-30): DE / IT / ES / EN, every grid from aa2c8852; widens also for a missing
        // plan 2; final < 3300 at every D; carry-check grids
        constexpr const char *PACK_PIPELINE_T32 = "3187480899edcca11b3b82fe84799ffd976dd8a31bd1056640b3ce8d19a35cf8";
        // gpurunner farm/pipeline.py section hash (final farm, t50 plan, 2026-12-04): E5 re-search (fsearch D 7 all jobs, rates on the
        // served classes, class-mix ranking M 20 + reference pairs), raw Kenji 0 calibration grids and setups, hour-00 two-carry
        // grids (twocarry.grids), IT count-0 setups at 00:30
        constexpr const char *PACK_PIPELINE_T50 = "3b23cf5696b0e595e083f9461e818f3b5a912328f6d88857450af54706ea4fab";
    }

    const std::vector<std::string> &knownPackCores()
    {
        // celebi-tables-fr aa2c8852 (9f096411 + the carry fix): Core/Gen2 tree / Test/Gen2/golden2 tree
        static const std::vector<std::string> v { "d26dddf3af6993d69b4ee12c8a36f2b40c62fd70/4cb0031d19f9e4259667e39e162f96894bad5d35" };
        return v;
    }

    const std::vector<std::string> &knownPackPipelines()
    {
        // runs/t31 (FR, 2026-11-29), runs/t32 (DE / IT / ES / EN, 2026-11-30): see the manifest's "pipeline" for what each covers
        static const std::vector<std::string> v { PACK_PIPELINE_T31, PACK_PIPELINE_T32, PACK_PIPELINE_T50 };
        return v;
    }

    namespace
    {
        bool readAll(const std::string &path, Bytes &out)
        {
            std::ifstream f(path, std::ios::binary);
            if (!f)
            {
                return false;
            }
            out.assign(std::istreambuf_iterator<char>(f), {});
            return true;
        }

        bool known(const std::vector<std::string> &list, const std::string &s)
        {
            return std::find(list.begin(), list.end(), s) != list.end();
        }

        std::string speedName(TextSpeed t)
        {
            return t == TextSpeed::Instant ? "instant" : t == TextSpeed::Mid ? "mid" : t == TextSpeed::Slow ? "slow" : "fast";
        }
    }

    const PackSetup *Pack::setup(int kenji, int k) const
    {
        return setupAt(kenji, k, "02:30");
    }

    const PackSetup *Pack::setupAt(int kenji, int k, const std::string &clock) const
    {
        for (const auto &s : setups)
        {
            if (s.kenji == std::min(kenji, 2) && s.k == k && s.clock == clock)
            {
                return &s;
            }
        }
        return nullptr;
    }

    GridCache Pack::switchGrids(const PackSetup &s) const
    {
        return s.switchFile.empty() ? GridCache {} : loadGrids((std::filesystem::path(dir) / variant / s.switchFile).string());
    }

    GridCache Pack::kcheckGrids(const PackSetup &s) const
    {
        return s.kcheckFile.empty() ? GridCache {} : loadGrids((std::filesystem::path(dir) / variant / s.kcheckFile).string());
    }

    std::string packVariant(const json &manifest, const Visible &v)
    {
        const json &st = manifest.value("standard", json::object());
        if (st.value("textspeed", "") != speedName(v.textSpeed) || st.value("sound", "") != (v.stereo ? "stereo" : "mono")
            || st.value("frame", 0) != v.frame || v.swarm || !v.lass)
        {
            return "";
        }
        // one variant per roamer state: Raikou only and Entei only share hunt plans (t30 night check) but not calibration grids
        // (runs/t32 G7: 699 / 2,430 FR calibration grids differ), so each has its own
        return v.raikou && v.entei ? "r11" : v.raikou ? "r10" : v.entei ? "r01" : "r00";
    }

    std::pair<std::optional<Pack>, std::string> loadPack(const std::string &dir, const Visible &v, const std::string &romSha1)
    {
        namespace fs = std::filesystem;
        Bytes raw;
        if (!readAll((fs::path(dir) / "manifest.json").string(), raw))
        {
            return { std::nullopt, "no manifest.json in this folder" };
        }
        Pack p;
        p.dir = dir;
        try
        {
            p.manifest = json::parse(raw.begin(), raw.end());
        } catch (...)
        {
            return { std::nullopt, "manifest.json is not valid JSON" };
        }
        const json &m = p.manifest;
        if (m.value("format", "") != PACK_FORMAT)
        {
            return { std::nullopt, "unknown pack format" };
        }
        if (!known(knownPackCores(), m.value("core_hash", "")))
        {
            return { std::nullopt, "the pack was made by a core version this build doesn't know" };
        }
        if (!known(knownPackPipelines(), m.value("pipeline_hash", "")))
        {
            return { std::nullopt, "the pack was made by a pipeline version this build doesn't know" };
        }
        p.lang = m.value("lang", "");
        if (!romSha1.empty() && m.value("rom_sha1", "") != romSha1)
        {
            return { std::nullopt, "the pack is for another game (ROM SHA-1 differs)" };
        }
        p.variant = packVariant(m, v);
        if (p.variant.empty())
        {
            return { std::nullopt, "your options aren't the standard setup this pack is for" };
        }
        if (!m.contains("variants") || !m["variants"].contains(p.variant))
        {
            return { std::nullopt, "the pack has no data for your roamer state" };
        }
        const json &files = m["variants"][p.variant].at("files");
        for (const auto &[name, sha] : files.items())
        {
            Bytes b;
            if (!readAll((fs::path(dir) / p.variant / name).string(), b))
            {
                return { std::nullopt, "missing pack file " + p.variant + "/" + name };
            }
            if (sha1Hex(b) != sha.get<std::string>())
            {
                return { std::nullopt, "pack file " + p.variant + "/" + name + " is damaged (SHA-1 differs)" };
            }
        }
        try
        {
            fs::path vd = fs::path(dir) / p.variant;
            json pj = json::parse(std::ifstream((vd / "plan.json").string()));
            p.plan.lang = pj.value("lang", "");
            for (const auto &e : pj.at("events"))
            {
                p.plan.events.push_back({ e[0].get<int>(), e[1].get<int>(), e[2].get<std::uint8_t>() });
            }
            for (const auto &q : pj.at("presses"))
            {
                Press pr { q.at("earliest").get<int>(), std::nullopt, std::nullopt };
                if (q.contains("press"))
                {
                    pr.press = q["press"].get<int>();
                }
                if (q.contains("final_min"))
                {
                    pr.finalMin = q["final_min"].get<int>();
                }
                p.plan.presses.push_back(pr);
            }
            p.plan.finalMin = pj.at("final_min").get<int>();
            p.cal = loadGrids((vd / "cal.grids").string());
            p.flag = loadGrids((vd / "flag.grids").string());
            if (fs::exists(vd / "twocarry.grids")) // PokeFinderPlus: optional (not in the manifest: packs before 2026-12-01 lack it)
            {
                p.twoCarry = loadGrids((vd / "twocarry.grids").string());
            }
            json sj = json::parse(std::ifstream((vd / "setups.json").string()));
            for (const auto &s : sj)
            {
                PackSetup x;
                x.kenji = s.at("kenji").get<int>();
                x.k = s.at("k").get<int>();
                x.status = s.at("status").get<std::string>();
                x.dSearch = s.value("D_search", 3);
                x.dUsed = s.value("D_used", x.dSearch);
                x.chosen = s.value("chosen", "");
                for (const auto &h : s.at("plans"))
                {
                    x.plans.push_back(hitFromJson(h));
                }
                if (s.contains("E3"))
                {
                    x.e3 = s["E3"].value("mean", 0.0);
                    x.e3se = s["E3"].value("se", 0.0);
                    x.e3median = s["E3"].value("median", 0.0);
                    x.e3p90 = s["E3"].value("p90", 0.0);
                }
                x.switchFile = s.value("switch", "");
                x.kcheckFile = s.value("kcheck", "");
                x.clock = s.value("clock", "02:30"); // PokeFinderPlus: final farm (IT count 0 also at 00:30); older packs: 02:30
                p.setups.push_back(std::move(x));
            }
        } catch (const std::exception &e)
        {
            return { std::nullopt, std::string("pack data can't be read: ") + e.what() };
        }
        return { std::move(p), "" };
    }

    int seedCache(GridCache &cache, const GridCache &from)
    {
        int n = 0;
        for (const auto &[k, g] : from)
        {
            n += cache.emplace(k, g).second;
        }
        return n;
    }

    M1Result ruleM1(const Visible &v, const std::vector<Attempt> &attempts, int accuracy, const GridCache &cal, const GridCache &flag)
    {
        M1Result r;
        r.N = static_cast<int>(attempts.size());
        CrystalSave tpl(toolSave(v, 2)); // the job list of CelebiTool.cpp's calibrate
        const std::vector<int> kenjis = calKenjis(cal);
        auto jobs = calJobs(tpl, readMinimal(tpl), attempts, kenjis, -40, 40, accuracy);
        CalIndex normal, flagged;
        for (const auto &j : jobs)
        {
            auto n = cal.find(j.key);
            if (n == cal.end() || n->second.D != accuracy)
            {
                return r;
            }
            calIndexAdd(normal, j.kenji, j.k, j.hour, n->second);
            if (j.k == 0)
            {
                calIndexAdd(flagged, j.kenji, j.k, j.hour, n->second);
                continue;
            }
            auto f = flag.find(j.key);
            if (f == flag.end() || f->second.D != accuracy)
            {
                return r;
            }
            calIndexAdd(flagged, j.kenji, j.k, j.hour, f->second);
        }
        auto rn = calRank(attempts, normal, kenjis, accuracy), rf = calRank(attempts, flagged, kenjis, accuracy);
        r.normal = rn.empty() ? 0 : rn[0].explained;
        r.flag = rf.empty() ? 0 : rf[0].explained;
        r.fires = r.flag >= r.N - 2 && r.flag - r.normal >= 1;
        return r;
    }
}
