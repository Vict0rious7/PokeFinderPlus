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
 * PokeFinderPlus: new file, X/Y "seed after a save" results, ranked by how central they are in each window.
 */

#include "SaveSeedModel6.hpp"
#include <algorithm>
#include <cmath>

namespace
{
    QString signedNumber(s64 value)
    {
        return QString("%1%2").arg(value >= 0 ? "+" : "").arg(value);
    }
}

SaveSeedModel6::SaveSeedModel6(QObject *parent) : TableModel(parent)
{
}

int SaveSeedModel6::columnCount(const QModelIndex &parent) const
{
    return static_cast<int>(columns().size());
}

std::vector<int> SaveSeedModel6::columns() const
{
    // Base seed mode: seed, clock, advances (no save output, the time variable is the seed)
    std::vector<int> shown = base ? std::vector<int> { 0, 4, 5, 6 } : std::vector<int> { 0, 1, 2, 3, 4, 5, 6 };
    if (second)
    {
        shown.push_back(7);
    }
    return shown;
}

QVariant SaveSeedModel6::data(const QModelIndex &index, int role) const
{
    if (role == Qt::DisplayRole)
    {
        const auto &result = model[index.row()];
        switch (columns()[index.column()])
        {
        case 0:
            return QString::number(result.seed, 16).toUpper().rightJustified(8, '0');
        case 1:
            return result.n;
        case 2:
            // No centre for an untimed save
            return n.half > 0 ? signedNumber(static_cast<s64>(result.n) - n.centre) : QString("-");
        case 3:
            return result.t;
        case 4:
            // The time variable wraps at 2^32
            return signedNumber(static_cast<s32>(result.t - static_cast<u32>(t.centre)));
        case 5:
            return result.advance1;
        case 6:
            return signedNumber(static_cast<s64>(result.advance1) - advance.centre);
        case 7:
            return result.advance2;
        }
    }
    return QVariant();
}

QVariant SaveSeedModel6::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (role == Qt::DisplayRole && orientation == Qt::Horizontal)
    {
        int column = columns()[section];
        return base && column == 4 ? clockHeader : header[column];
    }
    return QVariant();
}

void SaveSeedModel6::setWindows(const SaveSeedWindow6 &n, const SaveSeedWindow6 &t, const SaveSeedWindow6 &advance, bool second, bool base)
{
    beginResetModel();
    this->base = base;
    this->n = n;
    this->t = t;
    this->advance = advance;
    this->second = second;
    endResetModel();
}

void SaveSeedModel6::sortByCentre()
{
    beginResetModel();
    std::stable_sort(model.begin(), model.end(), [this](const auto &a, const auto &b) { return score(a) < score(b); });
    endResetModel();
}

double SaveSeedModel6::score(const SaveSeedResult6 &result) const
{
    auto part = [](double distance, const SaveSeedWindow6 &window) { return window.half > 0 ? std::abs(distance) / window.half : 0.0; };
    return part(static_cast<double>(static_cast<s64>(result.n) - n.centre), n)
        + part(static_cast<s32>(result.t - static_cast<u32>(t.centre)), t)
        + part(static_cast<double>(static_cast<s64>(result.advance1) - advance.centre), advance);
}
