/*
 * Copyright (C) 2026 Vict0rious7. GPL-3.0-or-later (see LICENSE).
 *
 * PokeFinderPlus: new file.
 */

#include "SeedApi7Test.hpp"
#include <Core/Gen7/SeedApi7.hpp>
#include <QFile>
#include <QTest>
#include <Test/Data.hpp>

using namespace SeedApi7;

namespace
{
    struct Probe
    {
        Game game;
        Screen screen;
        std::vector<u8> needles;
        u32 seed;
        u8 add;
    };

    std::vector<Probe> probes()
    {
        QFile file(":/data/seedapi7_probes.json");
        if (!file.open(QIODevice::ReadOnly))
        {
            return { };
        }
        auto data = json::parse(file.readAll().toStdString());
        std::vector<Probe> out;
        for (const auto &p : data["probes"])
        {
            out.emplace_back(Probe { p["game"] == "sm" ? Game::SM : Game::USUM,
                                     p["screen"] == "continue" ? Screen::Continue : Screen::NameEntry, p["needles"].get<std::vector<u8>>(),
                                     static_cast<u32>(std::stoul(p["seed"].get<std::string>(), nullptr, 16)), p["add"].get<u8>() });
        }
        return out;
    }

    std::string reply(const std::string &seed, int add = -1)
    {
        std::string item = "{\"seed\":\"" + seed + "\",\"encoded_needle\":\"0\",\"step\":417";
        if (add >= 0)
        {
            item += ",\"add\":" + std::to_string(add);
        }
        return "{\"results\":[" + item + "}]}";
    }
}

void SeedApi7Test::probesReproduce()
{
    auto all = probes();
    QCOMPARE(all.size(), 4);
    for (const auto &p : all)
    {
        QVERIFY(reproduces(p.seed, p.game, p.screen, p.needles, p.add));
        // One needle off must not pass
        auto wrong = p.needles;
        wrong.back() = static_cast<u8>((wrong.back() + 1) % 17);
        QVERIFY(!reproduces(p.seed, p.game, p.screen, wrong, p.add));
    }
}

void SeedApi7Test::url()
{
    std::vector<u8> eight { 6, 10, 9, 15, 10, 0, 2, 7 };
    QCOMPARE(SeedApi7::url(DEFAULT_BASE_URL, Game::SM, Screen::Continue, eight),
             std::string("https://rng-api.odanado.com/sm/sfmt/seed?needle=6,10,9,15,10,0,2,7"));
    QCOMPARE(SeedApi7::url("http://localhost:3000/", Game::USUM, Screen::Continue, eight),
             std::string("http://localhost:3000/usm/sfmt/seed?needle=6,10,9,15,10,0,2,7"));
    QVERIFY(SeedApi7::url(DEFAULT_BASE_URL, Game::SM, Screen::NameEntry, eight).empty()); // 9 needed

    auto nine = eight;
    nine.emplace_back(5);
    QCOMPARE(SeedApi7::url(DEFAULT_BASE_URL, Game::USUM, Screen::NameEntry, nine),
             std::string("https://rng-api.odanado.com/usm/sfmt/seed/id?needle=6,10,9,15,10,0,2,7,5"));
    nine.back() = 17;
    QVERIFY(SeedApi7::url(DEFAULT_BASE_URL, Game::USUM, Screen::NameEntry, nine).empty());
}

void SeedApi7Test::parseOk()
{
    for (const auto &p : probes())
    {
        std::vector<Result> results;
        char hex[9];
        std::snprintf(hex, sizeof(hex), "%08x", p.seed);
        QCOMPARE(parse(reply(hex, p.add), p.game, p.screen, p.needles, results), Status::Ok);
        QCOMPARE(results.size(), 1);
        QCOMPARE(results[0].seed, p.seed);
        QCOMPARE(results[0].add, p.screen == Screen::Continue ? 0 : p.add);
    }
}

void SeedApi7Test::parseWithoutAdd()
{
    // ClockDB sends no "add": the shift is found locally
    std::vector<u8> needles { 10, 10, 4, 12, 16, 10, 1, 12, 3, 8 };
    std::vector<Result> results;
    QCOMPARE(parse(reply("bd1646f7"), Game::SM, Screen::NameEntry, needles, results), Status::Ok);
    QCOMPARE(results.size(), 1);
    QCOMPARE(results[0].add, 1);
}

void SeedApi7Test::parseNoResult()
{
    std::vector<Result> results;
    QCOMPARE(parse("{\"results\":[]}", Game::SM, Screen::Continue, { 6, 10, 9, 15, 10, 0, 2, 7 }, results), Status::NoResult);
    QVERIFY(results.empty());
}

void SeedApi7Test::parseBadReply()
{
    std::vector<u8> needles { 6, 10, 9, 15, 10, 0, 2, 7, 5, 8 };
    std::vector<Result> results;
    QCOMPARE(parse("<html>502 Bad Gateway</html>", Game::SM, Screen::Continue, needles, results), Status::BadReply);
    QCOMPARE(parse("{\"message\":\"Missing Authentication Token\"}", Game::SM, Screen::Continue, needles, results), Status::BadReply);
    QCOMPARE(parse("{\"results\":[{\"seed\":\"zz\"}]}", Game::SM, Screen::Continue, needles, results), Status::BadReply);
    // A seed that doesn't give these needles: the service is wrong
    QCOMPARE(parse(reply("c31a2f06", 0), Game::SM, Screen::Continue, needles, results), Status::BadReply);
}
