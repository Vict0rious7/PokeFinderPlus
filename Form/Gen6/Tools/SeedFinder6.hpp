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
 * PokeFinderPlus: new file, Gen 6 initial seed finder from IVs (retailrng's fossil method: poke6-seed-finder's full search,
 * Gen 6 GPU Tools' quick search).
 */

#ifndef SEEDFINDER6_HPP
#define SEEDFINDER6_HPP

#include <Core/Global.hpp>
#include <QWidget>
#include <array>
#include <vector>

class ComboBoxProxy;
class QComboBox;
class QDateEdit;
class QDoubleSpinBox;
class QFormLayout;
class QLabel;
class QLineEdit;
class QProgressBar;
class QPushButton;
class QRadioButton;
class QSpinBox;
class QStackedWidget;
class SeedModel6;
class SeedProxyModel6;
class SeedSearcher6;
class TableView;
class TextBox;

/**
 * @brief Finds the Gen 6 initial MT seed from the IVs of Pokemon received right after boot
 */
class SeedFinder6 final : public QWidget
{
    Q_OBJECT
public:
    SeedFinder6(QWidget *parent = nullptr);

    ~SeedFinder6() override;

private:
    QComboBox *game;
    QComboBox *pokemon; // PokeFinderPlus: fossil of both searches (traits)
    QRadioButton *full;
    QRadioButton *quick;
    QComboBox *method; // PokeFinderPlus: PokeTimerPlus beeps (frames from them) or frames typed in (old guides)
    QWidget *fullPage;
    QWidget *quickPage;
    QFormLayout *form1;
    QFormLayout *form2;
    QFormLayout *quickForm;

    // PokeFinderPlus: beeps of the revivals; frame windows and the gap come from them
    QSpinBox *beep1;
    QSpinBox *beep2;
    QSpinBox *beepTolerance;
    QSpinBox *quickBeep; // the same beep as beep1
    QLabel *frames1Hint;
    QLabel *gapHint;
    QLabel *quickFramesHint;
    QWidget *beepRow1;
    QWidget *framesRow1;
    QWidget *beepRow2;
    QWidget *framesRow2;
    QWidget *quickFramesRow;
    QWidget *hoursRow;

    // PokeFinderPlus: IV ranges, frame 2 as a gap
    std::array<QSpinBox *, 6> ivs1Min;
    std::array<QSpinBox *, 6> ivs1Max;
    std::array<QSpinBox *, 6> ivs2Min;
    std::array<QSpinBox *, 6> ivs2Max;
    QSpinBox *frame1Min;
    QSpinBox *frame1Max;
    QComboBox *frame2Mode;
    QStackedWidget *frame2Pages;
    QSpinBox *frame2Min;
    QSpinBox *frame2Max;
    QSpinBox *gap;
    QSpinBox *tolerance;

    TextBox *baseSeed;
    QDateEdit *baseDate; // PokeFinderPlus: Start (PokeTimerPlus 3DS clock) of the base seed's boot and of this boot
    QLineEdit *baseTime;
    QDateEdit *thisDate;
    QLineEdit *thisTime;
    std::array<QSpinBox *, 6> ivMin;
    std::array<QSpinBox *, 6> ivMax;
    QSpinBox *quickMin;
    QSpinBox *quickMax;
    QSpinBox *hours;

    // PokeFinderPlus: filters of the results (traits per Pokemon, quick search time since the base seed)
    QFormLayout *filterForm;
    QWidget *filter1;
    QWidget *filter2;
    QWidget *timeRow;
    std::array<ComboBoxProxy *, 2> natureFilter; // sorted as in the other windows
    std::array<QComboBox *, 2> abilityFilter;
    std::array<QComboBox *, 2> genderFilter;
    std::array<ComboBoxProxy *, 2> characteristicFilter;
    QLineEdit *time;
    QDoubleSpinBox *timeWindow;

    // PokeFinderPlus: PokeTimerPlus frame of an aimed revival after the quick search row's revival
    QWidget *timerBox;
    QSpinBox *pathCost;
    TextBox *staticTarget;
    QLineEdit *timerFrame;

    QPushButton *search;
    QPushButton *cancel;
    QPushButton *useAsBase; // PokeFinderPlus: the selected full search row becomes the base seed
    QProgressBar *progress;
    SeedModel6 *model;
    SeedProxyModel6 *proxy;
    TableView *table;
    SeedSearcher6 *running = nullptr; // search in progress, stopped if the window closes

private slots:
    void gameChanged(int index);

    /// Fills the ability filters with the fossil's abilities
    void pokemonChanged(int index);

    /// Shows the inputs and filters of the full or quick search
    void modeChanged();

    /// Beeps or frames typed in
    void methodChanged();

    /// Frame windows shown next to the beeps
    void beepsChanged();
    bool isOras() const;

    /// Time since the base seed from the two Starts, into the time filter
    void startsChanged();

    /// Makes the selected full search row the base seed and asks for that boot's Start
    void setBaseSeed();

    /// Column widths of the current search's columns
    void fitColumns();

    /// PokeTimerPlus frame from the selected row's frame and the Static advance typed
    void timerChanged();

    /// Applies the filters to the results
    void filtersChanged();

    void startSearch();

    /**
     * @brief Opens the IV calculator on Gen 6; its result fills \p exact (lowest possible IVs), \p upper with the highest if given,
     * and the nature and characteristic filters of Pokemon \p filter (0 or 1) with what was typed in it
     */
    void openCalculator(std::array<QSpinBox *, 6> *exact, std::array<QSpinBox *, 6> *upper, int filter);
};

#endif // SEEDFINDER6_HPP
