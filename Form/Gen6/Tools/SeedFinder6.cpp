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
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QRadioButton>
#include <QSettings>
#include <QSpinBox>
#include <QStackedWidget>
#include <QThread>
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>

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
}

SeedFinder6::SeedFinder6(QWidget *parent) : QWidget(parent)
{
    setAttribute(Qt::WA_QuitOnClose, false);
    setAttribute(Qt::WA_DeleteOnClose);
    setWindowTitle(tr("Seed Finder Gen 6"));

    auto *layout = new QVBoxLayout(this);

    auto *settings = new QGroupBox(tr("Settings"));
    auto *settingsForm = new QFormLayout(settings);
    game = new QComboBox;
    game->addItems({ tr("X / Y"), tr("Omega Ruby / Alpha Sapphire") });
    settingsForm->addRow(tr("Game"), game);
    auto *modes = new QWidget;
    auto *modeRow = new QHBoxLayout(modes);
    modeRow->setContentsMargins(0, 0, 0, 0);
    full = new QRadioButton(tr("Full search (two Pokemon, all seeds)"));
    quick = new QRadioButton(tr("Quick search (one Pokemon, from a base seed)"));
    quick->setObjectName("radioButtonQuick");
    full->setChecked(true);
    modeRow->addWidget(full);
    modeRow->addWidget(quick);
    settingsForm->addRow(tr("Search"), modes);
    layout->addWidget(settings);

    pages = new QStackedWidget;

    // PokeFinderPlus: IV ranges (IV Calculator), nature/ability filter, frame 2 as a window or as a gap after frame 1
    auto *fullPage = new QGroupBox(tr("Pokemon received right after boot"));
    auto *fullForm = new QFormLayout(fullPage);
    pokemon = new QComboBox;
    pokemon->setObjectName("comboBoxPokemon");
    fullForm->addRow(tr("Pokemon"), pokemon);
    auto natureAbility = [this](QComboBox *&nature, QComboBox *&ability, const QString &name) {
        auto *widget = new QWidget;
        auto *row = new QHBoxLayout(widget);
        row->setContentsMargins(0, 0, 0, 0);
        nature = new QComboBox;
        nature->setObjectName("comboBoxNature" + name);
        nature->addItem(tr("Any"), 255);
        for (u8 i = 0; i < 25; i++)
        {
            nature->addItem(QString::fromStdString(Translator::getNature(i)), i);
        }
        ability = new QComboBox;
        ability->setObjectName("comboBoxAbility" + name);
        row->addWidget(new QLabel(tr("Nature")));
        row->addWidget(nature);
        row->addWidget(new QLabel(tr("Ability")));
        row->addWidget(ability);
        row->addStretch();
        return widget;
    };
    QPushButton *calculator1;
    fullForm->addRow(tr("Pokemon 1 Min IVs"), ivRow(ivs1Min, 0, "spinBoxIV1Min", &calculator1));
    fullForm->addRow(tr("Pokemon 1 Max IVs"), ivRow(ivs1Max, 31, "spinBoxIV1Max"));
    fullForm->addRow(tr("Pokemon 1"), natureAbility(nature1, ability1, "1"));
    fullForm->addRow(tr("Pokemon 1 frames"), range(frame1Min, frame1Max));
    QPushButton *calculator2;
    fullForm->addRow(tr("Pokemon 2 Min IVs"), ivRow(ivs2Min, 0, "spinBoxIV2Min", &calculator2));
    fullForm->addRow(tr("Pokemon 2 Max IVs"), ivRow(ivs2Max, 31, "spinBoxIV2Max"));
    fullForm->addRow(tr("Pokemon 2"), natureAbility(nature2, ability2, "2"));
    frame2Mode = new QComboBox;
    frame2Mode->setObjectName("comboBoxFrame2Mode");
    frame2Mode->addItems({ tr("Frames"), tr("Gap after Pokemon 1") });
    fullForm->addRow(tr("Pokemon 2 frames"), frame2Mode);
    frame2Pages = new QStackedWidget;
    frame2Pages->addWidget(range(frame2Min, frame2Max));
    auto *gapWidget = new QWidget;
    auto *gapRow = new QHBoxLayout(gapWidget);
    gapRow->setContentsMargins(0, 0, 0, 0);
    gap = spin(6, SeedSearcher6::MAX_FRAME, 1200);
    gap->setObjectName("spinBoxGap");
    tolerance = spin(0, 500, 20); // boot 2 (2026-12-11): the true gap was 1200 - 5, i.e. 16 below 1200 + 11
    tolerance->setObjectName("spinBoxTolerance");
    // Gap in timer frames between the two revivals; the first revival's draws come on top
    gapRow->addWidget(new QLabel(tr("Frame 1 +")));
    gapRow->addWidget(gap);
    gapRow->addWidget(new QLabel(QString("+ %1 ±").arg(SeedSearcher6::FOSSIL_DRAWS)));
    gapRow->addWidget(tolerance);
    gapRow->addStretch();
    frame2Pages->addWidget(gapWidget);
    fullForm->addRow(QString(), frame2Pages);
    pages->addWidget(fullPage);

    auto *quickPage = new QGroupBox(tr("One Pokemon after a later boot"));
    auto *quickForm = new QFormLayout(quickPage);
    baseSeed = new TextBox;
    baseSeed->setObjectName("textBoxBaseSeed");
    baseSeed->setValues(InputType::Seed32Bit);
    quickForm->addRow(tr("Base seed"), baseSeed);
    QPushButton *calculatorQuick;
    quickForm->addRow(tr("Minimum IVs"), ivRow(ivMin, 0, "spinBoxIVMin", &calculatorQuick));
    quickForm->addRow(tr("Maximum IVs"), ivRow(ivMax, 31, "spinBoxIVMax"));
    quickForm->addRow(tr("Frames"), range(quickMin, quickMax));
    hours = spin(1, 71, 18);
    hours->setObjectName("spinBoxHours");
    hours->setSuffix(tr(" h"));
    hours->setToolTip(tr("How long after the base seed's boot to look (1 seed per millisecond). Gen 6 GPU Tools uses about 18.6 h."));
    quickForm->addRow(tr("Search up to"), hours);
    pages->addWidget(quickPage);
    layout->addWidget(pages);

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

    model = new SeedModel6(this);
    table = new TableView;
    table->setModel(model);
    layout->addWidget(table, 1);

    auto *note
        = new QLabel(tr("Method of retailrng's XY/ORAS guide: save in front of a gift (fossils), soft reset, start a count-up timer on the "
                        "title screen, receive two Pokemon and find their IVs. Frames as in poke6-seed-finder.")); // PokeFinderPlus
    note->setWordWrap(true);
    layout->addWidget(note);

    connect(game, &QComboBox::currentIndexChanged, this, &SeedFinder6::gameChanged);
    connect(full, &QRadioButton::toggled, this, [this](bool checked) { pages->setCurrentIndex(checked ? 0 : 1); });
    connect(search, &QPushButton::clicked, this, &SeedFinder6::startSearch);
    connect(calculator1, &QPushButton::clicked, this, [this] { openCalculator(&ivs1Min, &ivs1Max); });
    connect(calculator2, &QPushButton::clicked, this, [this] { openCalculator(&ivs2Min, &ivs2Max); });
    connect(pokemon, &QComboBox::currentIndexChanged, this, &SeedFinder6::pokemonChanged);
    connect(frame2Mode, &QComboBox::currentIndexChanged, frame2Pages, &QStackedWidget::setCurrentIndex);
    connect(calculatorQuick, &QPushButton::clicked, this, [this] { openCalculator(&ivMin, &ivMax); });

    QSettings setting;
    game->setCurrentIndex(setting.value("seedFinder6/game", 0).toInt());
    gameChanged(game->currentIndex());
    if (setting.contains("seedFinder6/geometry"))
    {
        restoreGeometry(setting.value("seedFinder6/geometry").toByteArray());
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
    for (QComboBox *ability : { ability1, ability2 })
    {
        ability->clear();
        ability->addItem(tr("Any"), 255);
        for (int i = 0; i < 2; i++)
        {
            ability->addItem(QString::fromStdString(Translator::getAbility(fossil->getInfo()->getAbility(i))), i);
        }
    }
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
    if (full->isChecked())
    {
        // PokeFinderPlus: ranges, gap mode, nature/ability filter
        FullSearch6 settings;
        settings.min1 = values(ivs1Min);
        settings.max1 = values(ivs1Max);
        settings.frame1 = { frame1Min->value(), frame1Max->value() };
        settings.min2 = values(ivs2Min);
        settings.max2 = values(ivs2Max);
        settings.frame2 = { frame2Min->value(), frame2Max->value() };
        settings.gap = frame2Mode->currentIndex() == 1;
        settings.gapFrames = gap->value() + SeedSearcher6::FOSSIL_DRAWS;
        settings.tolerance = tolerance->value();
        settings.pokemon = Encounters6::getStaticEncounter(fossilGame(game->currentIndex()), fossilCategory(game->currentIndex()),
                                                           pokemon->currentData().toInt());
        settings.nature1 = nature1->currentData().toUInt();
        settings.nature2 = nature2->currentData().toUInt();
        settings.ability1 = ability1->currentData().toUInt();
        settings.ability2 = ability2->currentData().toUInt();
        ok = searcher->startFullSearch(threads, settings);
    }
    else
    {
        u32 count = static_cast<u32>(std::min<u64>(static_cast<u64>(hours->value()) * 3600000, 0xffffffffull - base + 1));
        ok = searcher->startQuickSearch(threads, base, count, values(ivMin), values(ivMax), { quickMin->value(), quickMax->value() });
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
    model->setQuick(quick->isChecked(), base);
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
