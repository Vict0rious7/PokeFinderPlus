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
 * PokeFinderPlus: new file, Gen 6 Field TinyMT: reads the field TinyMT from the player's idle stretches
 * (Research/gen6-xy-rng film1-RESULTS, tinymt-read-RESULTS §6).
 */

#ifndef FIELDTINY6_HPP
#define FIELDTINY6_HPP

#include <Core/Gen6/Searchers/FieldSearcher6.hpp>
#include <QWidget>
#include <optional>

class FieldTableModel6;

namespace Ui
{
    class FieldTiny6;
}

/**
 * @brief Finds the field TinyMT state that explains the stretches seen at one spot
 */
class FieldTiny6 final : public QWidget
{
    Q_OBJECT
public:
    /**
     * @brief Construct a new FieldTiny6 object
     *
     * @param parent Parent widget, which takes memory ownership
     */
    FieldTiny6(QWidget *parent = nullptr);

    /**
     * @brief Destroy the FieldTiny6 object
     */
    ~FieldTiny6() override;

    /**
     * @brief Frames typed as a list: spaces, semicolons or commas between them, a point or a comma before decimals
     */
    static std::optional<std::vector<double>> parseFrames(const QString &text);

private:
    Ui::FieldTiny6 *ui;
    FieldTableModel6 *model;
    FieldSearcher6 *running = nullptr;

    /**
     * @brief The read from the inputs; nullopt with a message if something is missing
     */
    std::optional<FieldInput6> input(QString &error) const;

    /**
     * @brief Spot of the combo box
     */
    FieldSpot6 spot() const;

private slots:
    /**
     * @brief Shows the inputs that apply
     */
    void inputsChanged();

    /**
     * @brief Sets the spot's usual windows
     */
    void spotChanged();

    /**
     * @brief Starts the search
     */
    void startSearch();
};

#endif // FIELDTINY6_HPP
