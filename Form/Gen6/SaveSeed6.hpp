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
 * PokeFinderPlus: new file, X/Y "seed after a save" window (harness-RESULTS §7.4).
 */

#ifndef SAVESEED6_HPP
#define SAVESEED6_HPP

#include <Core/Gen6/Searchers/SaveSeedSearcher6.hpp>
#include <QDateTime>
#include <QWidget>
#include <optional>

class Profile6;
class SaveSeedModel6;
class SaveSeedSearcher6;
struct SaveSeedWindow6;

namespace Ui
{
    class SaveSeed6;
}

/**
 * @brief Finds the MT seed of the session after a save, from the previous seed and one or two wild Pokemon; or, in base
 * seed mode, the seed of a later boot of the same save from a base seed and the 3DS clock
 */
class SaveSeed6 final : public QWidget
{
    Q_OBJECT
signals:
    /**
     * @brief Emits that the profiles have been changed
     */
    void profilesChanged(int);

public:
    /**
     * @brief Construct a new SaveSeed6 object
     *
     * @param parent Parent widget, which takes memory ownership
     */
    SaveSeed6(QWidget *parent = nullptr);

    /**
     * @brief Destroy the SaveSeed6 object
     */
    ~SaveSeed6() override;

public slots:
    /**
     * @brief Reloads profiles
     */
    void updateProfiles();

private:
    /**
     * @brief Search windows built from the inputs
     */
    struct Search
    {
        std::pair<u32, u32> n;
        std::pair<u32, u32> t;
        std::pair<u32, u32> advance;
        std::pair<u32, u32> delta;
        SaveSeedPokemon6 first;
        std::optional<SaveSeedPokemon6> second;
        s64 nCentre;
        bool timed;
        bool base; ///< Base seed mode: \p t is the seed window
        u32 predicted; ///< Base seed mode: base seed + (This Start - Base Start)
    };

    Ui::SaveSeed6 *ui;

    const Profile6 *currentProfile = nullptr;
    SaveSeedModel6 *model;
    SaveSeedSearcher6 *running = nullptr;
    QString loadedBaseSeed; ///< Base seed and Start as read from the Seed Finder (IVs)'s settings
    QDateTime loadedBaseStart;
    QString otherSeed; ///< The seed box's text of the other mode (previous seed or base seed)

    /**
     * @brief Whether the window searches from a base seed
     */
    bool baseMode() const;

    /**
     * @brief Console numbers from the Settings box
     */
    SaveSeedConstants6 constants() const;

    /**
     * @brief The Pokemon of column \p column (1 or 2) as the player saw it; nullopt if its stats fit no IVs
     */
    std::optional<SaveSeedPokemon6> pokemon(int column) const;

    /**
     * @brief Windows from the inputs; nullopt if they are incomplete
     */
    std::optional<Search> search() const;

private slots:
    /**
     * @brief Resets the console numbers to the emulator's
     */
    void defaults();

    /**
     * @brief Shows the inputs that apply
     */
    void inputsChanged();

    /**
     * @brief Sets the advance windows' usual spreads for the mode
     */
    void modeChanged();

    /**
     * @brief Updates showing profile related information
     */
    void profileChanged(const Profile6 &profile);

    /**
     * @brief Starts the search
     */
    void startSearch();

    /**
     * @brief Shows the IV ranges and the expected false matches
     */
    void updateEstimate();
};

#endif // SAVESEED6_HPP
