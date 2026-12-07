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
 * PokeFinderPlus: new file, X/Y wild window (single encounters), adapted from Static6.
 */

#ifndef WILD6_FORM_HPP
#define WILD6_FORM_HPP

#include <Core/Global.hpp>
#include <QWidget>
#include <vector>

class Profile6;
class StaticModel6;
struct WildArea6;

namespace Ui
{
    class Wild6;
}

/**
 * @brief Provides settings and filters to RNG X/Y single wild encounters
 */
class Wild6 final : public QWidget
{
    Q_OBJECT
signals:
    /**
     * @brief Emits that the profiles have been changed
     */
    void profilesChanged(int);

public:
    /**
     * @brief Construct a new Wild6 object
     *
     * @param parent Parent widget, which takes memory ownership
     */
    Wild6(QWidget *parent = nullptr);

    /**
     * @brief Destroy the Wild6 object
     */
    ~Wild6() override;

public slots:
    /**
     * @brief Reloads profiles
     */
    void updateProfiles();

private:
    Ui::Wild6 *ui;

    const Profile6 *currentProfile = nullptr;
    StaticModel6 *model;
    std::vector<const WildArea6 *> areas;
    std::vector<std::pair<u16, u8>> species; ///< (species, form) listed in the Pokemon box

private slots:
    /**
     * @brief Lists the locations of the chosen encounter kind
     */
    void encounterIndexChanged(int index);

    /**
     * @brief Generates wild encounters from a starting seed
     */
    void generate();

    /**
     * @brief Lists the Pokemon of the chosen location
     */
    void locationIndexChanged(int index);

    /**
     * @brief Updates the level and IV count for the chosen Pokemon
     */
    void pokemonIndexChanged(int index);

    /**
     * @brief Updates showing profile related information
     *
     * @param profile Selected profile
     */
    void profileChanged(const Profile6 &profile);
};

#endif // WILD6_FORM_HPP
