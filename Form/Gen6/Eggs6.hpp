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
 * PokeFinderPlus: new file, X/Y egg window, adapted from Eggs8.
 */

#ifndef EGGS6_HPP
#define EGGS6_HPP

#include <QWidget>

class EggModel6;
class Profile6;

namespace Ui
{
    class Eggs6;
}

/**
 * @brief Provides settings and filters to RNG X/Y eggs
 */
class Eggs6 final : public QWidget
{
    Q_OBJECT
signals:
    /**
     * @brief Emits that the profiles have been changed
     */
    void profilesChanged(int);

public:
    /**
     * @brief Construct a new Eggs6 object
     *
     * @param parent Parent widget, which takes memory ownership
     */
    Eggs6(QWidget *parent = nullptr);

    /**
     * @brief Destroy the Eggs6 object
     */
    ~Eggs6() override;

public slots:
    /**
     * @brief Reloads profiles
     */
    void updateProfiles();

private:
    Ui::Eggs6 *ui;

    const Profile6 *currentProfile = nullptr;
    EggModel6 *model;

private slots:
    /**
     * @brief Sets the delay for accepting or declining the egg
     *
     * @param accept Whether the egg is taken
     */
    void acceptToggled(bool accept);

    /**
     * @brief Generates eggs from a starting seed
     */
    void generate();

    /**
     * @brief Updates showing profile related information
     *
     * @param profile Selected profile
     */
    void profileChanged(const Profile6 &profile);
};

#endif // EGGS6_HPP
