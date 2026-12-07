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
 * PokeFinderPlus: new file, X/Y wild window (single encounters), adapted from Static6.
 */

#include "Wild6.hpp"
#include "ui_Wild6.h"
#include <Core/Enum/Game.hpp>
#include <Core/Enum/Lead.hpp>
#include <Core/Gen6/Encounters6.hpp>
#include <Core/Gen6/Generators/WildGenerator6.hpp>
#include <Core/Gen6/Profile6.hpp>
#include <Core/Gen6/Wild6.hpp>
#include <Core/Gen6/WildArea6.hpp>
#include <Core/Parents/PersonalInfo.hpp>
#include <Core/Parents/PersonalLoader.hpp>
#include <Core/Util/Translator.hpp>
#include <Form/Controls/Controls.hpp>
#include <Form/Gen6/Profile/ProfileManager6.hpp>
#include <Model/Gen6/StaticModel6.hpp>
#include <QMessageBox>
#include <QSettings>

static const QString settingPrefix = QStringLiteral("wild6");

namespace
{
    bool isRod(WildType6 type)
    {
        return type == WildType6::OldRod || type == WildType6::GoodRod || type == WildType6::SuperRod;
    }

    /// 3DSRNGTool's delays: Normal Wild 6, Rock Smash 280, Fishing 14, Friend Safari 6
    u32 delay(WildType6 type)
    {
        return type == WildType6::RockSmash ? 280 : isRod(type) ? 14 : 6;
    }
}

Wild6::Wild6(QWidget *parent) : QWidget(parent), ui(new Ui::Wild6)
{
    ui->setupUi(this);
    setAttribute(Qt::WA_QuitOnClose, false);

    ui->profileDisplay->setup(settingPrefix, Game::Gen6);

    model = new StaticModel6(ui->tableView);
    ui->tableView->setModel(model);

    ui->textBoxSeed->setValues(InputType::Seed32Bit);
    ui->textBoxInitialAdvances->setValues(InputType::Advance32Bit);
    ui->textBoxMaxAdvances->setValues(InputType::Advance32Bit);
    ui->textBoxOffset->setValues(InputType::Advance32Bit);
    ui->textBoxTarget->setValues(InputType::Advance32Bit);

    ui->comboMenuLead->addAction(tr("None"), toInt(Lead::None));
    ui->comboMenuLead->addMenu(tr("Synchronize"), Translator::getNatures());

    for (const QString &name :
         { tr("Grass"), tr("Cave"), tr("Yellow Flowers"), tr("Purple Flowers"), tr("Red Flowers"), tr("Rough Terrain"), tr("Surfing"),
           tr("Rock Smash"), tr("Old Rod"), tr("Good Rod"), tr("Super Rod"), tr("Friend Safari") })
    {
        ui->comboBoxEncounter->addItem(name);
    }
    ui->comboBoxPokemon->enableAutoComplete();
    ui->spinBoxLevel->setValue(30);

    ui->filter->disableControls(Controls::Wild | Controls::Height | Controls::Weight);

    connect(ui->profileDisplay, &ProfileDisplay6::profileChanged, this, &Wild6::profileChanged);
    connect(ui->profileDisplay, &ProfileDisplay6::profilesChanged, this, &Wild6::profilesChanged);
    connect(ui->pushButtonGenerate, &QPushButton::clicked, this, &Wild6::generate);
    connect(ui->comboBoxEncounter, &QComboBox::currentIndexChanged, this, &Wild6::encounterIndexChanged);
    connect(ui->comboBoxLocation, &QComboBox::currentIndexChanged, this, &Wild6::locationIndexChanged);
    connect(ui->comboBoxPokemon, &QComboBox::currentIndexChanged, this, &Wild6::pokemonIndexChanged);
    connect(ui->checkBoxHiddenAbility, &QCheckBox::toggled, this, [this] { pokemonIndexChanged(ui->comboBoxPokemon->currentIndex()); });
    connect(ui->filter, &Filter::showStatsChanged, model, &StaticModel6::setShowStats);

    updateProfiles();

    QSettings setting;
    setting.beginGroup(settingPrefix);
    if (setting.contains("geometry"))
    {
        this->restoreGeometry(setting.value("geometry").toByteArray());
    }
    setting.endGroup();
}

Wild6::~Wild6()
{
    QSettings setting;
    setting.beginGroup(settingPrefix);
    setting.setValue("geometry", this->saveGeometry());
    setting.endGroup();

    delete ui;
}

void Wild6::updateProfiles()
{
    ui->profileDisplay->updateProfiles();
}

void Wild6::encounterIndexChanged(int index)
{
    if (index < 0 || currentProfile == nullptr)
    {
        return;
    }

    auto type = static_cast<WildType6>(index);
    bool safari = type == WildType6::FriendSafari;
    ui->spinBoxChain->setEnabled(isRod(type));
    ui->checkBoxHiddenAbility->setEnabled(safari);
    ui->textBoxOffset->setText(QString::number(delay(type)));

    areas = safari ? std::vector<const WildArea6 *>() : Encounters6::getWildAreas(currentProfile->getVersion(), type);
    ui->comboBoxLocation->blockSignals(true);
    ui->comboBoxLocation->clear();
    for (const WildArea6 *area : areas)
    {
        ui->comboBoxLocation->addItem(QString::fromUtf8(area->location));
    }
    ui->comboBoxLocation->setEnabled(!safari);
    ui->comboBoxLocation->blockSignals(false);
    locationIndexChanged(ui->comboBoxLocation->currentIndex());
}

void Wild6::generate()
{
    if (!ui->filter->isValid())
    {
        return;
    }
    if (currentProfile == nullptr || (currentProfile->getVersion() & Game::XY) == Game::None)
    {
        QMessageBox msg(QMessageBox::Warning, tr("X/Y only"), tr("Select an X or Y profile."));
        msg.exec();
        return;
    }
    int index = ui->comboBoxPokemon->currentIndex();
    if (index < 0 || index >= static_cast<int>(species.size()))
    {
        return;
    }

    model->clearModel();

    auto type = static_cast<WildType6>(ui->comboBoxEncounter->currentIndex());
    auto [specie, form] = species[index];
    const PersonalInfo *info = PersonalLoader::getPersonal(currentProfile->getVersion(), specie, form);

    auto lead = ui->comboMenuLead->getEnum<Lead>();
    Wild6Settings settings;
    settings.pidRolls = Wild6Model::pidRolls(type, currentProfile->getShinyCharm(), ui->spinBoxChain->value());
    settings.perfectIVs = ui->spinBoxIVCount->value();
    settings.hiddenAbility = type == WildType6::FriendSafari && ui->checkBoxHiddenAbility->isChecked();
    settings.synced = ui->checkBoxAssumeSynced->isChecked();
    settings.syncNature = lead <= Lead::SynchronizeEnd ? toInt(lead) : 255;
    settings.genderRatio = info->getGender();

    auto filter = ui->filter->getFilter<StateFilter>();
    WildGenerator6 generator(ui->textBoxInitialAdvances->getUInt(), ui->textBoxMaxAdvances->getUInt(), ui->textBoxOffset->getUInt(),
                             settings, ui->spinBoxLevel->value(), info, *currentProfile, filter);

    auto states = generator.generate(ui->textBoxSeed->getUInt());
    model->setTarget(ui->textBoxTarget->text().isEmpty() ? -1 : static_cast<s64>(ui->textBoxTarget->getUInt()));
    model->addItems(states);
}

void Wild6::locationIndexChanged(int index)
{
    species.clear();
    if (ui->comboBoxEncounter->currentIndex() == toInt(WildType6::FriendSafari))
    {
        for (u16 specie = 1; specie <= 721; specie++)
        {
            species.emplace_back(specie, 0);
        }
    }
    else if (index >= 0 && index < static_cast<int>(areas.size()))
    {
        const WildArea6 *area = areas[index];
        for (u8 i = 0; i < area->count; i++)
        {
            std::pair<u16, u8> entry(area->pokemon[i].specie, area->pokemon[i].form);
            if (std::find(species.begin(), species.end(), entry) == species.end())
            {
                species.emplace_back(entry);
            }
        }
    }

    ui->comboBoxPokemon->blockSignals(true);
    ui->comboBoxPokemon->clear();
    for (auto [specie, form] : species)
    {
        ui->comboBoxPokemon->addItem(QString::fromStdString(Translator::getSpecie(specie, form)));
    }
    ui->comboBoxPokemon->blockSignals(false);
    pokemonIndexChanged(ui->comboBoxPokemon->currentIndex());
}

void Wild6::pokemonIndexChanged(int index)
{
    if (index < 0 || index >= static_cast<int>(species.size()))
    {
        return;
    }

    bool safari = ui->comboBoxEncounter->currentIndex() == toInt(WildType6::FriendSafari);
    u16 specie = species[index].first;
    if (safari)
    {
        ui->spinBoxLevel->setValue(30); // Every Friend Safari Pokemon is level 30
    }
    else
    {
        // Highest level the species has in this table; set it to the level seen in game for the stats
        int location = ui->comboBoxLocation->currentIndex();
        if (location >= 0 && location < static_cast<int>(areas.size()))
        {
            u8 level = 0;
            const WildArea6 *area = areas[location];
            for (u8 i = 0; i < area->count; i++)
            {
                if (area->pokemon[i].specie == specie && area->pokemon[i].form == species[index].second)
                {
                    level = std::max(level, area->pokemon[i].level);
                }
            }
            ui->spinBoxLevel->setValue(level);
        }
    }
    ui->spinBoxIVCount->setValue(std::max(safari ? 2 : 0, Wild6Model::undiscovered(specie) ? 3 : 0));
}

void Wild6::profileChanged(const Profile6 &profile)
{
    currentProfile = &profile;
    encounterIndexChanged(ui->comboBoxEncounter->currentIndex());
}
