/*
 * This file is part of PokéFinder
 * Copyright (C) 2017-2024 by Admiral_Fish, bumba, and EzPzStreamz
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 3
 * of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.
 *
 * PokeFinderPlus: new file. Checks the X/Y wild generator against 3DSRNGTool 1.0.6's own output
 * (Test/Gen6/wild6_3dsrngtool.json, made by running 3DSRNGTool's Wild6 code; see the golden3ds tool).
 */

#include "WildGenerator6Test.hpp"
#include <Core/Enum/Game.hpp>
#include <Core/Gen6/Encounters6.hpp>
#include <Core/Gen6/Generators/WildGenerator6.hpp>
#include <Core/Gen6/States/State6.hpp>
#include <Core/Gen6/WildArea6.hpp>
#include <Core/Parents/PersonalInfo.hpp>
#include <Core/Parents/PersonalLoader.hpp>
#include <QFile>
#include <QTest>
#include <Test/Data.hpp>

namespace
{
    json golden()
    {
        QFile file(":/data/wild6_3dsrngtool.json");
        if (!file.open(QIODevice::ReadOnly))
        {
            return json();
        }
        return json::parse(file.readAll().toStdString());
    }
}

void WildGenerator6Test::generate_data()
{
    QTest::addColumn<std::string>("data");

    int i = 0;
    json data = golden();
    QVERIFY(!data.is_null());
    for (const auto &c : data["cases"])
    {
        std::string name
            = "species " + std::to_string(c["species"].get<int>()) + " " + c["kind"].get<std::string>() + " case " + std::to_string(i++);
        QTest::newRow(name.data()) << c.dump();
    }
}

void WildGenerator6Test::generate()
{
    QFETCH(std::string, data);
    json c = json::parse(data);

    u16 specie = c["species"].get<u16>();
    const PersonalInfo *info = PersonalLoader::getPersonal(Game::X, specie);

    // 3DSRNGTool takes TSV and TRV directly: TID = TSV << 4 | TRV, SID = 0 gives the same values
    u16 tid = (c["tsv"].get<u16>() << 4) | c["trv"].get<u16>();
    Profile6 profile("-", Game::X, tid, 0, c["shinyCharm"].get<bool>());

    Wild6Settings settings;
    settings.pidRolls = (c["shinyCharm"].get<bool>() ? 3 : 1) + c["extraRolls"].get<u8>();
    settings.perfectIVs = std::max<u8>(c["perfectIVs"].get<u8>(), Wild6Model::undiscovered(specie) ? 3 : 0);
    settings.hiddenAbility = c["hiddenAbility"].get<bool>();
    settings.synced = c["assumeSynced"].get<bool>();
    settings.syncNature = c["syncNature"].get<u8>();
    settings.genderRatio = info->getGender();

    u32 offset = c["considerDelay"].get<bool>() ? c["delay"].get<u32>() : 0;
    u32 min = c["min"].get<u32>();
    u32 max = c["max"].get<u32>();

    std::array<u8, 6> ivMin;
    ivMin.fill(0);
    std::array<u8, 6> ivMax;
    ivMax.fill(31);
    std::array<bool, 25> natures;
    natures.fill(true);
    std::array<bool, 16> powers;
    powers.fill(true);
    StateFilter filter(255, 255, 255, 1, 100, 0, 255, 0, 255, true, ivMin, ivMax, natures, powers);

    WildGenerator6 generator(min, max - min, offset, settings, 30, info, profile, filter);
    std::vector<State6> states = generator.generate(c["seed"].get<u32>());

    const auto &results = c["results"];
    QCOMPARE(states.size(), results.size());
    for (size_t i = 0; i < states.size(); i++)
    {
        const State6 &s = states[i];
        const auto &r = results[i];
        // [frame, EC, PID, iv0..iv5, ability (1/2/3), nature, gender (1 male, 2 female, 0 none), shiny (0/1/2), synchronized]
        QCOMPARE(s.getAdvances(), r[0].get<u32>());
        QCOMPARE(s.getEC(), r[1].get<u32>());
        QCOMPARE(s.getPID(), r[2].get<u32>());
        for (int iv = 0; iv < 6; iv++)
        {
            QCOMPARE(s.getIV(iv), r[3 + iv].get<u8>());
        }
        QCOMPARE(s.getAbility() + 1, r[9].get<int>());
        QCOMPARE(s.getNature(), r[10].get<u8>());
        u8 gender = r[11].get<u8>();
        QCOMPARE(s.getGender(), static_cast<u8>(gender == 1 ? 0 : gender == 2 ? 1 : 2));
        QCOMPARE(s.getShiny(), r[12].get<u8>());
        QCOMPARE(s.getSync(), r[13].get<int>() == 1);
    }
}

void WildGenerator6Test::areas()
{
    // OR/AS have no X/Y tables
    QVERIFY(Encounters6::getWildAreas(Game::OR, WildType6::Grass).empty());

    // Route 11 grass: Dedenne in the last two slots (4 % + 1 %), re-RESULTS §9a
    bool dedenne = false;
    for (const WildArea6 *area : Encounters6::getWildAreas(Game::X, WildType6::Grass))
    {
        if (std::string(area->location) == "Route 11")
        {
            dedenne = area->pokemon[10].specie == 702 && area->pokemon[11].specie == 702 && area->getRate(10) + area->getRate(11) == 5;
        }
    }
    QVERIFY(dedenne);

    // Route 8 Good Rod: Clauncher in X, Skrelp in Y (slots 1 and 3: 60 % + 5 %)
    for (auto [version, specie] : { std::pair { Game::X, 692 }, std::pair { Game::Y, 690 } })
    {
        bool found = false;
        for (const WildArea6 *area : Encounters6::getWildAreas(version, WildType6::GoodRod))
        {
            if (std::string(area->location) == "Route 8")
            {
                found = area->count == 3 && area->pokemon[0].specie == specie && area->pokemon[2].specie == specie;
            }
        }
        QVERIFY(found);
    }

    // Every table has its full slot count and rates adding to 100
    for (Game version : { Game::X, Game::Y })
    {
        for (u8 type = 0; type < toInt(WildType6::FriendSafari); type++)
        {
            for (const WildArea6 *area : Encounters6::getWildAreas(version, static_cast<WildType6>(type)))
            {
                int total = 0;
                for (u8 i = 0; i < area->count; i++)
                {
                    QVERIFY(area->pokemon[i].specie > 0 && area->pokemon[i].specie <= 721);
                    total += area->getRate(i);
                }
                QCOMPARE(total, 100);
            }
        }
    }
}

void WildGenerator6Test::pidRolls()
{
    QCOMPARE(Wild6Model::pidRolls(WildType6::Grass, false, 0), 1);
    QCOMPARE(Wild6Model::pidRolls(WildType6::Grass, true, 0), 3);
    QCOMPARE(Wild6Model::pidRolls(WildType6::FriendSafari, false, 0), 5);
    QCOMPARE(Wild6Model::pidRolls(WildType6::GoodRod, false, 5), 11);
    QCOMPARE(Wild6Model::pidRolls(WildType6::SuperRod, true, 25), 43);
    QCOMPARE(Wild6Model::pidRolls(WildType6::Surfing, false, 9), 1);
}
