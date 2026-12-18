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
 * PokeFinderPlus: new file, Gen 6 Field TinyMT window.
 */

#include "FieldTiny6.hpp"
#include "ui_FieldTiny6.h"
#include <Model/Gen6/FieldModel6.hpp>
#include <QMessageBox>
#include <QRegularExpression>
#include <QSettings>
#include <QThread>
#include <QTimeZone>
#include <QTimer>

static const QString settingPrefix = QStringLiteral("fieldTiny6");

namespace
{
    /// Milliseconds from 2000-01-01 00:00 to \p dateTime, read as wall clock (the 3DS clock has no time zone)
    u64 msSince2000(const QDateTime &dateTime)
    {
        QDateTime start(QDate(2000, 1, 1), QTime(0, 0), QTimeZone::UTC);
        return static_cast<u64>(start.msecsTo(QDateTime(dateTime.date(), dateTime.time(), QTimeZone::UTC)));
    }

    /// Usual draw window per spot: the lab after Continue (8 to 28 seen), Route 8 after a battle (stretch.c's 30-1030)
    std::pair<int, int> drawsWindow(FieldSpot6 spot)
    {
        return spot == FieldSpot6::Route8 ? std::make_pair(30, 1030) : std::make_pair(2, 60);
    }
}

FieldTiny6::FieldTiny6(QWidget *parent) : QWidget(parent), ui(new Ui::FieldTiny6)
{
    ui->setupUi(this);
    setAttribute(Qt::WA_QuitOnClose, false);

    model = new FieldTableModel6(ui->tableView);
    ui->tableView->setModel(model);

    ui->textBoxSeed->setValues(InputType::Seed32Bit);

    ui->comboBoxSpot->addItem(tr("Ambrette Lab"), static_cast<int>(FieldSpot6::AmbretteLab));
    ui->comboBoxSpot->addItem(tr("Route 8"), static_cast<int>(FieldSpot6::Route8));
    ui->comboBoxSpot->addItem(tr("Route 8 (Continue)"), static_cast<int>(FieldSpot6::Route8Continue));
    ui->comboBoxSeedFrom->addItem(tr("3DS Clock"));
    ui->comboBoxSeedFrom->addItem(tr("Seed"));
    ui->dateTimeEditStart->QDateTimeEdit::setDateTime(QDateTime(QDate::currentDate(), QTime(0, 0)));

    QSettings setting;
    setting.beginGroup(settingPrefix);
    ui->comboBoxSpot->setCurrentIndex(setting.value("spot", 0).toInt());
    ui->comboBoxSeedFrom->setCurrentIndex(setting.value("seedFrom", 0).toInt());
    for (QSpinBox *box : findChildren<QSpinBox *>())
    {
        box->setValue(setting.value(box->objectName(), box->value()).toInt());
    }
    for (QDoubleSpinBox *box : findChildren<QDoubleSpinBox *>())
    {
        box->setValue(setting.value(box->objectName(), box->value()).toDouble());
    }
    ui->textBoxSeed->setText(setting.value("seed").toString());
    ui->lineEditWalkers->setText(setting.value("walkers").toString());
    if (setting.contains("geometry"))
    {
        restoreGeometry(setting.value("geometry").toByteArray());
    }
    setting.endGroup();

    connect(ui->pushButtonSearch, &QPushButton::clicked, this, &FieldTiny6::startSearch);
    connect(ui->comboBoxSpot, &QComboBox::currentIndexChanged, this, &FieldTiny6::spotChanged);
    connect(ui->comboBoxSeedFrom, &QComboBox::currentIndexChanged, this, &FieldTiny6::inputsChanged);

    inputsChanged();
}

FieldTiny6::~FieldTiny6()
{
    if (running)
    {
        running->cancelSearch();
        delete running; // joins the threads
    }

    QSettings setting;
    setting.beginGroup(settingPrefix);
    setting.setValue("spot", ui->comboBoxSpot->currentIndex());
    setting.setValue("seedFrom", ui->comboBoxSeedFrom->currentIndex());
    for (QSpinBox *box : findChildren<QSpinBox *>())
    {
        setting.setValue(box->objectName(), box->value());
    }
    for (QDoubleSpinBox *box : findChildren<QDoubleSpinBox *>())
    {
        setting.setValue(box->objectName(), box->value());
    }
    setting.setValue("seed", ui->textBoxSeed->text());
    setting.setValue("walkers", ui->lineEditWalkers->text());
    setting.setValue("geometry", saveGeometry());
    setting.endGroup();

    delete ui;
}

std::optional<std::vector<double>> FieldTiny6::parseFrames(const QString &text)
{
    QStringList tokens = text.split(QRegularExpression("[\\s;]+"), Qt::SkipEmptyParts);
    if (tokens.size() == 1)
    {
        tokens = tokens.front().split(',', Qt::SkipEmptyParts);
    }
    std::vector<double> frames;
    for (QString token : tokens)
    {
        while (token.endsWith(','))
        {
            token.chop(1);
        }
        if (token.isEmpty())
        {
            continue;
        }
        bool ok;
        double value = token.replace(',', '.').toDouble(&ok);
        if (!ok || value < 0 || (!frames.empty() && value <= frames.back()))
        {
            return std::nullopt;
        }
        frames.push_back(value);
    }
    return frames;
}

FieldSpot6 FieldTiny6::spot() const
{
    return static_cast<FieldSpot6>(ui->comboBoxSpot->currentData().toInt());
}

std::optional<FieldInput6> FieldTiny6::input(QString &error) const
{
    FieldInput6 in;
    in.spot = spot();

    auto frames = parseFrames(ui->lineEditStretches->text());
    if (!frames || frames->size() < 2)
    {
        error = tr("Enter at least two stretches, in increasing order");
        return std::nullopt;
    }
    in.stretches = *frames;

    if (ui->comboBoxSeedFrom->currentIndex() == 0)
    {
        if (ui->spinBoxClockMin->value() > ui->spinBoxClockMax->value())
        {
            error = tr("Clock Min is above Clock Max");
            return std::nullopt;
        }
        u64 start = msSince2000(ui->dateTimeEditStart->dateTime());
        in.seedMin = start + ui->spinBoxClockMin->value();
        in.seedMax = start + ui->spinBoxClockMax->value();
    }
    else
    {
        if (ui->textBoxSeed->text().isEmpty())
        {
            error = tr("Enter the seed");
            return std::nullopt;
        }
        in.seedMin = in.seedMax = ui->textBoxSeed->getUInt();
    }

    in.drawsMin = ui->spinBoxDrawsMin->value();
    in.drawsMax = ui->spinBoxDrawsMax->value();
    in.tolerance = ui->doubleSpinBoxTolerance->value();
    in.delayMin = ui->doubleSpinBoxDelayMin->value();
    in.delayMax = ui->doubleSpinBoxDelayMax->value();
    if (in.drawsMin > in.drawsMax || in.delayMin > in.delayMax)
    {
        error = tr("Check the windows: minimum <= maximum.");
        return std::nullopt;
    }

    if (in.spot == FieldSpot6::AmbretteLab && !ui->lineEditWalkers->text().trimmed().isEmpty())
    {
        auto walkers = FieldModel6::parseWanderers(ui->lineEditWalkers->text().trimmed().toStdString());
        if (!walkers)
        {
            error = tr("Walkers: A tile direction moved wait B tile direction moved wait");
            return std::nullopt;
        }
        in.wanderers = walkers;
    }
    return in;
}

void FieldTiny6::inputsChanged()
{
    bool clock = ui->comboBoxSeedFrom->currentIndex() == 0;
    for (QWidget *widget : { static_cast<QWidget *>(ui->labelStart), static_cast<QWidget *>(ui->dateTimeEditStart),
                             static_cast<QWidget *>(ui->labelClockMin), static_cast<QWidget *>(ui->spinBoxClockMin),
                             static_cast<QWidget *>(ui->labelClockMax), static_cast<QWidget *>(ui->spinBoxClockMax) })
    {
        widget->setVisible(clock);
    }
    ui->labelSeed->setVisible(!clock);
    ui->textBoxSeed->setVisible(!clock);

    bool lab = spot() == FieldSpot6::AmbretteLab;
    ui->labelWalkers->setVisible(lab);
    ui->lineEditWalkers->setVisible(lab);
}

void FieldTiny6::spotChanged()
{
    auto delay = FieldModel6::filmDelay(spot());
    ui->doubleSpinBoxDelayMin->setValue(delay.first);
    ui->doubleSpinBoxDelayMax->setValue(delay.second);
    auto draws = drawsWindow(spot());
    ui->spinBoxDrawsMin->setValue(draws.first);
    ui->spinBoxDrawsMax->setValue(draws.second);
    inputsChanged();
}

void FieldTiny6::startSearch()
{
    if (running)
    {
        return;
    }
    QString error;
    auto in = input(error);
    if (!in)
    {
        QMessageBox msg(QMessageBox::Warning, tr("Missing information"), error);
        msg.exec();
        return;
    }

    auto *searcher = new FieldSearcher6(*in);
    QSettings setting;
    int threads = setting.value("settings/threads", QThread::idealThreadCount()).toInt();
    if (!searcher->startSearch(threads))
    {
        delete searcher;
        QMessageBox msg(QMessageBox::Warning, tr("Invalid settings"), tr("Check the windows: minimum <= maximum."));
        msg.exec();
        return;
    }

    running = searcher;
    model->clearModel();
    model->setRead(in->spot, ui->comboBoxSeedFrom->currentIndex() == 0 ? in->seedMin : 0);

    ui->pushButtonSearch->setEnabled(false);
    ui->pushButtonCancel->setEnabled(true);
    ui->progressBar->setValue(0);

    auto *timer = new QTimer(this);
    connect(ui->pushButtonCancel, &QPushButton::clicked, timer, [this, searcher] {
        searcher->cancelSearch();
        ui->pushButtonCancel->setEnabled(false);
    });
    connect(timer, &QTimer::timeout, this, [this, searcher, timer] {
        model->addItems(searcher->getResults());
        ui->progressBar->setValue(searcher->getProgress());
        if (!searcher->isSearching())
        {
            timer->stop();
            model->addItems(searcher->getResults());
            ui->tableView->resizeColumnsToContents();
            delete searcher;
            running = nullptr;
            ui->pushButtonSearch->setEnabled(true);
            ui->pushButtonCancel->setEnabled(false);
            timer->deleteLater();
        }
    });
    timer->start(100);
}
