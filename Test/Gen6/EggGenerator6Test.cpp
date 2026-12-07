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
 * PokeFinderPlus: new file. Checks the X/Y egg generator against 3DSRNGTool 1.0.6's own output
 * (Test/Gen6/egg6_3dsrngtool.json, made by running 3DSRNGTool's Egg6 code; see the golden3ds tool).
 */

#include "EggGenerator6Test.hpp"
#include <Core/Enum/Game.hpp>
#include <Core/Gen6/Generators/EggGenerator6.hpp>
#include <Core/Gen6/States/EggState6.hpp>
#include <Core/Parents/Daycare.hpp>
#include <QFile>
#include <QTest>
#include <Test/Data.hpp>

namespace
{
    json golden()
    {
        QFile file(":/data/egg6_3dsrngtool.json");
        if (!file.open(QIODevice::ReadOnly))
        {
            return json();
        }
        return json::parse(file.readAll().toStdString());
    }

    /// A species with the case's gender ratio (only the ratio matters to the generator)
    u16 specieFor(int ratio, bool nido)
    {
        if (nido)
        {
            return 32;
        }
        switch (ratio)
        {
        case 0x1F:
            return 650; // Chespin
        case 0xBF:
            return 300; // Skitty
        case 0xFF:
            return 81; // Magnemite
        case 0xFE:
            return 669; // Flabebe
        case 0x00:
            return 128; // Tauros
        default:
            return 659; // Bunnelby
        }
    }

    /// 3DSRNGTool items (0 none, 1 Everstone, 2 Destiny Knot, 3-8 Power) -> EggSettings items (1 Everstone, 2-7 Power, 8 Knot)
    u8 item(u8 tool)
    {
        return tool == 2 ? 8 : tool >= 3 ? tool - 1 : tool;
    }
}

void EggGenerator6Test::generate_data()
{
    QTest::addColumn<std::string>("data");

    int i = 0;
    json data = golden();
    QVERIFY(!data.is_null());
    for (const auto &c : data["cases"])
    {
        std::string name = "parents " + std::to_string(c["parents"].get<int>()) + " ratio " + std::to_string(c["genderRatio"].get<int>())
            + " case " + std::to_string(i++);
        QTest::newRow(name.data()) << c.dump();
    }
}

void EggGenerator6Test::generate()
{
    QFETCH(std::string, data);
    json c = json::parse(data);

    std::array<std::array<u8, 6>, 2> ivs;
    for (int i = 0; i < 6; i++)
    {
        ivs[0][i] = c["maleIVs"][i].get<u8>();
        ivs[1][i] = c["femaleIVs"][i].get<u8>();
    }
    u8 ability = c["ability"].get<u8>();
    constexpr std::array<u8, 2> natures = { 3, 17 };
    std::array<u8, 2> items = { item(c["maleItem"].get<u8>()), item(c["femaleItem"].get<u8>()) };
    Daycare daycare(ivs, { ability, ability }, { 0, 1 }, items, natures, specieFor(c["genderRatio"].get<int>(), c["nidoType"].get<bool>()),
                    c["masuda"].get<bool>(), 20);

    u16 tid = (c["tsv"].get<u16>() << 4) | c["trv"].get<u16>();
    Profile6 profile("-", Game::X, tid, 0, c["shinyCharm"].get<bool>());

    std::array<u8, 6> ivMin;
    ivMin.fill(0);
    std::array<u8, 6> ivMax;
    ivMax.fill(31);
    std::array<bool, 25> filterNatures;
    filterNatures.fill(true);
    std::array<bool, 16> powers;
    powers.fill(true);
    StateFilter filter(255, 255, 255, 1, 100, 0, 255, 0, 255, true, ivMin, ivMax, filterNatures, powers);

    u32 min = c["min"].get<u32>();
    u32 max = c["max"].get<u32>();
    EggGenerator6 generator(min, max - min, c["delay"].get<u32>(), daycare, c["accept"].get<bool>(), profile, filter);
    std::vector<EggState6> states = generator.generate(c["seed"].get<u32>());

    const auto &results = c["results"];
    QCOMPARE(states.size(), results.size());
    for (size_t i = 0; i < states.size(); i++)
    {
        const EggState6 &s = states[i];
        const auto &r = results[i];
        // [frame, seed lo, seed hi, PID (-1 none), shiny (0/1/2), iv0..iv5, inherited (-1 random, 1 male, 0 female) x6,
        //  both-Everstone parent (-1 n/a, 1 male, 0 female), ability (1/2/3), nature, gender (1 male, 2 female, 0 none), EC]
        QCOMPARE(s.getAdvances(), r[0].get<u32>());
        QCOMPARE(static_cast<u32>(s.getSeed()), r[1].get<u32>());
        QCOMPARE(static_cast<u32>(s.getSeed() >> 32), r[2].get<u32>());
        s64 pid = r[3].get<s64>();
        QCOMPARE(s.getHasPID(), pid >= 0);
        if (pid >= 0)
        {
            QCOMPARE(s.getPID(), static_cast<u32>(pid));
        }
        // 3DSRNGTool marks a main-RNG egg shiny without the square flag
        u8 shiny = r[4].get<u8>();
        QCOMPARE(s.getShiny() != 0, shiny != 0);
        if (shiny == 2)
        {
            QCOMPARE(s.getShiny(), shiny);
        }
        for (int iv = 0; iv < 6; iv++)
        {
            QCOMPARE(s.getIV(iv), r[5 + iv].get<u8>());
            int inherited = r[11 + iv].get<int>();
            QCOMPARE(s.getInheritance(iv), static_cast<u8>(inherited == -1 ? 0 : inherited == 1 ? 1 : 2));
        }
        QCOMPARE(s.getAbility() + 1, r[18].get<int>());

        int both = r[17].get<int>();
        u8 nature = r[19].get<u8>();
        if (both >= 0)
        {
            nature = natures[both == 1 ? 0 : 1];
        }
        else if (items[0] == 1)
        {
            nature = natures[0];
        }
        else if (items[1] == 1)
        {
            nature = natures[1];
        }
        QCOMPARE(s.getNature(), nature);

        u8 gender = r[20].get<u8>();
        QCOMPARE(s.getGender(), static_cast<u8>(gender == 1 ? 0 : gender == 2 ? 1 : 2));
        QCOMPARE(s.getEC(), r[21].get<u32>());
    }
}
