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
 * Modified 2026-11-07 by Vict0rious7 for PokeFinderPlus (unofficial fork):
 * setGame().
 * Modified 2026-12-07: KOs per entry (EVs).
 * Modified 2026-12-12: setPokemon().
 */

#ifndef IVCALCULATOR_HPP
#define IVCALCULATOR_HPP

#include <Core/Global.hpp>
#include <QWidget>
#include <utility> // PokeFinderPlus
#include <vector> // PokeFinderPlus

enum class Game : u32;

class QLabel;

namespace Ui
{
    class IVCalculator;
}

/**
 * @brief Calculate IV ranges from a pokemon stats.
 */
class IVCalculator : public QWidget
{
    Q_OBJECT
signals:
    /**
     * @brief Emits calculated IVs
     */
    void ivsCalculated(std::array<std::vector<u8>, 6>);

    /**
     * @brief Emits the selected species, nature (-1 if none), the lowest entered level (likely the catch level) and the
     * characteristic (Translator's index, -1 if none or Gen 3)
     */
    void pokemonCalculated(u16 specie, int nature, int level, int characteristic); // PokeFinderPlus: characteristic

public:
    /**
     * @brief Construct a new IVCalculator object
     *
     * @param parent Parent widget, which takes memory ownership
     */
    IVCalculator(QWidget *parent = nullptr);

    /**
     * @brief Destroy the IVCalculator object
     */
    ~IVCalculator() override;

    /**
     * @brief PokeFinderPlus: selects the game (one of the game list's values, e.g. Game::Gen6)
     */
    void setGame(Game version);

    /**
     * @brief PokeFinderPlus: selects the Pokemon (in the current game) and, if \p level is not 0, the first entry's level
     */
    void setPokemon(u16 specie, u8 level = 0);

private:
    Ui::IVCalculator *ui;

    int rows;

    // PokeFinderPlus: Pokemon defeated before each entry (since the previous one), as (species, count)
    std::vector<std::vector<std::pair<u16, u16>>> kos;

    /**
     * @brief Updates label with string representation of IV range
     *
     * @param label QLabel to update
     * @param ivs IVs to display
     */
    void displayIVs(QLabel *label, const std::vector<u8> &ivs);

    /**
     * @brief PokeFinderPlus: edits the Pokemon defeated before entry \p row
     *
     * @param row Entry row (1 = first)
     */
    void editKOs(int row);

private slots:
    /**
     * @brief Adds a input entry row
     */
    void addEntry();

    /**
     * @brief Updates display base stats when altform changes
     *
     * @param index Altform index
     */
    void altformIndexChanged(int index);

    /**
     * @brief Computes the IV ranges
     */
    void findIVs();

    /**
     * @brief Updates the pokemon when the game changes
     *
     * @param index Game index
     */
    void gameIndexChanged(int index);

    /**
     * @brief Updates the altforms when the pokemon changes
     *
     * @param index Pokemon index
     */
    void pokemonIndexChanged(int index);

    /**
     * @brief Removes a input entry row
     */
    void removeEntry();
};

#endif // IVCALCULATOR_HPP
