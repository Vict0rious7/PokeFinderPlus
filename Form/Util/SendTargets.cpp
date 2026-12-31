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
 * PokeFinderPlus: new file.
 */

#include "SendTargets.hpp"
#include <Core/Gen6/XYTid.hpp>
#include <Core/Util/DateTime.hpp>
#include <Core/Util/Translator.hpp>
#include <Form/Controls/TableView.hpp>
#include <QAbstractProxyModel>
#include <QAction>
#include <QCoreApplication>
#include <QItemSelectionModel>
#include <QLocalSocket>
#include <QMessageBox>
#include <set>

namespace SendTargets
{
    struct Text
    {
        Q_DECLARE_TR_FUNCTIONS(SendTargets)
    };

    static QByteArray send(const std::string &line)
    {
        QLocalSocket socket;
        // Development aid: POKETIMERPLUS_SOCKET=<name>, a test build of PokeTimerPlus instead of the app in use
        socket.connectToServer(qEnvironmentVariable("POKETIMERPLUS_SOCKET", XYTid::SOCKET_NAME));
        if (!socket.waitForConnected(1000))
        {
            return { };
        }
        socket.write(QByteArray::fromStdString(line) + "\n");
        while (socket.bytesToWrite() > 0)
        {
            if (!socket.waitForBytesWritten(3000))
            {
                return { };
            }
        }
        QByteArray reply;
        if (socket.canReadLine() || socket.waitForReadyRead(5000))
        {
            reply = socket.readLine().trimmed();
        }
        socket.disconnectFromServer();
        return reply;
    }

    static void warn(QWidget *parent, const QString &text)
    {
        QMessageBox msg(QMessageBox::Warning, Text::tr("Not Sent"), text, QMessageBox::Ok, parent);
        msg.exec();
    }

    static void sendRows(TableView *table, const std::vector<int> &rows, const std::function<ClockTargets::Target(int)> &target)
    {
        if (rows.empty())
        {
            return;
        }
        if (rows.size() > ClockTargets::MAX_ROWS)
        {
            warn(table, Text::tr("Too many results (%1 at most).").arg(ClockTargets::MAX_ROWS));
            return;
        }

        std::vector<ClockTargets::Target> targets;
        targets.reserve(rows.size());
        for (int row : rows)
        {
            targets.emplace_back(target(row));
        }

        QByteArray reply = send(ClockTargets::line(std::move(targets)));
        if (reply == "OK")
        {
            return;
        }
        warn(table,
             reply == "BUSY"       ? Text::tr("PokeTimerPlus is running another timer.")
                 : reply.isEmpty() ? Text::tr("PokeTimerPlus isn't open.")
                                   : Text::tr("PokeTimerPlus refused the targets."));
    }

    ClockTargets::Target target(const DateTime &dt, Buttons buttons, u16 timer0, u32 advance, u32 ivAdvance, const std::string &pokemon)
    {
        DateParts date = dt.getDate().getParts();
        Time time = dt.getTime();
        return { ClockTargets::timeOf(date.year, date.month, date.day, time.hour(), time.minute(), time.second()),
                 advance,
                 ivAdvance,
                 timer0,
                 Translator::getKeypresses(buttons),
                 pokemon };
    }

    void addActions(TableView *table, const QAbstractProxyModel *proxy, const std::function<ClockTargets::Target(int)> &target)
    {
        auto *selected = table->addAction(Text::tr("Send Selected to PokeTimerPlus"));
        QObject::connect(selected, &QAction::triggered, table, [=] {
            std::set<int> rows;
            for (const QModelIndex &index : table->selectionModel()->selectedIndexes())
            {
                rows.insert(proxy->mapToSource(index).row());
            }
            sendRows(table, std::vector<int>(rows.begin(), rows.end()), target);
        });

        auto *all = table->addAction(Text::tr("Send All to PokeTimerPlus"));
        QObject::connect(all, &QAction::triggered, table, [=] {
            std::vector<int> rows(proxy->sourceModel()->rowCount());
            for (size_t i = 0; i < rows.size(); i++)
            {
                rows[i] = static_cast<int>(i);
            }
            sendRows(table, rows, target);
        });
    }
}
