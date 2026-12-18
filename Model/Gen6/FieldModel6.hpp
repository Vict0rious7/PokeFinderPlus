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

#ifndef FIELDMODEL6_HPP
#define FIELDMODEL6_HPP

#include <Core/Gen6/Generators/FieldAim6.hpp>
#include <Core/Gen6/Searchers/FieldSearcher6.hpp>
#include <Model/TableModel.hpp>

class FieldTableModel6 final : public TableModel<FieldResult6>
{
    Q_OBJECT
public:
    /**
     * @brief Construct a new FieldTableModel6 object
     *
     * @param parent Parent object, which takes memory ownership
     */
    FieldTableModel6(QObject *parent);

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
     * @brief Sets what the columns show
     *
     * @param spot Spot of the read: the lab shows the walkers, Route 8 the timer
     * @param clockStart First seed of the window when it came from the 3DS clock (ms since 2000), 0 otherwise
     */
    void setRead(FieldSpot6 spot, u64 clockStart);

private:
    QStringList header = { tr("Seed"), tr("Clock"), tr("Draws"), tr("Look"), tr("Timer"), tr("Walkers"), tr("Delay"), tr("Next") };
    FieldSpot6 spot = FieldSpot6::AmbretteLab;
    u64 clockStart = 0;

    /**
     * @brief Columns shown, as indexes into the header
     */
    std::vector<int> columns() const;
};

class FieldAimModel6 final : public TableModel<FieldAimStep6>
{
    Q_OBJECT
public:
    /**
     * @brief Construct a new FieldAimModel6 object
     *
     * @param parent Parent object, which takes memory ownership
     */
    FieldAimModel6(QObject *parent);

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
     * @brief Shows a plan; \p pokemon is the name of its slot's species
     */
    void setPlan(const FieldAimPlan6 &plan, const QString &pokemon);

private:
    QStringList header = { tr("Action"), tr("Frame"), tr("Advances"), tr("Pokémon"), tr("Rate") };
    FieldAimPlan6 plan;
    QString pokemon;
};

#endif // FIELDMODEL6_HPP
