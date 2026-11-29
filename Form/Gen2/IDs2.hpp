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
 * PokeFinderPlus: new file. Gen 2 trainer IDs (Pokémon Crystal, 3DS Virtual Console). Generator: the TIDs of one first
 * press by NEW GAME frame. Searcher: every plan (first press + NEW GAME frame) for the TIDs entered, easiest first.
 * Frame Finder (as Gen 4's Seed Finder): the frames that gave an obtained TID, nearest to the planned ones. Phases columns:
 * what to type in PokeTimerPlus. Data: Core/Gen2/TidTables (shipped tables, Victor 2026-11-29).
 */

#ifndef IDS2_HPP
#define IDS2_HPP

#include <Core/Gen2/TidTables.hpp>
#include <QWidget>

class QCheckBox;
class QComboBox;
class QLineEdit;
class QPushButton;
class QSpinBox;
class QStandardItemModel;
class TableView;
class TextBox;

/**
 * @brief Crystal VC trainer IDs: TIDs by NEW GAME frame (Generator), plans for a TID (Searcher), frames hit (Frame Finder).
 */
class IDs2 final : public QWidget
{
    Q_OBJECT
public:
    IDs2(QWidget *parent = nullptr);
    ~IDs2() override;

    /// The shipped tables (loaded once from the resources); empty when the resource is missing
    static const Gen2::TidTables &tables();

private:
    QComboBox *language;

    // Searcher
    QSpinBox *maxTime;
    QLineEdit *searchTids;
    QCheckBox *type[4];
    QPushButton *search;
    QStandardItemModel *searchModel;
    TableView *searchTable;

    // Generator
    QComboBox *firstPress;
    QSpinBox *frame;
    TextBox *initialFrame;
    TextBox *maxFrame;
    QLineEdit *generateTids;
    QPushButton *generate;
    QStandardItemModel *generateModel;
    TableView *generateTable;

    // Frame Finder
    TextBox *obtainedTid;
    TextBox *plannedFirst;
    TextBox *plannedNewGame;
    QSpinBox *maxOffset;
    QPushButton *find;
    QStandardItemModel *findModel;
    TableView *findTable;

    std::string lang() const;
    /// TIDs typed (comma / space separated); false when one isn't 0-65535
    bool parseTids(const QString &text, std::bitset<65536> &want) const;
    void fillFirstPress();
    void runSearch();
    void runGenerate();
    void runFind();
};

#endif // IDS2_HPP
