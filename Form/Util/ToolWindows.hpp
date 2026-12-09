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
 * PokeFinderPlus: new file. The Poke*Plus look on the tool windows, which keep their base forms
 * (Docs/Design/DESIGN-SPEC.md §4): when a window first shows, its Generate / Search buttons become primary buttons
 * (accent) and, where a PokeGuidePlus guide fits the window, a "Guide ↗" link goes at its top right. The palette itself
 * comes from PokePlus::applyTheme for the whole app.
 */

#ifndef TOOLWINDOWS_HPP
#define TOOLWINDOWS_HPP

#include <QList>
#include <QObject>
#include <QPointer>

class QPushButton;
class QWidget;

/**
 * @brief Decorates every tool window when it first shows (installed on the application)
 */
class ToolWindows : public QObject
{
    Q_OBJECT
public:
    /**
     * @brief Installs the filter on the application
     *
     * @param parent Parent object, which takes memory ownership
     */
    explicit ToolWindows(QObject *parent = nullptr);

    /**
     * @brief PokeGuidePlus page for a window class
     *
     * @param windowClass Class name of the window (Static3, Celebi2…)
     *
     * @return URL, empty when no guide fits the window
     */
    static QString guideUrl(const QString &windowClass);

protected:
    /**
     * @brief Decorates a window on its first show
     *
     * @param object Watched object
     * @param event Event
     *
     * @return false, the event goes on
     */
    bool eventFilter(QObject *object, QEvent *event) override;

private:
    QList<QPointer<QPushButton>> primaries;

    /**
     * @brief Primary buttons and Guide link
     *
     * @param window Tool window
     */
    void decorate(QWidget *window);

    /**
     * @brief Sets the primary button style for the current theme
     */
    void restyle();
};

#endif // TOOLWINDOWS_HPP
