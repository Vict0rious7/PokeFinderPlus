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
 * PokeFinderPlus: new file. See ToolWindows.hpp.
 */

#include "ToolWindows.hpp"
#include <PokePlusUi/Palette.hpp>
#include <PokePlusUi/Widgets.hpp>
#include <QApplication>
#include <QBoxLayout>
#include <QEvent>
#include <QGridLayout>
#include <QHash>
#include <QLabel>
#include <QPushButton>
#include <QTabWidget>

namespace
{
    // Every URL here is listed in the site's src/app-links.txt (the site build fails if one stops resolving).
    // One guide for the window, else the generation's list of guides on the PokeGuidePlus home page.
    const QHash<QString, QString> guides = {
        { "Celebi2", "crystal-vc/shiny-celebi/" },
        { "IDs2", "crystal-vc/tid/" },
        { "Eggs3", "#gen3" },
        { "IDs3", "#gen3" },
        { "Static3", "#gen3" },
        { "Wild3", "#gen3" },
        { "IDs4", "#gen4" },
        { "Static4", "#gen4" },
        { "IDs5", "#gen5" },
        { "Static5", "#gen5" },
        { "ProfileCalibrator5", "bw/calibration/" },
        { "FieldTiny6", "xyoras/field-tinymt/" }, // PokeFinderPlus
    };

    bool isPrimary(const QPushButton *button)
    {
        const QString name = button->objectName();
        return name.startsWith("pushButton") && (name.endsWith("Generate") || name.endsWith("Search"));
    }

    // The link at the window's top right: in the corner of its main tab widget, else in a row above its content.
    void addGuide(QWidget *window, const QString &url)
    {
        QLabel *guide = PokePlus::guideLink(url);
        guide->setFocusPolicy(Qt::NoFocus);
        guide->setContentsMargins(8, 0, 4, 4);

        auto *tabs = window->findChild<QTabWidget *>(QString(), Qt::FindDirectChildrenOnly);
        if (tabs && !tabs->cornerWidget(Qt::TopRightCorner))
        {
            tabs->setCornerWidget(guide, Qt::TopRightCorner);
            guide->show(); // the window is already showing: a new child stays hidden otherwise
            return;
        }

        if (auto *box = qobject_cast<QBoxLayout *>(window->layout()))
        {
            auto *row = new QHBoxLayout;
            row->addStretch();
            row->addWidget(guide);
            box->insertLayout(0, row);
        }
        else if (auto *grid = qobject_cast<QGridLayout *>(window->layout()))
        {
            // Everything moves one row down, the link takes the new top row
            struct Item
            {
                QLayoutItem *item;
                int row, column, rowSpan, columnSpan;
            };
            QList<Item> items;
            for (int i = grid->count() - 1; i >= 0; i--)
            {
                Item item;
                grid->getItemPosition(i, &item.row, &item.column, &item.rowSpan, &item.columnSpan);
                item.item = grid->takeAt(i);
                items.prepend(item);
            }
            const int rows = grid->rowCount();
            for (int r = rows; r > 0; r--)
            {
                grid->setRowStretch(r, grid->rowStretch(r - 1));
            }
            grid->setRowStretch(0, 0);
            for (const Item &item : items)
            {
                grid->addItem(item.item, item.row + 1, item.column, item.rowSpan, item.columnSpan, item.item->alignment());
            }
            grid->addWidget(guide, 0, 0, 1, std::max(1, grid->columnCount()), Qt::AlignRight);
        }
        else
        {
            delete guide;
        }
    }
}

ToolWindows::ToolWindows(QObject *parent) : QObject(parent)
{
    qApp->installEventFilter(this);
    connect(PokePlus::themeNotifier(), &PokePlus::ThemeNotifier::changed, this, &ToolWindows::restyle);
}

QString ToolWindows::guideUrl(const QString &windowClass)
{
    const QString page = guides.value(windowClass);
    return page.isEmpty() ? QString() : QStringLiteral("https://vict0rious7.github.io/pokeguideplus/") + page;
}

bool ToolWindows::eventFilter(QObject *object, QEvent *event)
{
    if (event->type() == QEvent::Show && object->isWidgetType())
    {
        auto *widget = static_cast<QWidget *>(object);
        if (widget->isWindow() && !widget->property("pokeplusDecorated").toBool())
        {
            widget->setProperty("pokeplusDecorated", true);
            decorate(widget);
        }
    }
    return false;
}

void ToolWindows::decorate(QWidget *window)
{
    bool added = false;
    for (QPushButton *button : window->findChildren<QPushButton *>())
    {
        if (isPrimary(button))
        {
            primaries.append(button);
            added = true;
        }
    }
    if (added)
    {
        restyle();
    }

    const QString url = guideUrl(window->metaObject()->className());
    if (!url.isEmpty())
    {
        addGuide(window, url);
    }
}

void ToolWindows::restyle()
{
    // PokePlus::PrimaryButton's look (radius 6, bold, onAccent on accent), for the buttons the base forms create
    const PokePlus::Palette &p = PokePlus::Palette::current();
    const QColor hover = p.isDark ? p.accent.lighter(110) : p.accent.darker(110);
    const QColor pressed = p.isDark ? p.accent.lighter(122) : p.accent.darker(122);
    const QString sheet = QStringLiteral("QPushButton { background: %1; color: %2; font-weight: bold; border: none; border-radius: 6px;"
                                         " min-height: 28px; padding: 0 14px; }"
                                         "QPushButton:hover { background: %3; }"
                                         "QPushButton:pressed { background: %4; }"
                                         "QPushButton:focus { border: 1px solid %5; }"
                                         "QPushButton:disabled { background: %6; color: %7; }")
                              .arg(PokePlus::hex(p.accent), PokePlus::hex(p.onAccent), PokePlus::hex(hover), PokePlus::hex(pressed),
                                   PokePlus::hex(p.text), PokePlus::hex(p.border), PokePlus::hex(p.muted));
    primaries.removeIf([](const QPointer<QPushButton> &button) { return button.isNull(); });
    for (QPushButton *button : primaries)
    {
        PokePlus::setSheet(button, sheet);
    }
}
