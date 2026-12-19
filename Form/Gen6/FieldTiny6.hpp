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

#include <Core/Gen6/Generators/FieldAim6.hpp>
#include <Core/Gen6/Searchers/FieldSearcher6.hpp>
#include <QWidget>
#include <optional>
#include <set>

class FieldAimModel6;
class FieldTableModel6;
class Profile6;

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
signals:
    /**
     * @brief Emits that the profiles have been changed
     */
    void profilesChanged(int);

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

public slots:
    /**
     * @brief Reloads profiles
     */
    void updateProfiles();

private:
    Ui::FieldTiny6 *ui;
    FieldTableModel6 *model;
    FieldAimModel6 *aimModel;
    const Profile6 *currentProfile = nullptr;
    FieldSearcher6 *running = nullptr;
    std::optional<FieldAimInput6> lastInput; ///< The last plan's inputs and plan, for Send and Calibrate
    std::optional<FieldAimPlan6> lastPlan;
    std::set<int> lagsKept; ///< Tap lags (frames) every calibrated aim of this session agrees with
    int aimsCalibrated = 0;

    /**
     * @brief Sends one line to PokeTimerPlus and returns its reply (empty if it isn't open)
     */
    static QByteArray askTimer(const QByteArray &line);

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
     * @brief Plans the aim from the Generator's inputs
     */
    void generate();

    /**
     * @brief Fills the stretches (and Start) from PokeTimerPlus's taps
     */
    void getTaps();

    /**
     * @brief Sends the plan's frames to PokeTimerPlus as targets
     */
    void sendPlan();

    /**
     * @brief Narrows the tap lag from what the aimed press gave
     */
    void calibrate();

    /**
     * @brief Fills the Generator from a read of the Searcher (Route 8 after a battle)
     */
    void useRead(const QModelIndex &index);

    /**
     * @brief Updates the profile and the Pokemon of the spot
     */
    void profileChanged(const Profile6 &profile);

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
