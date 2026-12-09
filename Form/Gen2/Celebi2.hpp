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
 * PokeFinderPlus: new file. Gen 2: shiny GS Ball Celebi in Pokémon Crystal (3DS Virtual Console). One night's hunt
 * (in-game 00:00-03:59) on the shipped tables: the window asks for each attempt (calibration or plan, reset second, timer,
 * phases) and takes Celebi's stats; the logic is Core/Gen2/CelebiFlow. PokeGuidePlus explains the hunt.
 */

#ifndef CELEBI2_HPP
#define CELEBI2_HPP

#include <Core/Gen2/CelebiFlow.hpp>
#include <QWidget>
#include <array>
#include <memory>
#include <optional>

class QCheckBox;
class QComboBox;
class QLabel;
class QPushButton;
class QSpinBox;
class QStandardItemModel;
class QTimeEdit;
class QTimer;
class TableView;

/**
 * @brief Shiny GS Ball Celebi (Crystal, 3DS Virtual Console): the night's attempts and the next one.
 */
class Celebi2 final : public QWidget
{
    Q_OBJECT
public:
    Celebi2(QWidget *parent = nullptr);

    /// The folder holding one table folder per language (<lang>/manifest.json): POKEFINDERPLUS_CELEBI_TABLES, else next to the
    /// app (macOS: Contents/Resources/celebi; elsewhere celebi/ beside the executable).
    static QString tablesRoot();

private:
    // ---- state (saved)
    QString lang, variant = "r11";
    int timer0 = 1516; // PokeTimerPlus calibration at the start of the night
    nlohmann::json events = nlohmann::json::array(); // {e: att / ack / resave, t: in-game minute, s: stats, real: ms since epoch}
    QString sessionPath;
    // ---- derived
    std::optional<Gen2::Pack> pack;
    std::shared_ptr<Gen2::FlowTables> tables;
    std::optional<Gen2::CelebiFlow> flow;
    bool nightOver = false; // the in-game clock passed 03:59 (estimated from the last event, never early)
    bool settingTime = false; // the window moves the in-game time (not the player)
    QString sentKey; // the last details sent automatically

    // ---- widgets
    QComboBox *language, *roamers;
    QSpinBox *timerBox;
    QPushButton *newNight;
    QTimeEdit *ingame;
    QLabel *step, *reset, *timerLabel;
    QPushButton *send;
    QCheckBox *autoSend; // send to PokeTimerPlus whenever the details change (saved; off: only on Send)
    QStandardItemModel *phaseModel;
    TableView *phaseTable;
    QSpinBox *stats[6];
    QPushButton *add, *confirm, *undo;
    QStandardItemModel *model;
    TableView *table;
    QTimer *clock;

    void tablesChanged(); // language / roamers: load the variant's tables
    void startNight(); // a new session file, no attempts
    void rebuild(); // the flow and the table from `events`
    void refresh(); // the Next box for the in-game time shown
    void addAttempt();
    void confirmAsk(); // Re-saved / Recalibrate acknowledged
    void undoLast();
    void sendNext(bool quiet); // quiet: automatic (no message, PokeTimerPlus stays in the background)
    int tmin() const; // the in-game minute shown (0 = 00:00): the player sets the minute they reset in
    int lastAttemptMinute() const; // -1 before the first attempt
    void checkNightOver(); // Night Over once the last event's minute plus the real time since reaches 04:00
    std::vector<Gen2::TimerRow> phasesFor(const Gen2::CelebiFlow::Next &n) const;
    void save();
    bool load(const QString &path);
};

#endif // CELEBI2_HPP
