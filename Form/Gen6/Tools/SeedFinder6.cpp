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
#include <Form/Controls/TableView.hpp>
#include <Form/Controls/TextBox.hpp>
#include <Form/Util/IVCalculator.hpp>
#include <Model/Gen6/SeedModel6.hpp>
#include <QComboBox>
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
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>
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
        if (calculator)
        {
            *calculator = new QPushButton(QObject::tr("IV Calculator"));
            (*calculator)->setObjectName(QString("pushButton%1Calculator").arg(name));
            grid->addWidget(*calculator, 1, 6);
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
    setWindowTitle(tr("Seed Finder Gen 6"));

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
    settingsGrid->setColumnStretch(1, 1);
    settingsGrid->setColumnStretch(3, 1);
    layout->addWidget(settings);

    // PokeFinderPlus: the two Pokemon side by side (IV ranges from the IV Calculator), frame 2 as a window or as a gap
    fullPage = new QWidget;
    auto *fullRow = new QHBoxLayout(fullPage);
    fullRow->setContentsMargins(0, 0, 0, 0);
    auto *pokemon1 = new QGroupBox(tr("Pokemon 1"));
    auto *form1 = new QFormLayout(pokemon1);
    QPushButton *calculator1;
    form1->addRow(tr("Min IVs"), ivRow(ivs1Min, 0, "spinBoxIV1Min", &calculator1));
    form1->addRow(tr("Max IVs"), ivRow(ivs1Max, 31, "spinBoxIV1Max"));
    form1->addRow(tr("Frames"), range(frame1Min, frame1Max));
    auto *pokemon2 = new QGroupBox(tr("Pokemon 2"));
    auto *form2 = new QFormLayout(pokemon2);
    QPushButton *calculator2;
    form2->addRow(tr("Min IVs"), ivRow(ivs2Min, 0, "spinBoxIV2Min", &calculator2));
    form2->addRow(tr("Max IVs"), ivRow(ivs2Max, 31, "spinBoxIV2Max"));
    auto *frames2 = new QWidget;
    auto *frames2Row = new QHBoxLayout(frames2);
    frames2Row->setContentsMargins(0, 0, 0, 0);
    frame2Mode = new QComboBox;
    frame2Mode->setObjectName("comboBoxFrame2Mode");
    frame2Mode->addItems({ tr("Frames"), tr("Gap after Pokemon 1") });
    frame2Pages = new QStackedWidget;
    frame2Pages->addWidget(range(frame2Min, frame2Max));
    auto *gapWidget = new QWidget;
    auto *gapRow = new QHBoxLayout(gapWidget);
    gapRow->setContentsMargins(0, 0, 0, 0);
    gap = spin(6, SeedSearcher6::MAX_FRAME, 1200);
    gap->setObjectName("spinBoxGap");
    tolerance = spin(0, 500, 5); // 2DS (2026-12-12): the scene loses 15 +- 1 (boots 2 and 11), presses add about +- 2
    tolerance->setObjectName("spinBoxTolerance");
    // Gap in timer frames between the two revivals; the first revival's draws come on top, the revival scene's loss off
    gapRow->addWidget(new QLabel(tr("Frame 1 +")));
    gapRow->addWidget(gap);
    gapRow->addWidget(new QLabel(QString("+ %1 − %2 ±").arg(SeedSearcher6::FOSSIL_DRAWS).arg(SeedSearcher6::REVIVAL_SCENE_LOSS)));
    gapRow->addWidget(tolerance);
    gapRow->addStretch();
    frame2Pages->addWidget(gapWidget);
    frames2Row->addWidget(frame2Mode);
    frames2Row->addWidget(frame2Pages, 1);
    form2->addRow(tr("Frames"), frames2);
    fullRow->addWidget(pokemon1);
    fullRow->addWidget(pokemon2);
    layout->addWidget(fullPage);

    quickPage = new QGroupBox(tr("One Pokemon after a later boot"));
    auto *quickForm = new QFormLayout(quickPage);
    baseSeed = new TextBox;
    baseSeed->setObjectName("textBoxBaseSeed");
    baseSeed->setValues(InputType::Seed32Bit);
    quickForm->addRow(tr("Base seed"), baseSeed);
    QPushButton *calculatorQuick;
    quickForm->addRow(tr("Min IVs"), ivRow(ivMin, 0, "spinBoxIVMin", &calculatorQuick));
    quickForm->addRow(tr("Max IVs"), ivRow(ivMax, 31, "spinBoxIVMax"));
    quickForm->addRow(tr("Frames"), range(quickMin, quickMax));
    hours = spin(1, 71, 18);
    hours->setObjectName("spinBoxHours");
    hours->setSuffix(tr(" h"));
    hours->setToolTip(tr("How long after the base seed's boot to look (1 seed per millisecond). Gen 6 GPU Tools uses about 18.6 h."));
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
        natureFilter[i] = anyCombo("comboBoxNatureFilter" + n);
        for (u8 nature = 0; nature < 25; nature++)
        {
            natureFilter[i]->addItem(QString::fromStdString(Translator::getNature(nature)), nature);
        }
        abilityFilter[i] = anyCombo("comboBoxAbilityFilter" + n);
        genderFilter[i] = anyCombo("comboBoxGenderFilter" + n);
        genderFilter[i]->addItem("♂", 0);
        genderFilter[i]->addItem("♀", 1);
        characteristicFilter[i] = anyCombo("comboBoxCharacteristicFilter" + n);
        const auto &characteristics = Translator::getCharacteristics(CharacteristicGeneration::Gen6);
        for (size_t c = 0; c < characteristics.size(); c++)
        {
            characteristicFilter[i]->addItem(QString::fromStdString(characteristics[c]), static_cast<int>(c));
        }
        row->addWidget(new QLabel(tr("Nature")));
        row->addWidget(natureFilter[i]);
        row->addWidget(new QLabel(tr("Ability")));
        row->addWidget(abilityFilter[i]);
        row->addWidget(new QLabel(tr("Gender")));
        row->addWidget(genderFilter[i]);
        row->addWidget(new QLabel(tr("Characteristic")));
        row->addWidget(characteristicFilter[i], 1);
        for (QComboBox *combo : { natureFilter[i], abilityFilter[i], genderFilter[i], characteristicFilter[i] })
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
    timeWindow->setDecimals(3);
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
    beep = spin(0, 999999, 1800);
    beep->setObjectName("spinBoxBeep");
    pathCost = spin(0, 9999, 162);
    pathCost->setObjectName("spinBoxPathCost");
    staticTarget = new TextBox;
    staticTarget->setObjectName("textBoxStaticTarget");
    staticTarget->setValues(InputType::Advance32Bit);
    timerFrame = new QLineEdit;
    timerFrame->setObjectName("lineEditTimerFrame");
    timerFrame->setReadOnly(true);
    timerForm->addRow(tr("Revival Beep"), beep);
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
    buttons->addWidget(search);
    buttons->addWidget(cancel);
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
    connect(calculator1, &QPushButton::clicked, this, [this] { openCalculator(&ivs1Min, &ivs1Max); });
    connect(calculator2, &QPushButton::clicked, this, [this] { openCalculator(&ivs2Min, &ivs2Max); });
    connect(pokemon, &QComboBox::currentIndexChanged, this, &SeedFinder6::pokemonChanged);
    connect(frame2Mode, &QComboBox::currentIndexChanged, frame2Pages, &QStackedWidget::setCurrentIndex);
    connect(calculatorQuick, &QPushButton::clicked, this, [this] { openCalculator(&ivMin, &ivMax); });
    connect(time, &QLineEdit::textChanged, this, &SeedFinder6::filtersChanged);
    connect(timeWindow, &QDoubleSpinBox::valueChanged, this, &SeedFinder6::filtersChanged);
    connect(beep, &QSpinBox::valueChanged, this, &SeedFinder6::timerChanged);
    connect(pathCost, &QSpinBox::valueChanged, this, &SeedFinder6::timerChanged);
    connect(staticTarget, &QLineEdit::textChanged, this, &SeedFinder6::timerChanged);
    connect(table->selectionModel(), &QItemSelectionModel::currentChanged, this, &SeedFinder6::timerChanged);
    connect(proxy, &QAbstractItemModel::modelReset, this, &SeedFinder6::timerChanged);
    connect(proxy, &QAbstractItemModel::layoutChanged, this, &SeedFinder6::timerChanged);

    QSettings setting;
    game->setCurrentIndex(setting.value("seedFinder6/game", 0).toInt());
    gameChanged(game->currentIndex());
    // PokeFinderPlus: the base seed and the search kind stay between boots
    quick->setChecked(setting.value("seedFinder6/quick", false).toBool());
    baseSeed->setText(setting.value("seedFinder6/baseSeed").toString());
    frame2Mode->setCurrentIndex(setting.value("seedFinder6/frame2Mode", 0).toInt());
    beep->setValue(setting.value("seedFinder6/beep", 1800).toInt());
    pathCost->setValue(setting.value("seedFinder6/pathCost", 162).toInt());
    modeChanged();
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
    setting.setValue("seedFinder6/frame2Mode", frame2Mode->currentIndex());
    setting.setValue("seedFinder6/beep", beep->value());
    setting.setValue("seedFinder6/pathCost", pathCost->value());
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
    s64 frame = SeedSearcher6::timerTarget(staticTarget->getUInt(), SeedSearcher6::staticAdvance(*fossil, row.frame1), beep->value(),
                                           pathCost->value());
    timerFrame->setText(frame < 0 ? QString("-") : QString::number(frame));
}

void SeedFinder6::filtersChanged()
{
    auto value = [](QComboBox *combo) { return static_cast<u8>(combo->currentIndex() < 0 ? 255 : combo->currentData().toUInt()); };
    std::array<SeedTraits6, 2> traits;
    for (int i = 0; i < 2; i++)
    {
        traits[i] = { value(natureFilter[i]), value(abilityFilter[i]), value(genderFilter[i]), value(characteristicFilter[i]) };
    }
    std::optional<std::pair<u32, u32>> window;
    if (auto center = parseTime(time->text()))
    {
        u32 half = static_cast<u32>(std::llround(timeWindow->value() * 1000));
        window = std::pair<u32, u32>(*center > half ? *center - half : 0, *center + half);
    }
    proxy->setFilters(traits, window);
}

void SeedFinder6::openCalculator(std::array<QSpinBox *, 6> *exact, std::array<QSpinBox *, 6> *upper)
{
    // The fossils' IVs straight from their stats (Gen 6 base stats), as retailrng does with an online calculator
    auto *calculator = new IVCalculator();
    calculator->setGame(Game::Gen6);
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
        settings.frame1 = { frame1Min->value(), frame1Max->value() };
        settings.min2 = values(ivs2Min);
        settings.max2 = values(ivs2Max);
        settings.frame2 = { frame2Min->value(), frame2Max->value() };
        settings.gap = frame2Mode->currentIndex() == 1;
        settings.gapFrames = gap->value() + SeedSearcher6::FOSSIL_DRAWS - SeedSearcher6::REVIVAL_SCENE_LOSS;
        settings.tolerance = tolerance->value();
        settings.pokemon = fossil;
        ok = searcher->startFullSearch(threads, settings);
    }
    else
    {
        u32 count = static_cast<u32>(std::min<u64>(static_cast<u64>(hours->value()) * 3600000, 0xffffffffull - base + 1));
        ok = searcher->startQuickSearch(threads, base, count, values(ivMin), values(ivMax), { quickMin->value(), quickMax->value() },
                                        fossil);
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
