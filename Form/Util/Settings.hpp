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
 * Modified 2026-12-09 by Vict0rious7 for PokeFinderPlus (unofficial fork): the Poke*Plus Settings dialog (PokePlusUi):
 * Theme first, the base rows, Profiles Path last; saved on OK.
 */

#ifndef SETTINGS_HPP
#define SETTINGS_HPP

#include <PokePlusUi/SettingsDialog.hpp> // PokeFinderPlus

namespace Ui
{
    class Settings;
}

/**
 * @brief Provides an interface to view/modify application settings
 */
class Settings : public PokePlus::SettingsDialog // PokeFinderPlus
{
    Q_OBJECT
public:
    /**
     * @brief Construct a new Settings object
     *
     * @param parent Parent widget, which takes memory ownership
     */
    Settings(QWidget *parent = nullptr);

    /**
     * @brief Destroy the Settings object
     */
    ~Settings() override;

private:
    Ui::Settings *ui;

public slots:
    /**
     * @brief PokeFinderPlus: saves the settings, applies the theme, offers a restart for a new language
     */
    void accept() override;

private slots:
    /**
     * @brief Picks the profiles file (saved on OK)
     */
    void changeProfiles();
};

#endif // SETTINGS_HPP
