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
 * PokeFinderPlus: new file, Gen 6 initial seed search results.
 */

#include "SeedModel6.hpp"
#include <Core/Gen6/StaticTemplate6.hpp>
#include <Core/Parents/PersonalInfo.hpp>
#include <Core/Util/Translator.hpp>

namespace
{
    enum Column
    {
        Seed,
        Frame1,
        Frame2, // time since the base seed in a quick search
        Gap,
        Nature,
        Ability,
        Gender,
        Characteristic
    };

    constexpr int TRAITS = 4;
}

SeedModel6::SeedModel6(QObject *parent) : TableModel(parent)
{
}

int SeedModel6::columnCount(const QModelIndex &parent) const
{
    // Quick: seed, frame, time, 4 traits; full: seed, 2 frames, gap, 4 traits per Pokemon
    return quick ? 3 + TRAITS : 4 + 2 * TRAITS;
}

QVariant SeedModel6::data(const QModelIndex &index, int role) const
{
    if (role != Qt::DisplayRole && role != Qt::UserRole)
    {
        return QVariant();
    }
    const auto &result = model[index.row()];
    bool sort = role == Qt::UserRole;
    int column = index.column();
    if (quick && column >= Gap)
    {
        column++; // no gap column
    }
    if (column < Nature)
    {
        switch (column)
        {
        case Seed:
            return sort ? QVariant(result.seed) : QString::number(result.seed, 16).toUpper().rightJustified(8, '0');
        case Frame1:
            return result.frame1;
        case Frame2:
            if (quick)
            {
                // GPU Tools: the seed grows by one per millisecond of boot time
                u32 ms = timeSinceBase(result.seed);
                if (sort)
                {
                    return ms;
                }
                return QString("%1:%2:%3.%4")
                    .arg(ms / 3600000)
                    .arg(ms / 60000 % 60, 2, 10, QChar('0'))
                    .arg(ms / 1000 % 60, 2, 10, QChar('0'))
                    .arg(ms % 1000, 3, 10, QChar('0'));
            }
            return result.frame2;
        case Gap: // timer frames between the two revivals, as typed in the gap box
            return static_cast<int>(result.frame2 - result.frame1) - static_cast<int>(SeedSearcher6::FOSSIL_DRAWS)
                + static_cast<int>(SeedSearcher6::revivalSceneLoss(pokemon && (pokemon->getVersion() & Game::ORAS) != Game::None));
        }
    }

    const SeedTraits6 &traits = result.traits[(column - Nature) / TRAITS];
    QString text = "-";
    switch ((column - Nature) % TRAITS)
    {
    case 0:
        if (traits.nature < 25)
        {
            text = QString::fromStdString(Translator::getNature(traits.nature));
        }
        break;
    case 1:
        if (traits.ability < 2 && pokemon)
        {
            text = QString::fromStdString(Translator::getAbility(pokemon->getInfo()->getAbility(traits.ability)));
        }
        break;
    case 2:
        if (traits.gender < 2)
        {
            text = traits.gender == 0 ? "♂" : "♀";
        }
        break;
    case 3:
        if (traits.characteristic < 30)
        {
            text = QString::fromStdString(Translator::getCharacteristic(traits.characteristic, CharacteristicGeneration::Gen6));
        }
        break;
    }
    return text;
}

QVariant SeedModel6::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (role == Qt::DisplayRole && orientation == Qt::Horizontal)
    {
        if (quick && section >= Gap)
        {
            section++;
        }
        switch (section)
        {
        case Seed:
            return tr("Seed");
        case Frame1:
            return quick ? tr("Frame") : tr("Frame 1");
        case Frame2:
            return quick ? tr("Time since base seed") : tr("Frame 2");
        case Gap:
            return tr("Gap");
        }
        // PokeFinderPlus: traits, numbered in a full search
        const QStringList names = { tr("Nature"), tr("Ability"), tr("Gender"), tr("Characteristic") };
        QString name = names[(section - Nature) % TRAITS];
        return quick ? name : QString("%1 %2").arg(name).arg((section - Nature) / TRAITS + 1);
    }
    return QVariant();
}

void SeedModel6::setSearch(bool quick, u32 base, const StaticTemplate6 *pokemon)
{
    beginResetModel();
    this->quick = quick;
    this->base = base;
    this->pokemon = pokemon;
    endResetModel();
}

SeedProxyModel6::SeedProxyModel6(QObject *parent, SeedModel6 *model) : QSortFilterProxyModel(parent), model(model)
{
    setSourceModel(model);
    setSortRole(Qt::UserRole);
}

void SeedProxyModel6::setFilters(const std::array<SeedTraits6, 2> &traits, std::optional<std::pair<u32, u32>> time)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 10, 0)
    beginFilterChange();
    this->traits = traits;
    this->time = time;
    endFilterChange(Direction::Rows);
#else
    this->traits = traits;
    this->time = time;
    invalidateRowsFilter();
#endif
}

bool SeedProxyModel6::filterAcceptsRow(int row, const QModelIndex &parent) const
{
    const SeedResult6 &result = model->getItem(row);
    if (!result.traits[0].fits(traits[0]) || (!model->isQuick() && !result.traits[1].fits(traits[1])))
    {
        return false;
    }
    if (time && model->isQuick())
    {
        u32 ms = model->timeSinceBase(result.seed);
        return ms >= time->first && ms <= time->second;
    }
    return true;
}
