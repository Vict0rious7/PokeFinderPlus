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

#ifndef SAVESEEDMODEL6_HPP
#define SAVESEEDMODEL6_HPP

#include <Core/Gen6/Searchers/SaveSeedSearcher6.hpp>
#include <Model/TableModel.hpp>

/**
 * @brief Centre and half-width of one search window
 */
struct SaveSeedWindow6
{
    s64 centre = 0;
    s64 half = 0; ///< 0: not ranked on this window
};

class SaveSeedModel6 final : public TableModel<SaveSeedResult6>
{
    Q_OBJECT
public:
    /**
     * @brief Construct a new SaveSeedModel6 object
     *
     * @param parent Parent object, which takes memory ownership
     */
    SaveSeedModel6(QObject *parent);

    /**
     * @brief Returns the number of columns in the model
     */
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;

    /**
     * @brief Returns data at the \p index with \p role
     */
    QVariant data(const QModelIndex &index, int role) const override;

    /**
     * @brief Returns header text at the \p section, \p orientation, and \p role
     */
    QVariant headerData(int section, Qt::Orientation orientation, int role) const override;

    /**
     * @brief Sets the windows the differences are shown from
     *
     * @param base Base seed mode: no save output, \p t is the seed window and its difference the clock
     */
    void setWindows(const SaveSeedWindow6 &n, const SaveSeedWindow6 &t, const SaveSeedWindow6 &advance, bool second, bool base = false);

    /**
     * @brief Sorts the rows, most central first (sum of the distances to each window's centre over its half-width)
     */
    void sortByCentre();

private:
    QStringList header = { tr("Seed"), tr("Save Output"), tr("Δ"), tr("Time"), tr("Δ (ms)"), tr("Advances"), tr("Δ"), tr("Advances 2") };
    QString clockHeader = tr("Clock (ms)");
    SaveSeedWindow6 n;
    SaveSeedWindow6 t;
    SaveSeedWindow6 advance;
    bool second = false;
    bool base = false;

    /**
     * @brief Columns shown, as indexes into the header
     */
    std::vector<int> columns() const;

    double score(const SaveSeedResult6 &result) const;
};

#endif // SAVESEEDMODEL6_HPP
