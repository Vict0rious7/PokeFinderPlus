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

#include "SeedFinder6.hpp"
#include <Core/Enum/Game.hpp>
#include <Core/Gen6/Encounters6.hpp>
#include <Core/Gen6/Searchers/SeedSearcher6.hpp>
#include <Core/Gen6/StaticTemplate6.hpp>
#include <Core/Parents/PersonalInfo.hpp>
#include <Core/Util/Translator.hpp>
#include <Form/Controls/ComboBoxProxy.hpp>
#include <Form/Controls/TableView.hpp>
#include <Form/Controls/TextBox.hpp>
#include <Form/Util/IVCalculator.hpp>
#include <Model/Gen6/SeedModel6.hpp>
#include <QComboBox>
#include <QDateEdit>
#include <QDateTime>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QRadioButton>
#include <QRegularExpressionValidator>
#include <QSettings>
#include <QSpinBox>
#include <QStackedWidget>
#include <QThread>
#include <QTimeZone>
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>
#include <numeric>
#include <optional>

namespace
{
    QStringList statNames() // PokeFinderPlus: translated when called
    {
        return { QObject::tr("HP"), QObject::tr("Atk"), QObject::tr("Def"), QObject::tr("SpA"), QObject::tr("SpD"), QObject::tr("Spe") };
    }

    /// Fossils category of the Static encounters (PokeFinderPlus)
    Game fossilGame(int index)
    {
        return index == 0 ? Game::X : Game::OR;
    }

    int fossilCategory(int index)
    {
        return index == 0 ? 4 : 8;
    }

    QSpinBox *spin(int min, int max, int value)
    {
        auto *box = new QSpinBox;
        box->setRange(min, max);
        box->setValue(value);
        return box;
    }

    /// One row of 6 IV boxes with stat labels above, and an IV Calculator button when \p calculator is set
    QWidget *ivRow(std::array<QSpinBox *, 6> &boxes, int value, const QString &name, QPushButton **calculator = nullptr)
    {
        auto *widget = new QWidget;
        auto *grid = new QGridLayout(widget);
        grid->setContentsMargins(0, 0, 0, 0);
        for (int i = 0; i < 6; i++)
        {
            grid->addWidget(new QLabel(statNames()[i]), 0, i, Qt::AlignHCenter);
            boxes[i] = spin(0, 31, value);
            boxes[i]->setObjectName(QString("%1%2").arg(name).arg(i));
            grid->addWidget(boxes[i], 1, i);
        }
        // The button, or an empty space as wide, so that the Min and Max rows' boxes line up
        auto *button = new QPushButton(QObject::tr("IV Calculator"));
        grid->addWidget(button, 1, 6);
        if (calculator)
        {
            button->setObjectName(QString("pushButton%1Calculator").arg(name));
            *calculator = button;
        }
        else
        {
            QSizePolicy policy = button->sizePolicy();
            policy.setRetainSizeWhenHidden(true);
            button->setSizePolicy(policy);
            button->hide();
        }
        return widget;
    }

    template <size_t N>
    std::array<u8, 6> values(const std::array<QSpinBox *, N> &boxes)
    {
        std::array<u8, 6> ivs;
        for (int i = 0; i < 6; i++)
        {
            ivs[i] = static_cast<u8>(boxes[i]->value());
        }
        return ivs;
    }

    QWidget *range(QSpinBox *&min, QSpinBox *&max)
    {
        auto *widget = new QWidget;
        auto *row = new QHBoxLayout(widget);
        row->setContentsMargins(0, 0, 0, 0);
        min = spin(0, SeedSearcher6::MAX_FRAME, 0);
        max = spin(0, SeedSearcher6::MAX_FRAME, 0);
        row->addWidget(min);
        row->addWidget(new QLabel(QObject::tr("to")));
        row->addWidget(max);
        row->addStretch();
        return widget;
    }

    /// Milliseconds of "h:mm:ss.zzz", "m:ss.zzz" or "s.zzz" (',' too); none if empty or not a time
    std::optional<u32> parseTime(QString text)
    {
        text = text.trimmed().replace(',', '.');
        QStringList parts = text.split(':');
        if (text.isEmpty() || parts.size() > 3)
        {
            return std::nullopt;
        }
        bool ok;
        double seconds = parts.last().toDouble(&ok);
        if (!ok || seconds < 0)
        {
            return std::nullopt;
        }
        u64 ms = std::llround(seconds * 1000);
        u64 unit = 60000;
        for (qsizetype i = parts.size() - 2; i >= 0; i--, unit *= 60)
        {
            u64 value = parts[i].toULongLong(&ok);
            if (!ok)
            {
                return std::nullopt;
            }
            ms += value * unit;
        }
        return ms > 0xffffffffull ? std::nullopt : std::optional<u32>(static_cast<u32>(ms));
    }

    /// "h:mm:ss.zzz" of \p ms milliseconds
    QString formatTime(s64 ms)
    {
        return QString("%1:%2:%3.%4")
            .arg(ms / 3600000)
            .arg(ms / 60000 % 60, 2, 10, QChar('0'))
            .arg(ms / 1000 % 60, 2, 10, QChar('0'))
            .arg(ms % 1000, 3, 10, QChar('0'));
    }

    /// Date and clock time (PokeTimerPlus's 3DS clock, "HH:MM:SS.mmm") as one moment; none if the time isn't one
    std::optional<QDateTime> moment(const QDateEdit *date, const QLineEdit *time)
    {
        auto ms = parseTime(time->text());
        if (!ms || *ms >= 86400000)
        {
            return std::nullopt;
        }
        // UTC: a plain clock reading, no daylight saving jump between two boots
        return QDateTime(date->date(), QTime::fromMSecsSinceStartOfDay(static_cast<int>(*ms)), QTimeZone::UTC);
    }

    QDateEdit *dateEdit(const QString &name)
    {
        auto *edit = new QDateEdit(QDate::currentDate());
        edit->setObjectName(name);
        edit->setCalendarPopup(true);
        return edit;
    }

    QLineEdit *clockEdit(const QString &name)
    {
        auto *edit = new QLineEdit;
        edit->setObjectName(name);
        edit->setPlaceholderText(QObject::tr("hh:mm:ss.zzz"));
        return edit;
    }

    /// Widgets side by side, then a stretch
    QWidget *rowOf(std::initializer_list<QWidget *> widgets)
    {
        auto *widget = new QWidget;
        auto *row = new QHBoxLayout(widget);
        row->setContentsMargins(0, 0, 0, 0);
        for (QWidget *w : widgets)
        {
            row->addWidget(w);
        }
        row->addStretch();
        return widget;
    }

    QComboBox *anyCombo(const QString &name)
    {
        auto *combo = new QComboBox;
        combo->setObjectName(name);
        combo->addItem(QObject::tr("Any"), 255);
        return combo;
    }
}

SeedFinder6::SeedFinder6(QWidget *parent) : QWidget(parent)
{
    setAttribute(Qt::WA_QuitOnClose, false);
    setAttribute(Qt::WA_DeleteOnClose);
    setWindowTitle(tr("Gen 6 Seed Finder (IVs)")); // as its button, and as Gen 6 Seed Finder (Save)

    auto *layout = new QVBoxLayout(this);

    // PokeFinderPlus: game and Pokemon on one row, the two searches below
    auto *settings = new QGroupBox(tr("Settings"));
    auto *settingsGrid = new QGridLayout(settings);
    game = new QComboBox;
    game->addItems({ tr("X / Y"), tr("Omega Ruby / Alpha Sapphire") });
    pokemon = new QComboBox;
    pokemon->setObjectName("comboBoxPokemon");
    full = new QRadioButton(tr("Full search (two Pokemon, all seeds)"));
    quick = new QRadioButton(tr("Quick search (one Pokemon, from a base seed)"));
    quick->setObjectName("radioButtonQuick");
    full->setChecked(true);
    settingsGrid->addWidget(new QLabel(tr("Game")), 0, 0);
    settingsGrid->addWidget(game, 0, 1);
    settingsGrid->addWidget(new QLabel(tr("Pokemon")), 0, 2);
    settingsGrid->addWidget(pokemon, 0, 3);
    settingsGrid->addWidget(new QLabel(tr("Search")), 1, 0);
    settingsGrid->addWidget(full, 1, 1);
    settingsGrid->addWidget(quick, 1, 3);
    method = new QComboBox;
    method->setObjectName("comboBoxMethod");
    method->addItems({ tr("PokeTimerPlus beeps"), tr("Frames (old guides)") });
    settingsGrid->addWidget(new QLabel(tr("Method")), 2, 0);
    settingsGrid->addWidget(method, 2, 1);
    settingsGrid->setColumnStretch(1, 1);
    settingsGrid->setColumnStretch(3, 1);
    layout->addWidget(settings);

    // PokeFinderPlus: the two Pokemon side by side (IV ranges from the IV Calculator), frame 2 as a window or as a gap
    fullPage = new QWidget;
    auto *fullRow = new QHBoxLayout(fullPage);
    fullRow->setContentsMargins(0, 0, 0, 0);
    auto *pokemon1 = new QGroupBox(tr("Pokemon 1"));
    form1 = new QFormLayout(pokemon1);
    QPushButton *calculator1;
    form1->addRow(tr("Min IVs"), ivRow(ivs1Min, 0, "spinBoxIV1Min", &calculator1));
    form1->addRow(tr("Max IVs"), ivRow(ivs1Max, 31, "spinBoxIV1Max"));
    // PokeFinderPlus: the revival's PokeTimerPlus beep (its Full Search profile); the frames depend on the game (beepFrames)
    beep1 = spin(SeedSearcher6::TITLE_BEEP, SeedSearcher6::MAX_FRAME + SeedSearcher6::TITLE_BEEP, SeedSearcher6::BEEP1);
    beep1->setObjectName("spinBoxBeep1");
    frames1Hint = new QLabel;
    beepRow1 = rowOf({ beep1, frames1Hint });
    form1->addRow(tr("Beep"), beepRow1);
    framesRow1 = range(frame1Min, frame1Max);
    frame1Min->setObjectName("spinBoxFrame1Min");
    frame1Max->setObjectName("spinBoxFrame1Max");
    form1->addRow(tr("Frames"), framesRow1);
    auto *pokemon2 = new QGroupBox(tr("Pokemon 2"));
    form2 = new QFormLayout(pokemon2);
    QPushButton *calculator2;
    form2->addRow(tr("Min IVs"), ivRow(ivs2Min, 0, "spinBoxIV2Min", &calculator2));
    form2->addRow(tr("Max IVs"), ivRow(ivs2Max, 31, "spinBoxIV2Max"));
    // PokeFinderPlus: second revival's beep; gap = beep 2 - beep 1 timer frames (+ 11 - the scene's loss)
    beep2 = spin(SeedSearcher6::TITLE_BEEP, SeedSearcher6::MAX_FRAME + SeedSearcher6::TITLE_BEEP, SeedSearcher6::BEEP2);
    beep2->setObjectName("spinBoxBeep2");
    beepTolerance = spin(0, 500, 5);
    beepTolerance->setObjectName("spinBoxBeepTolerance");
    beepRow2 = rowOf({ beep2, new QLabel("±"), beepTolerance });
    form2->addRow(tr("Beep"), beepRow2);
    auto *frames2 = new QWidget;
    auto *frames2Row = new QHBoxLayout(frames2);
    frames2Row->setContentsMargins(0, 0, 0, 0);
    frame2Mode = new QComboBox;
    frame2Mode->setObjectName("comboBoxFrame2Mode");
    frame2Mode->addItems({ tr("Frames"), tr("Gap after Pokemon 1") });
    frame2Pages = new QStackedWidget;
    frame2Pages->addWidget(range(frame2Min, frame2Max));
    frame2Min->setObjectName("spinBoxFrame2Min");
    frame2Max->setObjectName("spinBoxFrame2Max");
    auto *gapWidget = new QWidget;
    auto *gapRow = new QHBoxLayout(gapWidget);
    gapRow->setContentsMargins(0, 0, 0, 0);
    gap = spin(6, SeedSearcher6::MAX_FRAME, 1200);
    gap->setObjectName("spinBoxGap");
    tolerance = spin(0, 500, 5); // the scene's loss varies by +- 4, presses included
    tolerance->setObjectName("spinBoxTolerance");
    // Gap in timer frames between the two revivals; the first revival's draws come on top, the revival scene's loss off
    gapRow->addWidget(new QLabel(tr("Frame 1 +")));
    gapRow->addWidget(gap);
    gapHint = new QLabel;
    gapRow->addWidget(gapHint);
    gapRow->addWidget(tolerance);
    gapRow->addStretch();
    frame2Pages->addWidget(gapWidget);
    frames2Row->addWidget(frame2Mode);
    frames2Row->addWidget(frame2Pages, 1);
    framesRow2 = frames2;
    form2->addRow(tr("Frames"), frames2);
    fullRow->addWidget(pokemon1);
    fullRow->addWidget(pokemon2);
    layout->addWidget(fullPage);

    quickPage = new QGroupBox(tr("One Pokemon after a later boot"));
    quickForm = new QFormLayout(quickPage);
    quickForm->setFieldGrowthPolicy(QFormLayout::FieldsStayAtSizeHint); // as compact as the full search's Pokemon boxes
    baseSeed = new TextBox;
    baseSeed->setObjectName("textBoxBaseSeed");
    baseSeed->setValues(InputType::Seed32Bit);
    quickForm->addRow(tr("Base seed"), baseSeed);
    // PokeFinderPlus: the two boots' Starts give the time since the base seed (1 seed per millisecond)
    baseDate = dateEdit("dateEditBase");
    baseTime = clockEdit("lineEditBaseTime");
    quickForm->addRow(tr("Base Start"), rowOf({ baseDate, baseTime }));
    thisDate = dateEdit("dateEditThis");
    thisTime = clockEdit("lineEditThisTime");
    quickForm->addRow(tr("This Start"), rowOf({ thisDate, thisTime }));
    QPushButton *calculatorQuick;
    quickForm->addRow(tr("Min IVs"), ivRow(ivMin, 0, "spinBoxIVMin", &calculatorQuick));
    quickForm->addRow(tr("Max IVs"), ivRow(ivMax, 31, "spinBoxIVMax"));
    quickBeep = spin(SeedSearcher6::TITLE_BEEP, SeedSearcher6::MAX_FRAME + SeedSearcher6::TITLE_BEEP, SeedSearcher6::BEEP1);
    quickBeep->setObjectName("spinBoxQuickBeep");
    quickFramesHint = new QLabel;
    quickForm->addRow(tr("Beep"), rowOf({ quickBeep, quickFramesHint }));
    quickFramesRow = range(quickMin, quickMax);
    quickMin->setObjectName("spinBoxQuickMin");
    quickMax->setObjectName("spinBoxQuickMax");
    quickForm->addRow(tr("Frames"), quickFramesRow);
    hours = spin(1, 71, 18);
    hours->setObjectName("spinBoxHours");
    hours->setSuffix(tr(" h"));
    hours->setToolTip(tr("How long after the base seed's boot to look (1 seed per millisecond). Gen 6 GPU Tools uses about 18.6 h."));
    hoursRow = hours;
    quickForm->addRow(tr("Search up to"), hours);
    layout->addWidget(quickPage);

    // PokeFinderPlus: filters of the results, applied at once (no new search)
    auto *filters = new QGroupBox(tr("Filters"));
    filterForm = new QFormLayout(filters);
    auto traitRow = [this](int i) {
        auto *widget = new QWidget;
        auto *row = new QHBoxLayout(widget);
        row->setContentsMargins(0, 0, 0, 0);
        QString n = QString::number(i + 1);
        // PokeFinderPlus: natures and characteristics sorted like the other windows (ComboBoxProxy), "Any" first
        auto sorted = [](const QString &name, const std::vector<std::string> &items) {
            auto *combo = new ComboBoxProxy(nullptr);
            combo->setObjectName(name);
            combo->addItem(tr("Any"), 255);
            std::vector<u16> data(items.size());
            std::iota(data.begin(), data.end(), 0);
            combo->addItems(items, data);
            combo->setCurrentIndexByData(255);
            return combo;
        };
        natureFilter[i] = sorted("comboBoxNatureFilter" + n, Translator::getNatures());
        abilityFilter[i] = anyCombo("comboBoxAbilityFilter" + n);
        genderFilter[i] = anyCombo("comboBoxGenderFilter" + n);
        genderFilter[i]->addItem("♂", 0);
        genderFilter[i]->addItem("♀", 1);
        characteristicFilter[i]
            = sorted("comboBoxCharacteristicFilter" + n, Translator::getCharacteristics(CharacteristicGeneration::Gen6));
        row->addWidget(new QLabel(tr("Nature")));
        row->addWidget(natureFilter[i]);
        row->addWidget(new QLabel(tr("Ability")));
        row->addWidget(abilityFilter[i]);
        row->addWidget(new QLabel(tr("Gender")));
        row->addWidget(genderFilter[i]);
        row->addWidget(new QLabel(tr("Characteristic")));
        row->addWidget(characteristicFilter[i], 1);
        for (QComboBox *combo :
             std::initializer_list<QComboBox *> { natureFilter[i], abilityFilter[i], genderFilter[i], characteristicFilter[i] })
        {
            connect(combo, &QComboBox::currentIndexChanged, this, &SeedFinder6::filtersChanged);
        }
        return widget;
    };
    filter1 = traitRow(0);
    filter2 = traitRow(1);
    filterForm->addRow(tr("Pokemon 1"), filter1);
    filterForm->addRow(tr("Pokemon 2"), filter2);
    timeRow = new QWidget;
    auto *timeLayout = new QHBoxLayout(timeRow);
    timeLayout->setContentsMargins(0, 0, 0, 0);
    time = new QLineEdit;
    time->setObjectName("lineEditTime");
    time->setPlaceholderText(tr("h:mm:ss.zzz"));
    time->setValidator(new QRegularExpressionValidator(QRegularExpression(R"(\d{0,7}(:\d{0,2}){0,2}([.,]\d{0,3})?)"), time));
    timeWindow = new QDoubleSpinBox;
    timeWindow->setObjectName("doubleSpinBoxTimeWindow");
    timeWindow->setRange(0, 3600);
    timeWindow->setDecimals(1); // "1,5 s" in French, not "1,500 s"
    timeWindow->setSingleStep(0.5);
    timeWindow->setValue(1.5);
    timeWindow->setSuffix(tr(" s"));
    timeLayout->addWidget(time);
    timeLayout->addWidget(new QLabel("±"));
    timeLayout->addWidget(timeWindow);
    timeLayout->addStretch();
    filterForm->addRow(tr("Time since base seed"), timeRow);

    // PokeFinderPlus: PokeTimerPlus frame of a revival aimed at a Static advance, after the selected row's revival (2DS: 162 frames
    // lost between the two revivals with a buttons-only path)
    auto *timer = new QGroupBox(tr("PokeTimerPlus"));
    timerBox = timer;
    auto *timerForm = new QFormLayout(timer);
    pathCost = spin(0, 9999, 162);
    pathCost->setObjectName("spinBoxPathCost");
    staticTarget = new TextBox;
    staticTarget->setObjectName("textBoxStaticTarget");
    staticTarget->setValues(InputType::Advance32Bit);
    timerFrame = new QLineEdit;
    timerFrame->setObjectName("lineEditTimerFrame");
    timerFrame->setReadOnly(true);
    timerForm->addRow(tr("Path Cost"), pathCost);
    timerForm->addRow(tr("Static Advance"), staticTarget);
    timerForm->addRow(tr("Target Frame"), timerFrame);
    auto *filterRow = new QHBoxLayout;
    filterRow->addWidget(filters, 3);
    filterRow->addWidget(timer, 1);
    layout->addLayout(filterRow);

    auto *buttons = new QHBoxLayout;
    search = new QPushButton(tr("Search"));
    search->setObjectName("pushButtonSearch");
    cancel = new QPushButton(tr("Cancel"));
    cancel->setEnabled(false);
    progress = new QProgressBar;
    progress->setRange(0, 100);
    progress->setValue(0);
    useAsBase = new QPushButton(tr("Set as Base Seed…"));
    useAsBase->setObjectName("pushButtonUseAsBase");
    useAsBase->setEnabled(false);
    buttons->addWidget(search);
    buttons->addWidget(cancel);
    buttons->addWidget(useAsBase);
    buttons->addWidget(progress, 1);
    layout->addLayout(buttons);

    // PokeFinderPlus: sorted by value (seed first, i.e. by time in a quick search), columns across the whole width
    model = new SeedModel6(this);
    proxy = new SeedProxyModel6(this, model);
    table = new TableView;
    table->setObjectName("tableViewResults");
    table->setModel(proxy);
    table->setSortingEnabled(true);
    table->sortByColumn(0, Qt::AscendingOrder);
    layout->addWidget(table, 1);

    auto *note = new QLabel(tr("retailrng's fossil method; frames as in poke6-seed-finder.")); // PokeFinderPlus
    layout->addWidget(note);

    connect(game, &QComboBox::currentIndexChanged, this, &SeedFinder6::gameChanged);
    connect(full, &QRadioButton::toggled, this, &SeedFinder6::modeChanged);
    connect(search, &QPushButton::clicked, this, &SeedFinder6::startSearch);
    connect(calculator1, &QPushButton::clicked, this, [this] { openCalculator(&ivs1Min, &ivs1Max, 0); });
    connect(calculator2, &QPushButton::clicked, this, [this] { openCalculator(&ivs2Min, &ivs2Max, 1); });
    connect(pokemon, &QComboBox::currentIndexChanged, this, &SeedFinder6::pokemonChanged);
    connect(frame2Mode, &QComboBox::currentIndexChanged, frame2Pages, &QStackedWidget::setCurrentIndex);
    connect(calculatorQuick, &QPushButton::clicked, this, [this] { openCalculator(&ivMin, &ivMax, 0); });
    connect(time, &QLineEdit::textChanged, this, &SeedFinder6::filtersChanged);
    connect(timeWindow, &QDoubleSpinBox::valueChanged, this, &SeedFinder6::filtersChanged);
    connect(method, &QComboBox::currentIndexChanged, this, &SeedFinder6::methodChanged);
    // Beep 1 and the quick search's beep are the same revival's beep
    connect(beep1, &QSpinBox::valueChanged, quickBeep, &QSpinBox::setValue);
    connect(quickBeep, &QSpinBox::valueChanged, beep1, &QSpinBox::setValue);
    connect(beep1, &QSpinBox::valueChanged, this, &SeedFinder6::beepsChanged);
    connect(quickBeep, &QSpinBox::valueChanged, this, &SeedFinder6::timerChanged);
    for (QLineEdit *edit : { baseTime, thisTime })
    {
        connect(edit, &QLineEdit::textChanged, this, &SeedFinder6::startsChanged);
    }
    for (QDateEdit *edit : { baseDate, thisDate })
    {
        connect(edit, &QDateEdit::dateChanged, this, &SeedFinder6::startsChanged);
    }
    connect(useAsBase, &QPushButton::clicked, this, &SeedFinder6::setBaseSeed);
    connect(pathCost, &QSpinBox::valueChanged, this, &SeedFinder6::timerChanged);
    connect(staticTarget, &QLineEdit::textChanged, this, &SeedFinder6::timerChanged);
    connect(table->selectionModel(), &QItemSelectionModel::currentChanged, this, &SeedFinder6::timerChanged);
    connect(table->selectionModel(), &QItemSelectionModel::currentChanged, this,
            [this](const QModelIndex &index) { useAsBase->setEnabled(index.isValid() && !model->isQuick()); });
    connect(proxy, &QAbstractItemModel::modelReset, this, &SeedFinder6::timerChanged);
    connect(proxy, &QAbstractItemModel::layoutChanged, this, &SeedFinder6::timerChanged);

    QSettings setting;
    game->setCurrentIndex(setting.value("seedFinder6/game", 0).toInt());
    gameChanged(game->currentIndex());
    // PokeFinderPlus: every input stays between sessions (not the filters, nor this boot's Start). Keys of the first version
    // (5e1b8872) move to the widgets' names.
    for (auto [before, now] : { std::pair { "beep", "spinBoxBeep1" }, std::pair { "pathCost", "spinBoxPathCost" },
                                std::pair { "frame2Mode", "comboBoxFrame2Mode" } })
    {
        QString from = QString("seedFinder6/") + before;
        if (setting.contains(from))
        {
            if (!setting.contains(QString("seedFinder6/") + now))
            {
                setting.setValue(QString("seedFinder6/") + now, setting.value(from));
            }
            setting.remove(from);
        }
    }
    // The beeps of the first profile (Continue on 720, then 1800 and 3000) become the new ones, once; other beeps stay
    if (!setting.contains("seedFinder6/titleBeep"))
    {
        for (auto [key, before, now] :
             { std::tuple { "spinBoxBeep1", 1800, SeedSearcher6::BEEP1 }, std::tuple { "spinBoxQuickBeep", 1800, SeedSearcher6::BEEP1 },
               std::tuple { "spinBoxBeep2", 3000, SeedSearcher6::BEEP2 } })
        {
            if (setting.value(QString("seedFinder6/") + key).toInt() == before)
            {
                setting.setValue(QString("seedFinder6/") + key, now);
            }
        }
        setting.setValue("seedFinder6/titleBeep", SeedSearcher6::TITLE_BEEP);
    }
    quick->setChecked(setting.value("seedFinder6/quick", false).toBool());
    baseSeed->setText(setting.value("seedFinder6/baseSeed").toString());
    baseDate->setDate(setting.value("seedFinder6/baseDate", QDate::currentDate()).toDate());
    baseTime->setText(setting.value("seedFinder6/baseTime").toString());
    for (QComboBox *combo : { method, frame2Mode, pokemon })
    {
        combo->setCurrentIndex(setting.value("seedFinder6/" + combo->objectName(), combo->currentIndex()).toInt());
    }
    for (QSpinBox *box : findChildren<QSpinBox *>())
    {
        if (!box->objectName().isEmpty())
        {
            box->setValue(setting.value("seedFinder6/" + box->objectName(), box->value()).toInt());
        }
    }
    timeWindow->setValue(setting.value("seedFinder6/timeWindow", timeWindow->value()).toDouble());
    methodChanged();
    modeChanged();
    beepsChanged();
    startsChanged();
    if (setting.contains("seedFinder6/geometry"))
    {
        restoreGeometry(setting.value("seedFinder6/geometry").toByteArray());
    }
    else
    {
        resize(1200, 860);
    }
}

SeedFinder6::~SeedFinder6()
{
    if (running)
    {
        running->cancelSearch();
        delete running; // joins the threads
    }
    QSettings setting;
    setting.setValue("seedFinder6/game", game->currentIndex());
    setting.setValue("seedFinder6/quick", quick->isChecked());
    setting.setValue("seedFinder6/baseSeed", baseSeed->text());
    setting.setValue("seedFinder6/baseDate", baseDate->date());
    setting.setValue("seedFinder6/baseTime", baseTime->text());
    for (QComboBox *combo : { method, frame2Mode, pokemon })
    {
        setting.setValue("seedFinder6/" + combo->objectName(), combo->currentIndex());
    }
    for (QSpinBox *box : findChildren<QSpinBox *>())
    {
        if (!box->objectName().isEmpty())
        {
            setting.setValue("seedFinder6/" + box->objectName(), box->value());
        }
    }
    setting.setValue("seedFinder6/timeWindow", timeWindow->value());
    setting.setValue("seedFinder6/geometry", saveGeometry());
}

void SeedFinder6::gameChanged(int index)
{
    // retailrng's ranges (Basic Shiny Manip): XY 750-900 then 1500-1900, ORAS 600-800 then 1500-1700
    bool xy = index == 0;
    // PokeFinderPlus: the fossils of the game, Aerodactyl first
    pokemon->clear();
    int size = 0;
    const StaticTemplate6 *fossils = Encounters6::getStaticEncounters(fossilGame(index), fossilCategory(index), &size);
    for (int i = 0; i < size; i++)
    {
        pokemon->addItem(QString::fromStdString(Translator::getSpecie(fossils[i].getSpecie(), fossils[i].getForm())), i);
        if (fossils[i].getSpecie() == 142)
        {
            pokemon->setCurrentIndex(i);
        }
    }
    frame1Min->setValue(xy ? 750 : 600);
    frame1Max->setValue(xy ? 900 : 800);
    frame2Min->setValue(1500);
    frame2Max->setValue(xy ? 1900 : 1700);
    quickMin->setValue(xy ? 750 : 600);
    quickMax->setValue(xy ? 900 : 800);
    gapHint->setText(QString("+ %1 − %2 ±").arg(SeedSearcher6::FOSSIL_DRAWS).arg(SeedSearcher6::revivalSceneLoss(!xy)));
    beepsChanged();
}

bool SeedFinder6::isOras() const
{
    return game->currentIndex() == 1;
}

void SeedFinder6::pokemonChanged(int index)
{
    if (index < 0)
    {
        return;
    }
    const StaticTemplate6 *fossil = Encounters6::getStaticEncounter(fossilGame(game->currentIndex()), fossilCategory(game->currentIndex()),
                                                                    pokemon->currentData().toInt());
    for (QComboBox *ability : abilityFilter)
    {
        QSignalBlocker blocker(ability);
        ability->clear();
        ability->addItem(tr("Any"), 255);
        for (int i = 0; i < 2; i++)
        {
            ability->addItem(QString::fromStdString(Translator::getAbility(fossil->getInfo()->getAbility(i))), i);
        }
    }
    filtersChanged();
}

void SeedFinder6::fitColumns()
{
    // Long texts (time since the base seed, characteristics) as wide as they are, the other columns share the rest
    QHeaderView *header = table->horizontalHeader();
    header->setSectionResizeMode(QHeaderView::Stretch);
    for (int column : model->isQuick() ? std::vector<int> { 2, 6 } : std::vector<int> { 7, 11 })
    {
        header->setSectionResizeMode(column, QHeaderView::ResizeToContents);
    }
}

void SeedFinder6::modeChanged()
{
    bool isFull = full->isChecked();
    if (!running && model->rowCount() == 0)
    {
        model->setSearch(!isFull, 0, nullptr); // headers of the chosen search until it runs
        fitColumns();
    }
    fullPage->setVisible(isFull);
    quickPage->setVisible(!isFull);
    filterForm->setRowVisible(filter2, isFull);
    filterForm->setRowVisible(timeRow, !isFull);
    timerBox->setVisible(!isFull);
    if (auto *label = qobject_cast<QLabel *>(filterForm->labelForField(filter1)))
    {
        label->setText(isFull ? tr("Pokemon 1") : tr("Pokemon"));
    }
}

void SeedFinder6::methodChanged()
{
    bool beeps = method->currentIndex() == 0;
    form1->setRowVisible(beepRow1, beeps);
    form1->setRowVisible(framesRow1, !beeps);
    form2->setRowVisible(beepRow2, beeps);
    form2->setRowVisible(framesRow2, !beeps);
    quickForm->setRowVisible(quickFramesRow, !beeps);
    quickFramesHint->setVisible(beeps);
}

void SeedFinder6::beepsChanged()
{
    auto [first, last] = SeedSearcher6::beepFrames(beep1->value(), isOras());
    QString text = tr("Frames %1–%2").arg(first).arg(last);
    frames1Hint->setText(text);
    quickFramesHint->setText(text);
}

void SeedFinder6::startsChanged()
{
    auto base = moment(baseDate, baseTime);
    auto now = moment(thisDate, thisTime);
    bool known = base && now && base->msecsTo(*now) >= 0;
    quickForm->setRowVisible(hoursRow, !known);
    if (known)
    {
        time->setText(formatTime(base->msecsTo(*now)));
    }
}

void SeedFinder6::setBaseSeed()
{
    QModelIndex index = table->currentIndex();
    if (!index.isValid() || model->isQuick())
    {
        return;
    }
    const SeedResult6 &row = model->getItem(proxy->mapToSource(index).row());

    // The Start of that boot (PokeTimerPlus 3DS clock); the full search can't know it, the seed's save part being unknown
    QDialog dialog(this);
    dialog.setWindowTitle(tr("Base Seed"));
    auto *form = new QFormLayout(&dialog);
    QDateEdit *date = dateEdit("dateEditDialog");
    QLineEdit *start = clockEdit("lineEditDialog");
    form->addRow(tr("Seed"), new QLabel(QString::number(row.seed, 16).toUpper().rightJustified(8, '0')));
    form->addRow(tr("Date"), date);
    form->addRow(tr("Start"), start);
    auto *box = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(box, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(box, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    form->addRow(box);
    if (dialog.exec() != QDialog::Accepted)
    {
        return;
    }
    baseSeed->setText(QString::number(row.seed, 16).toUpper().rightJustified(8, '0'));
    baseDate->setDate(date->date());
    baseTime->setText(start->text().trimmed());
    quick->setChecked(true);
}

void SeedFinder6::timerChanged()
{
    QModelIndex index = table->currentIndex();
    if (!index.isValid() || staticTarget->text().isEmpty() || !model->isQuick())
    {
        timerFrame->clear();
        return;
    }
    const SeedResult6 &row = model->getItem(proxy->mapToSource(index).row());
    const StaticTemplate6 *fossil = Encounters6::getStaticEncounter(fossilGame(game->currentIndex()), fossilCategory(game->currentIndex()),
                                                                    pokemon->currentData().toInt());
    s64 frame = SeedSearcher6::timerTarget(staticTarget->getUInt(), SeedSearcher6::staticAdvance(*fossil, row.frame1), quickBeep->value(),
                                           pathCost->value());
    timerFrame->setText(frame < 0 ? QString("-") : QString::number(frame));
}

void SeedFinder6::filtersChanged()
{
    auto value = [](QComboBox *combo) { return static_cast<u8>(combo->currentIndex() < 0 ? 255 : combo->currentData().toUInt()); };
    auto sortedValue = [](ComboBoxProxy *combo) { return static_cast<u8>(combo->getCurrentUShort()); }; // 255 = Any
    std::array<SeedTraits6, 2> traits;
    for (int i = 0; i < 2; i++)
    {
        traits[i] = { sortedValue(natureFilter[i]), value(abilityFilter[i]), value(genderFilter[i]), sortedValue(characteristicFilter[i]) };
    }
    std::optional<std::pair<u32, u32>> window;
    if (auto center = parseTime(time->text()))
    {
        u32 half = static_cast<u32>(std::llround(timeWindow->value() * 1000));
        window = std::pair<u32, u32>(*center > half ? *center - half : 0, *center + half);
    }
    proxy->setFilters(traits, window);
}

void SeedFinder6::openCalculator(std::array<QSpinBox *, 6> *exact, std::array<QSpinBox *, 6> *upper, int filter)
{
    // The fossils' IVs straight from their stats (Gen 6 base stats), as retailrng does with an online calculator
    auto *calculator = new IVCalculator();
    calculator->setGame(Game::Gen6);
    // PokeFinderPlus: on the fossil and level picked here, so they aren't asked twice
    const StaticTemplate6 *fossil = Encounters6::getStaticEncounter(fossilGame(game->currentIndex()), fossilCategory(game->currentIndex()),
                                                                    pokemon->currentData().toInt());
    if (fossil)
    {
        calculator->setPokemon(fossil->getSpecie(), fossil->getLevel());
    }
    connect(calculator, &IVCalculator::ivsCalculated, this, [this, exact, upper](std::array<std::vector<u8>, 6> ivs) {
        if (std::ranges::any_of(ivs, [](const std::vector<u8> &values) { return values.empty(); }))
        {
            return; // some stat fits no IV: the calculator already says so, keep the boxes as they are
        }
        for (int i = 0; i < 6; i++)
        {
            (*exact)[i]->setValue(ivs[i].front());
            if (upper)
            {
                (*upper)[i]->setValue(ivs[i].back());
            }
        }
    });
    // PokeFinderPlus: the nature and characteristic typed in the calculator go into that Pokemon's filters, as the IV filter of the
    // other windows does with the nature (none typed leaves the filter as it is)
    connect(calculator, &IVCalculator::pokemonCalculated, this, [this, filter](u16, int nature, int, int characteristic) {
        if (nature >= 0 && nature < 25)
        {
            natureFilter[filter]->setCurrentIndexByData(nature);
        }
        if (characteristic >= 0 && characteristic < 30)
        {
            characteristicFilter[filter]->setCurrentIndexByData(characteristic);
        }
    });
    calculator->show();
}

void SeedFinder6::startSearch()
{
    QSettings setting;
    int threads = setting.value("settings/threads", QThread::idealThreadCount()).toInt();

    if (running)
    {
        return;
    }
    auto *searcher = new SeedSearcher6();
    bool ok;
    u32 base = baseSeed->getUInt();
    const StaticTemplate6 *fossil = Encounters6::getStaticEncounter(fossilGame(game->currentIndex()), fossilCategory(game->currentIndex()),
                                                                    pokemon->currentData().toInt());
    if (full->isChecked())
    {
        // PokeFinderPlus: ranges, gap mode; the traits are filtered in the table
        FullSearch6 settings;
        settings.min1 = values(ivs1Min);
        settings.max1 = values(ivs1Max);
        bool beeps = method->currentIndex() == 0;
        settings.frame1
            = beeps ? SeedSearcher6::beepFrames(beep1->value(), isOras()) : std::pair<u32, u32>(frame1Min->value(), frame1Max->value());
        settings.min2 = values(ivs2Min);
        settings.max2 = values(ivs2Max);
        settings.frame2 = { frame2Min->value(), frame2Max->value() };
        settings.gap = beeps || frame2Mode->currentIndex() == 1;
        int timerGap = beeps ? beep2->value() - beep1->value() : gap->value();
        settings.gapFrames = static_cast<u32>(std::max(
            0, timerGap + static_cast<int>(SeedSearcher6::FOSSIL_DRAWS) - static_cast<int>(SeedSearcher6::revivalSceneLoss(isOras()))));
        settings.tolerance = beeps ? beepTolerance->value() : tolerance->value();
        settings.pokemon = fossil;
        ok = searcher->startFullSearch(threads, settings);
    }
    else
    {
        // PokeFinderPlus: with both Starts, a minute around the time since the base seed; else every seed up to N hours after it
        u32 first = base;
        u64 count = static_cast<u64>(hours->value()) * 3600000;
        auto baseStart = moment(baseDate, baseTime);
        auto thisStart = moment(thisDate, thisTime);
        if (baseStart && thisStart && baseStart->msecsTo(*thisStart) >= 0)
        {
            constexpr s64 margin = 60000;
            s64 since = baseStart->msecsTo(*thisStart);
            s64 from = std::max<s64>(0, since - margin);
            first = base + static_cast<u32>(from);
            count = static_cast<u64>(since + margin - from + 1);
        }
        count = std::min<u64>(count, 0xffffffffull - first + 1);
        std::pair<u32, u32> frames = method->currentIndex() == 0 ? SeedSearcher6::beepFrames(quickBeep->value(), isOras())
                                                                 : std::pair<u32, u32>(quickMin->value(), quickMax->value());
        ok = searcher->startQuickSearch(threads, first, static_cast<u32>(count), values(ivMin), values(ivMax), frames, fossil);
    }
    if (!ok)
    {
        delete searcher;
        QMessageBox msg(QMessageBox::Warning, tr("Invalid settings"),
                        tr("Check the ranges: minimum <= maximum, frames <= %1, and Pokemon 2's frames start at least 6 after Pokemon 1's.")
                            .arg(SeedSearcher6::MAX_FRAME)); // PokeFinderPlus
        msg.exec();
        return;
    }

    running = searcher;
    model->clearModel();
    model->setSearch(quick->isChecked(), base, fossil);
    fitColumns();
    filtersChanged();
    search->setEnabled(false);
    cancel->setEnabled(true);
    progress->setValue(0);

    auto *timer = new QTimer(this);
    connect(cancel, &QPushButton::clicked, timer, [this, searcher] {
        searcher->cancelSearch();
        cancel->setEnabled(false);
    });
    connect(timer, &QTimer::timeout, this, [this, searcher, timer] {
        model->addItems(searcher->getResults());
        progress->setValue(searcher->getProgress());
        if (!searcher->isSearching())
        {
            timer->stop();
            model->addItems(searcher->getResults());
            delete searcher;
            running = nullptr;
            search->setEnabled(true);
            cancel->setEnabled(false);
            timer->deleteLater();
        }
    });
    timer->start(500);
}
