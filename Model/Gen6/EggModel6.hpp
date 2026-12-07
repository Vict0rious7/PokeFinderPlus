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

#ifndef EGGMODEL6_HPP
#define EGGMODEL6_HPP

#include <Core/Gen6/States/EggState6.hpp>
#include <Model/TableModel.hpp>

class EggModel6 final : public TableModel<EggState6>
{
    Q_OBJECT
public:
    /**
     * @brief Construct a new EggModel6 object
     *
     * @param parent Parent object, which takes memory ownership
     */
    EggModel6(QObject *parent);

    /**
     * @brief Returns the number of columns in the model
     *
     * @param parent Unused parent index
     *
     * @return Number of columns
     */
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;

    /**
     * @brief Returns data at the \p index with \p role
     *
     * @param index Row/column index
     * @param role Model data role
     *
     * @return Data at index
     */
    QVariant data(const QModelIndex &index, int role) const override;

    /**
     * @brief Returns header text at the \p section, \p orientation, and \p role
     *
     * @param section Column index
     * @param orientation Header position
     * @param role Model data role
     *
     * @return Header text at column
     */
    QVariant headerData(int section, Qt::Orientation orientation, int role) const override;

public slots:
    /**
     * @brief Sets flag that controls whether the model display inheritance or stats/IVs
     */
    void setShowInheritance(bool flag);

    /**
     * @brief Shows stats instead of IVs
     */
    void setShowStats(bool flag);

    /**
     * @brief Target advance for the Shift column (advance - target); -1 hides it
     */
    void setTarget(s64 target);

private:
    QStringList header
        = { tr("Advances"), tr("Time"), tr("Shift"), tr("Egg Seed"), tr("EC"),  tr("PID"), tr("Shiny"),        tr("Nature"), tr("Ability"),
            tr("HP"),       tr("Atk"),  tr("Def"),   tr("SpA"),      tr("SpD"), tr("Spe"), tr("Hidden Power"), tr("Gender") };
    bool showInheritance;
    bool showStats;
    s64 target = -1;
};

#endif // EGGMODEL6_HPP
