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
 * PokeFinderPlus: new file, X/Y egg generator results (Time and Shift as in StaticModel6).
 */

#include "EggModel6.hpp"
#include <Core/Util/Translator.hpp>

EggModel6::EggModel6(QObject *parent) : TableModel(parent), showInheritance(false), showStats(false)
{
}

int EggModel6::columnCount(const QModelIndex &parent) const
{
    return header.size();
}

QVariant EggModel6::data(const QModelIndex &index, int role) const
{
    if (role == Qt::DisplayRole)
    {
        const auto &state = model[index.row()];
        int column = index.column();
        switch (column)
        {
        case 0:
            return state.getAdvances();
        case 1:
        {
            // Advances at 60 per second
            u64 ms = static_cast<u64>(state.getAdvances()) * 1000 / 60;
            return QString("%1:%2.%3").arg(ms / 60000).arg(ms / 1000 % 60, 2, 10, QChar('0')).arg(ms % 1000, 3, 10, QChar('0'));
        }
        case 2:
            if (target < 0)
            {
                return QString("-");
            }
            return QString("%1%2").arg(state.getAdvances() >= target ? "+" : "").arg(static_cast<s64>(state.getAdvances()) - target);
        case 3:
            return QString::number(state.getSeed(), 16).toUpper().rightJustified(16, '0');
        case 4:
            return QString::number(state.getEC(), 16).toUpper().rightJustified(8, '0');
        case 5:
            return state.getHasPID() ? QString::number(state.getPID(), 16).toUpper().rightJustified(8, '0') : QString("-");
        case 6:
        {
            if (!state.getHasPID())
            {
                return QString("-");
            }
            u8 shiny = state.getShiny();
            return shiny == 2 ? tr("Square") : shiny == 1 ? tr("Star") : tr("No");
        }
        case 7:
            return QString::fromStdString(Translator::getNature(state.getNature()));
        case 8:
            if (state.getAbility() == 0 || state.getAbility() == 1)
            {
                return QString("%1: %2")
                    .arg(state.getAbility())
                    .arg(QString::fromStdString(Translator::getAbility(state.getAbilityIndex())));
            }
            return QString("H (%1)").arg(QString::fromStdString(Translator::getAbility(state.getAbilityIndex())));
        case 9:
        case 10:
        case 11:
        case 12:
        case 13:
        case 14:
            if (showInheritance)
            {
                u8 inh = state.getInheritance(column - 9);
                if (inh)
                {
                    return inh == 1 ? "A" : "B";
                }
            }
            return showStats ? state.getStat(column - 9) : state.getIV(column - 9);
        case 15:
            return QString::fromStdString(Translator::getHiddenPower(state.getHiddenPower()));
        case 16:
            return QString::fromStdString(Translator::getGender(state.getGender()));
        }
    }
    return QVariant();
}

QVariant EggModel6::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (role == Qt::DisplayRole && orientation == Qt::Horizontal)
    {
        return header[section];
    }
    return QVariant();
}

void EggModel6::setShowInheritance(bool flag)
{
    showInheritance = flag;
    if (rowCount() > 0)
    {
        emit dataChanged(index(0, 9), index(rowCount() - 1, 14), { Qt::DisplayRole });
    }
}

void EggModel6::setShowStats(bool flag)
{
    showStats = flag;
    if (rowCount() > 0)
    {
        emit dataChanged(index(0, 9), index(rowCount() - 1, 14), { Qt::DisplayRole });
    }
}

void EggModel6::setTarget(s64 target)
{
    this->target = target;
    if (rowCount() > 0)
    {
        emit dataChanged(index(0, 2), index(rowCount() - 1, 2), { Qt::DisplayRole });
    }
}
