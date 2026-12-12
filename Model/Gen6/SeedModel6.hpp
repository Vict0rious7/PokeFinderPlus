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

#ifndef SEEDMODEL6_HPP
#define SEEDMODEL6_HPP

#include <Core/Gen6/Searchers/SeedSearcher6.hpp>
#include <Model/TableModel.hpp>
#include <QSortFilterProxyModel>
#include <optional>

class StaticTemplate6;

/**
 * @brief Initial seeds found from IVs, with the traits of each Pokemon. Quick search rows also show the boot time since the base
 * seed (1 seed = 1 ms).
 *
 * Qt::UserRole gives the sort key of a cell: numbers for seeds, frames, gaps and times, the shown text otherwise.
 */
class SeedModel6 final : public TableModel<SeedResult6>
{
    Q_OBJECT
public:
    SeedModel6(QObject *parent);

    int columnCount(const QModelIndex &parent = QModelIndex()) const override;

    QVariant data(const QModelIndex &index, int role) const override;

    QVariant headerData(int section, Qt::Orientation orientation, int role) const override;

    /**
     * @brief Quick search: one Pokemon and the time since \p base; full search: two Pokemon. \p pokemon names the abilities.
     */
    void setSearch(bool quick, u32 base, const StaticTemplate6 *pokemon);

    /// Milliseconds of boot time between the base seed and \p seed (quick search)
    u32 timeSinceBase(u32 seed) const
    {
        return seed - base;
    }

    bool isQuick() const
    {
        return quick;
    }

private:
    const StaticTemplate6 *pokemon = nullptr;
    u32 base = 0;
    bool quick = false;
};

/**
 * @brief Sorts SeedModel6 by value and keeps the rows whose traits (and quick search time) fit the filters
 */
class SeedProxyModel6 final : public QSortFilterProxyModel
{
    Q_OBJECT
public:
    SeedProxyModel6(QObject *parent, SeedModel6 *model);

    /**
     * @brief Sets the filters and filters the rows again
     *
     * @param traits Traits of Pokemon 1 and 2 (255 = any)
     * @param time Inclusive range of milliseconds since the base seed (quick search), or none
     */
    void setFilters(const std::array<SeedTraits6, 2> &traits, std::optional<std::pair<u32, u32>> time);

protected:
    bool filterAcceptsRow(int row, const QModelIndex &parent) const override;

private:
    SeedModel6 *model;
    std::array<SeedTraits6, 2> traits { };
    std::optional<std::pair<u32, u32>> time;
};

#endif // SEEDMODEL6_HPP
