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
 * PokeFinderPlus: new file, results of the Gen 6 Field TinyMT read and aim.
 */

#include "FieldModel6.hpp"
#include <QDateTime>
#include <QTimeZone>
#include <cmath>

FieldTableModel6::FieldTableModel6(QObject *parent) : TableModel(parent)
{
}

int FieldTableModel6::columnCount(const QModelIndex &parent) const
{
    return static_cast<int>(columns().size());
}

std::vector<int> FieldTableModel6::columns() const
{
    std::vector<int> shown = { 0 };
    if (clockStart != 0)
    {
        shown.push_back(1);
    }
    shown.insert(shown.end(), { 2, 3 });
    shown.push_back(spot == FieldSpot6::AmbretteLab ? 5 : 4);
    shown.insert(shown.end(), { 6, 7 });
    return shown;
}

QVariant FieldTableModel6::data(const QModelIndex &index, int role) const
{
    if (role == Qt::DisplayRole)
    {
        const auto &result = model[index.row()];
        switch (columns()[index.column()])
        {
        case 0:
            return QString::number(result.seed, 16).toUpper().rightJustified(8, '0');
        case 1:
        {
            // The seed is the clock in ms since 2000 mod 2^32: back to the window's day
            u64 ms = clockStart + static_cast<u32>(result.seed - static_cast<u32>(clockStart));
            QDateTime start(QDate(2000, 1, 1), QTime(0, 0), QTimeZone::UTC);
            return start.addMSecs(static_cast<qint64>(ms)).toString("yyyy-MM-dd HH:mm:ss.zzz");
        }
        case 2:
            return result.draws;
        case 3:
            return result.look;
        case 4:
            return result.timer;
        case 5:
            return QString::fromStdString(FieldModel6::wanderersText(result.a, result.b));
        case 6:
            return QString::number(result.delay, 'f', 1);
        case 7:
            return result.next;
        }
    }
    return QVariant();
}

QVariant FieldTableModel6::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (role == Qt::DisplayRole && orientation == Qt::Horizontal)
    {
        return header[columns()[section]];
    }
    return QVariant();
}

void FieldTableModel6::setRead(FieldSpot6 spot, u64 clockStart)
{
    beginResetModel();
    this->spot = spot;
    this->clockStart = clockStart;
    endResetModel();
}

FieldAimModel6::FieldAimModel6(QObject *parent) : TableModel(parent)
{
}

int FieldAimModel6::columnCount(const QModelIndex &parent) const
{
    return 5;
}

QVariant FieldAimModel6::data(const QModelIndex &index, int role) const
{
    if (role == Qt::DisplayRole)
    {
        const auto &step = model[index.row()];
        bool aim = step.action == FieldAimStep6::Action::AimTurn || step.action == FieldAimStep6::Action::AimUp;
        switch (index.column())
        {
        case 0:
            switch (step.action)
            {
            case FieldAimStep6::Action::Step:
                return tr("Step");
            case FieldAimStep6::Action::Turn:
                return tr("Turn");
            case FieldAimStep6::Action::OpenX:
            case FieldAimStep6::Action::CloseX:
                return QString("X");
            case FieldAimStep6::Action::AimTurn:
                return tr("Aim");
            case FieldAimStep6::Action::Right:
                return tr("Right");
            case FieldAimStep6::Action::Left:
                return tr("Left");
            case FieldAimStep6::Action::Bumps:
                return tr("Bump ×%1").arg(step.count);
            case FieldAimStep6::Action::AimUp:
                return tr("Aim (Up)");
            }
            break;
        case 1:
            if (step.action == FieldAimStep6::Action::Bumps)
            {
                return QString("%1–%2").arg(std::llround(step.frame)).arg(std::llround(step.until));
            }
            return static_cast<qlonglong>(std::llround(step.frame));
        case 2:
            return aim ? QVariant(plan.advance) : QVariant("-");
        case 3:
            return aim ? pokemon : QString("-");
        case 4:
            return aim ? QString("%1%").arg(qRound(plan.rate * 100)) : QString("-");
        }
    }
    return QVariant();
}

QVariant FieldAimModel6::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (role == Qt::DisplayRole && orientation == Qt::Horizontal)
    {
        return header[section];
    }
    return QVariant();
}

void FieldAimModel6::setPlan(const FieldAimPlan6 &plan, const QString &pokemon)
{
    this->plan = plan;
    this->pokemon = pokemon;
    clearModel();
    addItems(plan.steps);
}
