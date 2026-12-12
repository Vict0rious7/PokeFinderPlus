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
 * Modified 2026-11-07 by Vict0rious7 for PokeFinderPlus (unofficial fork):
 * Gen 6 (XY, ORAS) in the game list; setGame().
 * Modified 2026-12-07: KOs per entry, turned into EVs (EVTracker); invalid entry message.
 * Modified 2026-12-12: setPokemon().
 */

#include "IVCalculator.hpp"
#include "ui_IVCalculator.h"
#include <Core/Enum/Game.hpp>
#include <Core/Parents/PersonalInfo.hpp>
#include <Core/Parents/PersonalLoader.hpp>
#include <Core/Util/IVChecker.hpp>
#include <Core/Util/Translator.hpp>
#include <Form/Controls/ComboBox.hpp> // PokeFinderPlus
#include <QDialog> // PokeFinderPlus
#include <QGridLayout> // PokeFinderPlus
#include <QMessageBox> // PokeFinderPlus
#include <QPushButton> // PokeFinderPlus
#include <QSettings>
#include <QSpinBox>
#include <algorithm>

IVCalculator::IVCalculator(QWidget *parent) : QWidget(parent), ui(new Ui::IVCalculator), rows(0)
{
    ui->setupUi(this);
    setAttribute(Qt::WA_QuitOnClose, false);
    setAttribute(Qt::WA_DeleteOnClose);

    ui->comboBoxNature->addItems(Translator::getNatures());
    ui->comboBoxHiddenPower->addItems(Translator::getHiddenPowers());

    ui->comboBoxPokemon->enableAutoComplete();

    ui->comboBoxGame->setup({ toInt(Game::Gen3), toInt(Game::Platinum), toInt(Game::HGSS), toInt(Game::BW2), toInt(Game::Gen6),
                              toInt(Game::SwSh), toInt(Game::BDSP) });

    ui->labelNextLevel->setToolTip(tr("Next level may not be completely accurate without specifying a nature"));

    connect(ui->pushButtonAddRow, &QPushButton::clicked, this, &IVCalculator::addEntry);
    connect(ui->pushButtonRemoveRow, &QPushButton::clicked, this, &IVCalculator::removeEntry);
    connect(ui->pushButtonFindIVs, &QPushButton::clicked, this, &IVCalculator::findIVs);
    connect(ui->comboBoxPokemon, &QComboBox::currentIndexChanged, this, &IVCalculator::pokemonIndexChanged);
    connect(ui->comboBoxAltForm, &QComboBox::currentIndexChanged, this, &IVCalculator::altformIndexChanged);
    connect(ui->comboBoxGame, &QComboBox::currentIndexChanged, this, &IVCalculator::gameIndexChanged);

    addEntry();
    gameIndexChanged(0);

    QSettings setting;
    if (setting.contains("ivCalculator/geometry"))
    {
        this->restoreGeometry(setting.value("ivCalculator/geometry").toByteArray());
    }
}

void IVCalculator::setGame(Game version)
{
    // PokeFinderPlus: lets a window open the calculator on its own game (e.g. the Gen 6 Seed Finder)
    int index = ui->comboBoxGame->findData(toInt(version));
    if (index != -1)
    {
        ui->comboBoxGame->setCurrentIndex(index);
    }
}

void IVCalculator::setPokemon(u16 specie, u8 level)
{
    // PokeFinderPlus: lets a window open the calculator on the Pokemon it already knows (e.g. the Gen 6 Seed Finder's fossil)
    int index = ui->comboBoxPokemon->findData(specie);
    if (index != -1)
    {
        ui->comboBoxPokemon->setCurrentIndex(index);
    }
    if (level != 0)
    {
        if (auto *box = qobject_cast<QSpinBox *>(ui->gridLayoutEntry->itemAtPosition(1, 0)->widget()))
        {
            box->setValue(level);
        }
    }
}

IVCalculator::~IVCalculator()
{
    QSettings setting;
    setting.setValue("ivCalculator/geometry", this->saveGeometry());

    delete ui;
}

void IVCalculator::displayIVs(QLabel *label, const std::vector<u8> &ivs)
{
    QString result;

    if (ivs.empty())
    {
        result = tr("Invalid");
    }
    else
    {
        bool flag = false;
        for (size_t i = 0; i < ivs.size(); i++)
        {
            if (i == 0)
            {
                result += QString::number(ivs[i]);
            }
            else
            {
                if (ivs[i] == ivs[i - 1] + 1)
                {
                    flag = true;

                    // Check to see if we need to cap here.
                    if (i == ivs.size() - 1)
                    {
                        result += QString("-%1").arg(ivs[i]);
                    }
                }
                else
                {
                    if (flag)
                    {
                        flag = false;
                        result += QString("-%1, %2").arg(ivs[i - 1]).arg(ivs[i]);
                    }
                    else
                    {
                        result += QString(", %1").arg(ivs[i]);
                    }
                }
            }
        }
    }

    label->setText(result);
}

void IVCalculator::addEntry()
{
    auto *level = new QSpinBox(ui->scrollAreaWidgetContents);
    level->setRange(1, 100);

    auto *hp = new QSpinBox(ui->scrollAreaWidgetContents);
    hp->setRange(1, 651); // Blissey

    auto *atk = new QSpinBox(ui->scrollAreaWidgetContents);
    atk->setRange(1, 437); // Kartana

    auto *def = new QSpinBox(ui->scrollAreaWidgetContents);
    def->setRange(1, 545); // Shuckle

    auto *spa = new QSpinBox(ui->scrollAreaWidgetContents);
    spa->setRange(1, 435); // Deoxys (Attack Form)

    auto *spd = new QSpinBox(ui->scrollAreaWidgetContents);
    spd->setRange(1, 545); // Shuckle

    auto *spe = new QSpinBox(ui->scrollAreaWidgetContents);
    spe->setRange(1, 479); // Regieleki

    rows++;
    ui->gridLayoutEntry->addWidget(level, rows, 0);
    ui->gridLayoutEntry->addWidget(hp, rows, 1);
    ui->gridLayoutEntry->addWidget(atk, rows, 2);
    ui->gridLayoutEntry->addWidget(def, rows, 3);
    ui->gridLayoutEntry->addWidget(spa, rows, 4);
    ui->gridLayoutEntry->addWidget(spd, rows, 5);
    ui->gridLayoutEntry->addWidget(spe, rows, 6);

    // PokeFinderPlus: Pokemon defeated since the previous entry. The first entry is the stats when obtained (0 EVs).
    if (rows > 1)
    {
        auto *koButton = new QPushButton("0", ui->scrollAreaWidgetContents);
        int row = rows;
        connect(koButton, &QPushButton::clicked, this, [this, row] { editKOs(row); });
        ui->gridLayoutEntry->addWidget(koButton, rows, 7);
    }
    kos.emplace_back();
}

void IVCalculator::altformIndexChanged(int index)
{
    if (index >= 0)
    {
        Game version = ui->comboBoxGame->getEnum<Game>();
        u16 specie = ui->comboBoxPokemon->getCurrentUShort();

        const PersonalInfo *info = PersonalLoader::getPersonal(version, specie, index);

        std::array<u8, 6> stats = info->getStats();
        ui->labelBaseHPValue->setText(QString::number(stats[0]));
        ui->labelBaseAtkValue->setText(QString::number(stats[1]));
        ui->labelBaseDefValue->setText(QString::number(stats[2]));
        ui->labelBaseSpAValue->setText(QString::number(stats[3]));
        ui->labelBaseSpDValue->setText(QString::number(stats[4]));
        ui->labelBaseSpeValue->setText(QString::number(stats[5]));
    }
}

void IVCalculator::editKOs(int row)
{
    // PokeFinderPlus: Pokemon defeated before entry row (since the previous entry), Exp. Share and hordes included
    QDialog dialog(this);
    dialog.setWindowTitle(tr("KOs"));
    auto *layout = new QGridLayout(&dialog);

    auto *entries = new QGridLayout();
    entries->addWidget(new QLabel(tr("Pokémon"), &dialog), 0, 0);
    entries->addWidget(new QLabel(tr("Count"), &dialog), 0, 1);

    std::vector<std::pair<ComboBox *, QSpinBox *>> lines;
    auto addLine = [&](u16 specie, u16 count) {
        auto *pokemon = new ComboBox(&dialog);
        for (int i = 0; i < ui->comboBoxPokemon->count(); i++)
        {
            pokemon->addItem(ui->comboBoxPokemon->itemText(i), ui->comboBoxPokemon->itemData(i));
        }
        pokemon->enableAutoComplete();
        int index = pokemon->findData(specie);
        pokemon->setCurrentIndex(index == -1 ? 0 : index);

        auto *number = new QSpinBox(&dialog);
        number->setRange(1, 999);
        number->setValue(count);

        int line = static_cast<int>(lines.size()) + 1;
        entries->addWidget(pokemon, line, 0);
        entries->addWidget(number, line, 1);
        lines.emplace_back(pokemon, number);
    };

    for (const auto &[specie, count] : kos[row - 1])
    {
        addLine(specie, count);
    }

    auto *add = new QPushButton(tr("Add row"), &dialog);
    auto *remove = new QPushButton(tr("Remove row"), &dialog);
    auto *ok = new QPushButton(tr("OK"), &dialog);
    ok->setDefault(true);

    connect(add, &QPushButton::clicked, &dialog, [&] {
        // Same Pokemon as the previous line: farming one species is the usual case
        addLine(lines.empty() ? 0 : lines.back().first->getCurrentUShort(), 1);
    });
    connect(remove, &QPushButton::clicked, &dialog, [&] {
        if (!lines.empty())
        {
            delete lines.back().first;
            delete lines.back().second;
            lines.pop_back();
        }
    });
    connect(ok, &QPushButton::clicked, &dialog, &QDialog::accept);

    layout->addWidget(add, 0, 0);
    layout->addWidget(remove, 0, 1);
    layout->addWidget(ok, 0, 2);
    layout->addLayout(entries, 1, 0, 1, 3);
    layout->setRowStretch(2, 1);

    if (lines.empty())
    {
        add->click();
    }

    if (dialog.exec() == QDialog::Accepted)
    {
        std::vector<std::pair<u16, u16>> entry;
        int total = 0;
        for (const auto &[pokemon, number] : lines)
        {
            entry.emplace_back(pokemon->getCurrentUShort(), number->value());
            total += number->value();
        }
        kos[row - 1] = entry;

        auto *button = reinterpret_cast<QPushButton *>(ui->gridLayoutEntry->itemAtPosition(row, 7)->widget());
        button->setText(QString::number(total));
    }
}

void IVCalculator::findIVs()
{
    std::vector<std::array<u16, 6>> stats;
    std::vector<u8> levels;

    for (int row = 1; row <= rows; row++)
    {
        QLayoutItem *item = ui->gridLayoutEntry->itemAtPosition(row, 0);
        auto *widget = reinterpret_cast<QSpinBox *>(item->widget());

        levels.emplace_back(widget->value());

        std::array<u16, 6> stat;
        for (int column = 1; column < 7; column++)
        {
            item = ui->gridLayoutEntry->itemAtPosition(row, column);
            widget = reinterpret_cast<QSpinBox *>(item->widget());
            stat[column - 1] = widget->value();
        }
        stats.emplace_back(stat);
    }

    u8 nature = static_cast<u8>(ui->comboBoxNature->currentIndex() - 1);
    u8 hiddenPower = static_cast<u8>(ui->comboBoxHiddenPower->currentIndex() - 1);
    Game version = ui->comboBoxGame->getEnum<Game>();
    u8 characteristic = (version & Game::Gen3) != Game::None ? 255 : static_cast<u8>(ui->comboBoxCharacteristic->currentIndex() - 1);

    u16 specie = ui->comboBoxPokemon->getCurrentUShort();
    u8 altform = ui->comboBoxAltForm->currentIndex();
    const PersonalInfo *info = PersonalLoader::getPersonal(version, specie, altform);

    // PokeFinderPlus: EVs from the Pokemon defeated before each entry
    std::vector<std::vector<EVEvent>> events;
    bool hasKOs = false;
    for (const auto &entry : kos)
    {
        std::vector<EVEvent> &current = events.emplace_back();
        for (const auto &[ko, count] : entry)
        {
            EVEvent event;
            event.specie = ko;
            event.countMin = count;
            event.countMax = count;
            current.emplace_back(event);
            hasKOs = true;
        }
    }
    std::vector<EVRange> evs = EVTracker::track(version, events);

    auto ivs = IVChecker::calculateIVRange(info->getStats(), stats, levels, evs, nature, characteristic, hiddenPower);

    displayIVs(ui->labelHPIVValue, ivs[0]);
    displayIVs(ui->labelAtkIVValue, ivs[1]);
    displayIVs(ui->labelDefIVValue, ivs[2]);
    displayIVs(ui->labelSpAIVValue, ivs[3]);
    displayIVs(ui->labelSpDIVValue, ivs[4]);
    displayIVs(ui->labelSpeIVValue, ivs[5]);

    if (hasKOs && std::ranges::any_of(ivs, [](const std::vector<u8> &stat) { return stat.empty(); }))
    {
        int row = IVChecker::invalidEntry(info->getStats(), stats, levels, evs, nature, characteristic);
        if (row != -1)
        {
            QMessageBox::warning(this, tr("Invalid"), tr("No IVs fit row %1").arg(row + 1));
        }
    }

    auto nextLevel = IVChecker::nextLevel(info->getStats(), ivs, levels.back(), nature, evs.back()); // PokeFinderPlus: EVs
    ui->labelNextLevelValue->setText(QString("%1, %2, %3, %4, %5, %6")
                                         .arg(nextLevel[0])
                                         .arg(nextLevel[1])
                                         .arg(nextLevel[2])
                                         .arg(nextLevel[3])
                                         .arg(nextLevel[4])
                                         .arg(nextLevel[5]));

    emit ivsCalculated(ivs);
    emit pokemonCalculated(specie, ui->comboBoxNature->currentIndex() - 1, *std::min_element(levels.begin(), levels.end()),
                           characteristic == 255 ? -1 : characteristic); // PokeFinderPlus: characteristic
}

void IVCalculator::gameIndexChanged(int index)
{
    if (index >= 0)
    {
        Game version = static_cast<Game>(ui->comboBoxGame->getCurrentUInt());

        const PersonalInfo *info = PersonalLoader::getPersonal(version);

        bool hasCharacteristics = (version & Game::Gen3) == Game::None;
        ui->labelCharacteristic->setVisible(hasCharacteristics);
        ui->comboBoxCharacteristic->setVisible(hasCharacteristics);
        if (hasCharacteristics)
        {
            int index = ui->comboBoxCharacteristic->currentIndex();
            ui->comboBoxCharacteristic->clear();
            ui->comboBoxCharacteristic->addItem(tr("None"));
            ui->comboBoxCharacteristic->addItems(Translator::getCharacteristics(version));
            if (index != -1)
            {
                ui->comboBoxCharacteristic->setCurrentIndex(index);
            }
        }

        u16 max = 0;
        if ((version & Game::Gen3) != Game::None)
        {
            max = 386;
        }
        else if ((version & Game::Gen4) != Game::None)
        {
            max = 493;
        }
        else if ((version & Game::Gen5) != Game::None)
        {
            max = 649;
        }
        else if ((version & Game::Gen6) != Game::None) // PokeFinderPlus
        {
            max = 721;
        }
        else if ((version & Game::SwSh) != Game::None)
        {
            max = 898;
        }
        else
        {
            max = 493;
        }

        std::vector<u16> species;
        species.reserve(max);
        for (int i = 1; i <= max; i++)
        {
            if (info[i].getPresent())
            {
                species.emplace_back(i);
            }
        }

        ui->comboBoxPokemon->clear();
        for (u16 specie : species)
        {
            ui->comboBoxPokemon->addItem(QString::fromStdString(Translator::getSpecie(specie)), specie);
        }
    }
}

void IVCalculator::pokemonIndexChanged(int index)
{
    if (index >= 0)
    {
        Game version = ui->comboBoxGame->getEnum<Game>();
        u16 specie = ui->comboBoxPokemon->getCurrentUShort();

        const PersonalInfo *info = PersonalLoader::getPersonal(version, specie);
        u8 formCount = info->getFormCount();

        ui->labelAltForm->setVisible(formCount > 1);
        ui->comboBoxAltForm->setVisible(formCount > 1);

        ui->comboBoxAltForm->clear();
        for (u8 i = 0; i < formCount; i++)
        {
            auto const &form = Translator::getForm(specie, i);
            if (form.empty())
            {
                ui->comboBoxAltForm->addItem(QString::number(i));
            }
            else
            {
                ui->comboBoxAltForm->addItem(QString::fromStdString(form));
            }
        }
    }
}

void IVCalculator::removeEntry()
{
    if (rows == 1)
    {
        return;
    }

    for (int column = 0; column < 8; column++) // PokeFinderPlus: KOs column
    {
        QLayoutItem *item = ui->gridLayoutEntry->itemAtPosition(rows, column);
        ui->gridLayoutEntry->removeItem(item);

        delete item->widget();
        delete item;
    }

    kos.pop_back(); // PokeFinderPlus
    rows--;
}
