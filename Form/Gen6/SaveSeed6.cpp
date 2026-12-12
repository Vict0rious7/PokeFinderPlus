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
 * PokeFinderPlus: new file, X/Y "seed after a save" window (harness-RESULTS §7.4).
 */

#include "SaveSeed6.hpp"
#include "ui_SaveSeed6.h"
#include <Core/Enum/Game.hpp>
#include <Core/Gen6/Profile6.hpp>
#include <Core/Parents/PersonalInfo.hpp>
#include <Core/Parents/PersonalLoader.hpp>
#include <Core/Util/IVChecker.hpp>
#include <Core/Util/Translator.hpp>
#include <Form/Controls/Controls.hpp>
#include <Form/Gen6/Profile/ProfileManager6.hpp>
#include <Model/Gen6/SaveSeedModel6.hpp>
#include <QMessageBox>
#include <QSettings>
#include <QThread>
#include <QTimeZone>
#include <QTimer>

static const QString settingPrefix = QStringLiteral("saveSeed6");

namespace
{
    std::pair<u32, u32> around(s64 centre, u32 spread)
    {
        return { static_cast<u32>(std::max<s64>(0, centre - spread)), static_cast<u32>(std::max<s64>(0, centre + spread)) };
    }

    /// Milliseconds from 2000-01-01 00:00 to \p dateTime, both read as wall clock (the 3DS clock has no time zone)
    u64 msSince2000(const QDateTime &dateTime)
    {
        QDateTime start(QDate(2000, 1, 1), QTime(0, 0), QTimeZone::UTC);
        return static_cast<u64>(start.msecsTo(QDateTime(dateTime.date(), dateTime.time(), QTimeZone::UTC)));
    }
}

SaveSeed6::SaveSeed6(QWidget *parent) : QWidget(parent), ui(new Ui::SaveSeed6)
{
    ui->setupUi(this);
    setAttribute(Qt::WA_QuitOnClose, false);

    ui->profileDisplay->setup(settingPrefix, Game::Gen6);

    model = new SaveSeedModel6(ui->tableView);
    ui->tableView->setModel(model);

    ui->textBoxPreviousSeed->setValues(InputType::Seed32Bit);
    ui->textBoxEncounterAdvance->setValues(InputType::Advance32Bit);
    ui->textBoxSaveTimer->setValues(InputType::Advance32Bit);
    ui->textBoxPlayTime->setValues(InputType::Advance32Bit);
    ui->textBoxTinyMT->setValues(InputType::Seed32Bit);
    ui->textBoxEncounterTime->setValues(InputType::Advance32Bit);
    ui->textBoxSecondTime->setValues(InputType::Advance32Bit);

    ui->comboBoxSave->addItem(tr("Timed"));
    ui->comboBoxSave->addItem(tr("Untimed"));
    ui->dateTimeEditLaunch->QDateTimeEdit::setDateTime(QDateTime(QDate(2000, 1, 1), QTime(0, 0)));

    for (int column : { 1, 2 })
    {
        auto *pokemon = findChild<ComboBox *>(QString("comboBoxPokemon%1").arg(column));
        for (u16 specie = 1; specie <= 721; specie++)
        {
            pokemon->addItem(QString::fromStdString(Translator::getSpecie(specie)), specie);
        }
        pokemon->enableAutoComplete();

        auto *nature = findChild<QComboBox *>(QString("comboBoxNature%1").arg(column));
        for (const std::string &name : Translator::getNatures())
        {
            nature->addItem(QString::fromStdString(name));
        }

        auto *ability = findChild<QComboBox *>(QString("comboBoxAbility%1").arg(column));
        ability->addItem(tr("Any"), 255);
        ability->addItem("1", 0);
        ability->addItem("2", 1);

        auto *gender = findChild<QComboBox *>(QString("comboBoxGender%1").arg(column));
        gender->addItem(tr("Any"), 255);
        gender->addItem(QString::fromStdString(Translator::getGenders()[0]), 0);
        gender->addItem(QString::fromStdString(Translator::getGenders()[1]), 1);
    }

    QSettings setting;
    setting.beginGroup(settingPrefix);
    for (QSpinBox *box : ui->groupBoxSettings->findChildren<QSpinBox *>())
    {
        box->setValue(setting.value(box->objectName(), box->value()).toInt());
    }
    ui->doubleSpinBoxFrameRate->setValue(setting.value("frameRate", ui->doubleSpinBoxFrameRate->value()).toDouble());
    if (setting.contains("geometry"))
    {
        this->restoreGeometry(setting.value("geometry").toByteArray());
    }
    setting.endGroup();

    connect(ui->profileDisplay, &ProfileDisplay6::profileChanged, this, &SaveSeed6::profileChanged);
    connect(ui->profileDisplay, &ProfileDisplay6::profilesChanged, this, &SaveSeed6::profilesChanged);
    connect(ui->pushButtonSearch, &QPushButton::clicked, this, &SaveSeed6::startSearch);
    connect(ui->pushButtonDefaults, &QPushButton::clicked, this, &SaveSeed6::defaults);
    connect(ui->comboBoxSave, &QComboBox::currentIndexChanged, this, &SaveSeed6::inputsChanged);
    connect(ui->checkBoxTinyMT, &QCheckBox::toggled, this, [this](bool checked) {
        ui->spinBoxTimeSpread->setValue(checked ? 100 : 1000);
        inputsChanged();
    });
    connect(ui->checkBoxPokemon2, &QCheckBox::toggled, this, &SaveSeed6::inputsChanged);

    // Every input changes the estimate
    for (QLineEdit *edit : findChildren<QLineEdit *>())
    {
        connect(edit, &QLineEdit::textChanged, this, &SaveSeed6::updateEstimate);
    }
    for (QSpinBox *box : findChildren<QSpinBox *>())
    {
        connect(box, &QSpinBox::valueChanged, this, &SaveSeed6::updateEstimate);
    }
    for (QComboBox *box : findChildren<QComboBox *>())
    {
        connect(box, &QComboBox::currentIndexChanged, this, &SaveSeed6::updateEstimate);
    }
    connect(ui->doubleSpinBoxFrameRate, &QDoubleSpinBox::valueChanged, this, &SaveSeed6::updateEstimate);
    connect(ui->dateTimeEditLaunch, &QDateTimeEdit::dateTimeChanged, this, &SaveSeed6::updateEstimate);

    updateProfiles();
    inputsChanged();
}

SaveSeed6::~SaveSeed6()
{
    if (running)
    {
        running->cancelSearch();
        delete running; // joins the threads
    }

    QSettings setting;
    setting.beginGroup(settingPrefix);
    for (QSpinBox *box : ui->groupBoxSettings->findChildren<QSpinBox *>())
    {
        setting.setValue(box->objectName(), box->value());
    }
    setting.setValue("frameRate", ui->doubleSpinBoxFrameRate->value());
    setting.setValue("geometry", this->saveGeometry());
    setting.endGroup();

    delete ui;
}

void SaveSeed6::updateProfiles()
{
    ui->profileDisplay->updateProfiles();
}

SaveSeedConstants6 SaveSeed6::constants() const
{
    SaveSeedConstants6 constants;
    constants.pressToReseed = ui->spinBoxPressToReseed->value();
    constants.loadNoDraw = ui->spinBoxLoadNoDraw->value();
    constants.saveLatencyMin = ui->spinBoxSaveLatencyMin->value();
    constants.saveLatencyMax = std::max(ui->spinBoxSaveLatencyMin->value(), ui->spinBoxSaveLatencyMax->value());
    constants.fleeNoDraw = ui->spinBoxFleeNoDraw->value();
    constants.saveMenuNoDraw = ui->spinBoxSaveMenuNoDraw->value();
    constants.battleDraws = ui->spinBoxBattleDraws->value();
    constants.tinyToReseedMs = ui->spinBoxTinyToReseed->value();
    constants.launchToTinyMs = ui->spinBoxLaunchToTiny->value();
    constants.frameRate = ui->doubleSpinBoxFrameRate->value();
    return constants;
}

std::optional<SaveSeedPokemon6> SaveSeed6::pokemon(int column) const
{
    auto *species = findChild<ComboBox *>(QString("comboBoxPokemon%1").arg(column));
    u16 specie = species->getCurrentUShort();
    Game version = currentProfile ? currentProfile->getVersion() : Game::X;
    const PersonalInfo *info = PersonalLoader::getPersonal(version, specie);

    u8 level = findChild<QSpinBox *>(QString("spinBoxLevel%1").arg(column))->value();
    u8 nature = findChild<QComboBox *>(QString("comboBoxNature%1").arg(column))->currentIndex();
    std::array<u16, 6> stats;
    for (int i = 0; i < 6; i++)
    {
        stats[i] = findChild<QSpinBox *>(QString("spinBoxStat%1_%2").arg(column).arg(i))->value();
    }
    auto ivs = IVChecker::calculateIVRange(info->getStats(), { stats }, { level }, nature, 255, 255);

    SaveSeedPokemon6 pokemon;
    for (int i = 0; i < 6; i++)
    {
        if (ivs[i].empty())
        {
            return std::nullopt;
        }
        pokemon.ivMin[i] = ivs[i].front();
        pokemon.ivMax[i] = ivs[i].back();
    }
    pokemon.nature = nature;
    pokemon.ability = findChild<QComboBox *>(QString("comboBoxAbility%1").arg(column))->currentData().toUInt();
    pokemon.gender = findChild<QComboBox *>(QString("comboBoxGender%1").arg(column))->currentData().toUInt();

    // A single wild encounter (grass, cave, surfing): 1 PID roll, +2 with the Shiny Charm
    pokemon.settings.pidRolls = currentProfile && currentProfile->getShinyCharm() ? 3 : 1;
    pokemon.settings.perfectIVs = Wild6Model::undiscovered(specie) ? 3 : 0;
    pokemon.settings.genderRatio = info->getGender();
    if (currentProfile)
    {
        pokemon.settings.tsv = currentProfile->getTSV();
        pokemon.settings.trv = currentProfile->getTRV();
    }
    return pokemon;
}

std::optional<SaveSeed6::Search> SaveSeed6::search() const
{
    SaveSeedConstants6 c = constants();
    Search s;
    s.timed = ui->comboBoxSave->currentIndex() == 0;

    if (s.timed)
    {
        if (ui->textBoxEncounterAdvance->text().isEmpty() || ui->textBoxSaveTimer->text().isEmpty())
        {
            return std::nullopt;
        }
        auto [low, high] = SaveSeedMath6::timedSaveOutput(c, ui->textBoxEncounterAdvance->getUInt(),
                                                          SaveSeedMath6::frames(c, ui->textBoxSaveTimer->getUInt()));
        s64 spread = ui->spinBoxSaveSpread->value();
        s.n = { static_cast<u32>(std::max<s64>(1, low - spread)), static_cast<u32>(std::max<s64>(1, high + spread)) };
        s.nCentre = (low + high) / 2;
    }
    else
    {
        if (ui->textBoxPlayTime->text().isEmpty())
        {
            return std::nullopt;
        }
        u64 high = SaveSeedMath6::untimedSaveOutput(c, ui->textBoxPlayTime->getUInt(), ui->spinBoxBattles->value());
        s.n = { 1, static_cast<u32>(std::min<u64>(high, 0x0fffffff)) };
        s.nCentre = 0;
    }

    u32 time;
    if (ui->checkBoxTinyMT->isChecked())
    {
        if (ui->textBoxTinyMT->text().isEmpty())
        {
            return std::nullopt;
        }
        time = SaveSeedMath6::timeFromTiny(c, ui->textBoxTinyMT->getUInt());
    }
    else
    {
        time = SaveSeedMath6::timeFromClock(c, msSince2000(ui->dateTimeEditLaunch->dateTime()));
    }
    u32 timeSpread = ui->spinBoxTimeSpread->value();
    s.t = { time - timeSpread, time + timeSpread };

    if (ui->textBoxEncounterTime->text().isEmpty())
    {
        return std::nullopt;
    }
    s64 advance = SaveSeedMath6::encounterAdvance(c, SaveSeedMath6::frames(c, ui->textBoxEncounterTime->getUInt()));
    s.advance = around(advance, ui->spinBoxAdvanceSpread->value());

    auto first = pokemon(1);
    if (!first)
    {
        return std::nullopt;
    }
    s.first = *first;

    if (ui->checkBoxPokemon2->isChecked())
    {
        auto second = pokemon(2);
        if (!second || ui->textBoxSecondTime->text().isEmpty())
        {
            return std::nullopt;
        }
        s.second = second;
        s64 delta = SaveSeedMath6::secondDelta(c, SaveSeedMath6::frames(c, ui->textBoxSecondTime->getUInt()));
        s.delta = around(delta, ui->spinBoxSecondSpread->value());
    }
    return s;
}

void SaveSeed6::defaults()
{
    SaveSeedConstants6 c;
    ui->spinBoxPressToReseed->setValue(c.pressToReseed);
    ui->spinBoxLoadNoDraw->setValue(c.loadNoDraw);
    ui->spinBoxSaveLatencyMin->setValue(c.saveLatencyMin);
    ui->spinBoxSaveLatencyMax->setValue(c.saveLatencyMax);
    ui->spinBoxFleeNoDraw->setValue(c.fleeNoDraw);
    ui->spinBoxSaveMenuNoDraw->setValue(c.saveMenuNoDraw);
    ui->spinBoxBattleDraws->setValue(c.battleDraws);
    ui->spinBoxTinyToReseed->setValue(c.tinyToReseedMs);
    ui->spinBoxLaunchToTiny->setValue(c.launchToTinyMs);
    ui->doubleSpinBoxFrameRate->setValue(c.frameRate);
}

void SaveSeed6::inputsChanged()
{
    bool timed = ui->comboBoxSave->currentIndex() == 0;
    ui->labelEncounterAdvance->setVisible(timed);
    ui->textBoxEncounterAdvance->setVisible(timed);
    ui->labelSaveTimer->setVisible(timed);
    ui->textBoxSaveTimer->setVisible(timed);
    ui->labelSaveSpread->setVisible(timed);
    ui->spinBoxSaveSpread->setVisible(timed);
    ui->labelPlayTime->setVisible(!timed);
    ui->textBoxPlayTime->setVisible(!timed);
    ui->labelBattles->setVisible(!timed);
    ui->spinBoxBattles->setVisible(!timed);

    bool tiny = ui->checkBoxTinyMT->isChecked();
    ui->textBoxTinyMT->setEnabled(tiny);
    ui->dateTimeEditLaunch->setEnabled(!tiny);

    bool second = ui->checkBoxPokemon2->isChecked();
    for (QWidget *widget : ui->groupBoxFilters->findChildren<QWidget *>())
    {
        // Pokemon 2's column: names ending in 2, stats spinBoxStat2_<stat> (not spinBoxStat1_2, Pokemon 1's Def)
        QString name = widget->objectName();
        bool column2 = name.startsWith("spinBoxStat") ? name.startsWith("spinBoxStat2_") : name.endsWith("2");
        if (column2 || widget == ui->textBoxSecondTime || widget == ui->spinBoxSecondSpread)
        {
            if (widget != ui->checkBoxPokemon2)
            {
                widget->setEnabled(second);
            }
        }
    }
    updateEstimate();
}

void SaveSeed6::profileChanged(const Profile6 &profile)
{
    currentProfile = &profile;
    updateEstimate();
}

void SaveSeed6::startSearch()
{
    if (running)
    {
        return;
    }
    if (currentProfile == nullptr || (currentProfile->getVersion() & Game::XY) == Game::None)
    {
        QMessageBox msg(QMessageBox::Warning, tr("X/Y only"), tr("Select an X or Y profile."));
        msg.exec();
        return;
    }
    auto s = search();
    if (!s)
    {
        QMessageBox msg(QMessageBox::Warning, tr("Missing information"), tr("Please insert missing information"));
        msg.exec();
        return;
    }

    auto *searcher = new SaveSeedSearcher6(ui->textBoxPreviousSeed->getUInt(), s->n, s->t, s->advance, s->first);
    if (s->second)
    {
        searcher->setSecond(s->delta, *s->second);
    }

    QSettings setting;
    int threads = setting.value("settings/threads", QThread::idealThreadCount()).toInt();
    if (!searcher->startSearch(threads))
    {
        delete searcher;
        QMessageBox msg(QMessageBox::Warning, tr("Invalid settings"), tr("Check the windows: minimum <= maximum."));
        msg.exec();
        return;
    }

    running = searcher;
    model->clearModel();
    SaveSeedWindow6 n { s->nCentre, s->timed ? static_cast<s64>(s->n.second - s->n.first) / 2 : 0 };
    SaveSeedWindow6 t { static_cast<s64>(s->t.first + (s->t.second - s->t.first) / 2), static_cast<s64>(s->t.second - s->t.first) / 2 };
    SaveSeedWindow6 advance { static_cast<s64>(s->advance.first + s->advance.second) / 2,
                              static_cast<s64>(s->advance.second - s->advance.first) / 2 };
    model->setWindows(n, t, advance, s->second.has_value());

    ui->pushButtonSearch->setEnabled(false);
    ui->pushButtonCancel->setEnabled(true);
    ui->progressBar->setValue(0);

    auto *timer = new QTimer(this);
    connect(ui->pushButtonCancel, &QPushButton::clicked, timer, [this, searcher] {
        searcher->cancelSearch();
        ui->pushButtonCancel->setEnabled(false);
    });
    connect(timer, &QTimer::timeout, this, [this, searcher, timer] {
        model->addItems(searcher->getResults());
        ui->progressBar->setValue(searcher->getProgress());
        if (!searcher->isSearching())
        {
            timer->stop();
            model->addItems(searcher->getResults());
            model->sortByCentre();
            delete searcher;
            running = nullptr;
            ui->pushButtonSearch->setEnabled(true);
            ui->pushButtonCancel->setEnabled(false);
            timer->deleteLater();
        }
    });
    timer->start(200);
}

void SaveSeed6::updateEstimate()
{
    for (int column : { 1, 2 })
    {
        auto *label = findChild<QLabel *>(QString("labelIVs%1").arg(column));
        auto pkm = pokemon(column);
        QStringList ranges;
        if (pkm)
        {
            for (int i = 0; i < 6; i++)
            {
                ranges << (pkm->ivMin[i] == pkm->ivMax[i] ? QString::number(pkm->ivMin[i])
                                                          : QString("%1-%2").arg(pkm->ivMin[i]).arg(pkm->ivMax[i]));
            }
        }
        label->setText(pkm ? ranges.join(" / ") : "-");
    }

    auto s = search();
    if (!s)
    {
        ui->labelExpectedValue->setText("-");
        return;
    }
    SaveSeedSearcher6 estimate(0, s->n, s->t, s->advance, s->first);
    if (s->second)
    {
        estimate.setSecond(s->delta, *s->second);
    }
    double expected = estimate.expectedFalseMatches();
    QString text = QString::number(expected, 'g', 3);
    if (expected > 0.1 && !s->second)
    {
        text += " " + tr("(add Pokemon 2)");
    }
    ui->labelExpectedValue->setText(text);
}
