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
 * PokeFinderPlus: new file, X/Y egg window, adapted from Eggs8.
 */

#include "Eggs6.hpp"
#include "ui_Eggs6.h"
#include <Core/Enum/Game.hpp>
#include <Core/Gen6/Generators/EggGenerator6.hpp>
#include <Core/Gen6/Profile6.hpp>
#include <Core/Gen6/States/EggState6.hpp>
#include <Core/Parents/Daycare.hpp>
#include <Form/Controls/Controls.hpp>
#include <Form/Gen6/Profile/ProfileManager6.hpp>
#include <Model/Gen6/EggModel6.hpp>
#include <QMessageBox>
#include <QSettings>

static const QString settingPrefix = QStringLiteral("egg6");

Eggs6::Eggs6(QWidget *parent) : QWidget(parent), ui(new Ui::Eggs6)
{
    ui->setupUi(this);
    setAttribute(Qt::WA_QuitOnClose, false);

    ui->profileDisplay->setup(settingPrefix, Game::Gen6);

    model = new EggModel6(ui->tableView);
    ui->tableView->setModel(model);

    ui->textBoxSeed->setValues(InputType::Seed32Bit);
    ui->textBoxInitialAdvances->setValues(InputType::Advance32Bit);
    ui->textBoxMaxAdvances->setValues(InputType::Advance32Bit);
    ui->textBoxOffset->setValues(InputType::Advance32Bit);
    ui->textBoxTarget->setValues(InputType::Advance32Bit);

    ui->filter->disableControls(Controls::Height | Controls::Weight | Controls::Wild);

    ui->eggSettings->setup(Game::XY);

    ui->filter->enableHiddenAbility();

    connect(ui->profileDisplay, &ProfileDisplay6::profileChanged, this, &Eggs6::profileChanged);
    connect(ui->profileDisplay, &ProfileDisplay6::profilesChanged, this, &Eggs6::profilesChanged);
    connect(ui->pushButtonGenerate, &QPushButton::clicked, this, &Eggs6::generate);
    connect(ui->checkBoxAccept, &QCheckBox::toggled, this, &Eggs6::acceptToggled);
    connect(ui->eggSettings, &EggSettings::showInheritanceChanged, model, &EggModel6::setShowInheritance);
    connect(ui->filter, &Filter::showStatsChanged, model, &EggModel6::setShowStats);

    updateProfiles();

    QSettings setting;
    setting.beginGroup(settingPrefix);
    if (setting.contains("geometry"))
    {
        this->restoreGeometry(setting.value("geometry").toByteArray());
    }
    setting.endGroup();
}

Eggs6::~Eggs6()
{
    QSettings setting;
    setting.beginGroup(settingPrefix);
    setting.setValue("geometry", this->saveGeometry());
    setting.endGroup();

    delete ui;
}

void Eggs6::updateProfiles()
{
    ui->profileDisplay->updateProfiles();
}

void Eggs6::acceptToggled(bool accept)
{
    // 3DSRNGTool's X/Y egg delays: 16 accepting, 0 declining
    ui->textBoxOffset->setText(accept ? "16" : "0");
}

void Eggs6::generate()
{
    if (currentProfile == nullptr || (currentProfile->getVersion() & Game::XY) == Game::None)
    {
        QMessageBox msg(QMessageBox::Warning, tr("X/Y only"), tr("Select an X or Y profile."));
        msg.exec();
        return;
    }

    bool hiddenAbility = !ui->filter->getDisableFilters() && ui->filter->getAbility() == 2;
    if (!ui->eggSettings->isValid(hiddenAbility))
    {
        return;
    }
    if (ui->eggSettings->reorderParents())
    {
        QMessageBox box(QMessageBox::Information, tr("Parents Reordered"), tr("Parent were swapped to match the game"));
        box.exec();
    }

    if (!ui->filter->isValid())
    {
        return;
    }

    model->clearModel();

    u32 initialAdvances = ui->textBoxInitialAdvances->getUInt();
    u32 maxAdvances = ui->textBoxMaxAdvances->getUInt();
    u32 offset = ui->textBoxOffset->getUInt();
    Daycare daycare = ui->eggSettings->getDaycare(false);

    auto filter = ui->filter->getFilter<StateFilter>();
    EggGenerator6 generator(initialAdvances, maxAdvances, offset, daycare, ui->checkBoxAccept->isChecked(), *currentProfile, filter);

    auto states = generator.generate(ui->textBoxSeed->getUInt());
    model->setTarget(ui->textBoxTarget->text().isEmpty() ? -1 : static_cast<s64>(ui->textBoxTarget->getUInt()));
    model->addItems(states);
}

void Eggs6::profileChanged(const Profile6 &profile)
{
    currentProfile = &profile;
}
