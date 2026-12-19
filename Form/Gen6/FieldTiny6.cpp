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
#include <Core/Enum/Game.hpp>
#include <Core/Gen6/Encounters6.hpp>
#include <Core/Gen6/Profile6.hpp>
#include <Core/Gen6/StretchTaps.hpp>
#include <Core/Gen6/WildArea6.hpp>
#include <Core/Gen6/XYTid.hpp>
#include <Core/Util/Translator.hpp>
#include <Form/Gen6/Profile/ProfileDisplay6.hpp>
#include <Model/Gen6/FieldModel6.hpp>
#include <QCursor>
#include <QGuiApplication>
#include <QLocalSocket>
#include <QMessageBox>
#include <QRegularExpression>
#include <QSettings>
#include <QThread>
#include <QTimeZone>
#include <QTimer>
#include <algorithm>
#include <cmath>
#include <iterator>

static const QString settingPrefix = QStringLiteral("fieldTiny6");

namespace
{
    /// Milliseconds from 2000-01-01 00:00 to \p dateTime, read as wall clock (the 3DS clock has no time zone)
    u64 msSince2000(const QDateTime &dateTime)
    {
        QDateTime start(QDate(2000, 1, 1), QTime(0, 0), QTimeZone::UTC);
        return static_cast<u64>(start.msecsTo(QDateTime(dateTime.date(), dateTime.time(), QTimeZone::UTC)));
    }

    /// Usual draw window per spot: the lab after Continue (8 to 28 seen), Route 8 after a battle or a read (the 2DS film's reads of one
    /// boot sat at 967 to 2095; 3 to 4 stretches single one out of 6000)
    std::pair<int, int> drawsWindow(FieldSpot6 spot)
    {
        return spot == FieldSpot6::AmbretteLab ? std::make_pair(2, 60) : std::make_pair(30, 6000);
    }
}

FieldTiny6::FieldTiny6(QWidget *parent) : QWidget(parent), ui(new Ui::FieldTiny6)
{
    ui->setupUi(this);
    setAttribute(Qt::WA_QuitOnClose, false);

    ui->profileDisplay->setup(settingPrefix, Game::Gen6);

    model = new FieldTableModel6(ui->tableView);
    ui->tableView->setModel(model);
    aimModel = new FieldAimModel6(ui->tableViewAim);
    ui->tableViewAim->setModel(aimModel);

    ui->textBoxSeed->setValues(InputType::Seed32Bit);
    ui->textBoxAimTiny->setValues(InputType::Seed32Bit);
    ui->textBoxAimSeed->setValues(InputType::Seed32Bit);
    ui->comboBoxAimSpot->addItem(tr("Route 8, First Grass"), false); // no 16-frame timer
    ui->comboBoxAimSpot->addItem(tr("Route 8, Ledge"), true);
    ui->comboBoxAimAfter->addItem(tr("Battle"), FieldModel6::armFrame(FieldSpot6::Route8));
    ui->comboBoxAimAfter->addItem(tr("Read"), FieldModel6::armFrame(FieldSpot6::Route8Read));
    ui->comboBoxAimAfter->addItem(tr("Moves"), 0); // first grass: the read came after free moves

    ui->comboBoxSpot->addItem(tr("Ambrette Lab"), static_cast<int>(FieldSpot6::AmbretteLab));
    ui->comboBoxSpot->addItem(tr("Route 8, First Grass"), static_cast<int>(FieldSpot6::Route8First));
    ui->comboBoxSpot->addItem(tr("Route 8, First Grass (After a Read)"), static_cast<int>(FieldSpot6::Route8FirstRead));
    ui->comboBoxSpot->addItem(tr("Route 8, First Grass (After Moves)"), static_cast<int>(FieldSpot6::Route8FirstFree));
    ui->comboBoxSpot->addItem(tr("Route 8, Ledge"), static_cast<int>(FieldSpot6::Route8));
    ui->comboBoxSpot->addItem(tr("Route 8, Ledge (After a Read)"), static_cast<int>(FieldSpot6::Route8Read));
    ui->comboBoxSeedFrom->addItem(tr("3DS Clock"));
    ui->comboBoxSeedFrom->addItem(tr("Seed"));
    ui->dateTimeEditStart->QDateTimeEdit::setDateTime(QDateTime(QDate::currentDate(), QTime(0, 0)));

    QSettings setting;
    setting.beginGroup(settingPrefix);
    ui->comboBoxSpot->setCurrentIndex(setting.value("spot", 0).toInt());
    ui->comboBoxSeedFrom->setCurrentIndex(setting.value("seedFrom", 0).toInt());
    ui->comboBoxAimAfter->setCurrentIndex(setting.value("aimAfter", 0).toInt());
    ui->comboBoxAimSpot->setCurrentIndex(setting.value("aimSpot", 0).toInt());
    for (QSpinBox *box : findChildren<QSpinBox *>())
    {
        box->setValue(setting.value(box->objectName(), box->value()).toInt());
    }
    for (QDoubleSpinBox *box : findChildren<QDoubleSpinBox *>())
    {
        box->setValue(setting.value(box->objectName(), box->value()).toDouble());
    }
    ui->textBoxSeed->setText(setting.value("seed").toString());
    ui->textBoxAimTiny->setText(setting.value("aimTiny").toString());
    ui->textBoxAimSeed->setText(setting.value("aimSeed").toString());
    ui->lineEditWalkers->setText(setting.value("walkers").toString());
    if (setting.contains("geometry"))
    {
        restoreGeometry(setting.value("geometry").toByteArray());
    }
    setting.endGroup();

    connect(ui->profileDisplay, &ProfileDisplay6::profileChanged, this, &FieldTiny6::profileChanged);
    connect(ui->profileDisplay, &ProfileDisplay6::profilesChanged, this, &FieldTiny6::profilesChanged);
    connect(ui->pushButtonGenerate, &QPushButton::clicked, this, &FieldTiny6::generate);
    connect(ui->pushButtonTaps, &QPushButton::clicked, this, &FieldTiny6::getTaps);
    connect(ui->pushButtonAimSend, &QPushButton::clicked, this, &FieldTiny6::sendPlan);
    connect(ui->pushButtonAimCalibrate, &QPushButton::clicked, this, &FieldTiny6::calibrate);
    connect(ui->tableView, &QTableView::doubleClicked, this, &FieldTiny6::useRead);
    connect(ui->pushButtonSearch, &QPushButton::clicked, this, &FieldTiny6::startSearch);
    connect(ui->comboBoxSpot, &QComboBox::currentIndexChanged, this, &FieldTiny6::spotChanged);
    connect(ui->comboBoxSeedFrom, &QComboBox::currentIndexChanged, this, &FieldTiny6::inputsChanged);

    updateProfiles();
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
    setting.setValue("aimAfter", ui->comboBoxAimAfter->currentIndex());
    setting.setValue("aimSpot", ui->comboBoxAimSpot->currentIndex());
    for (QSpinBox *box : findChildren<QSpinBox *>())
    {
        setting.setValue(box->objectName(), box->value());
    }
    for (QDoubleSpinBox *box : findChildren<QDoubleSpinBox *>())
    {
        setting.setValue(box->objectName(), box->value());
    }
    setting.setValue("seed", ui->textBoxSeed->text());
    setting.setValue("aimTiny", ui->textBoxAimTiny->text());
    setting.setValue("aimSeed", ui->textBoxAimSeed->text());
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

void FieldTiny6::updateProfiles()
{
    ui->profileDisplay->updateProfiles();
}

void FieldTiny6::profileChanged(const Profile6 &profile)
{
    currentProfile = &profile;

    // The spot's Pokemon, one entry per species with its slots
    QString previous = ui->comboBoxAimPokemon->currentText();
    ui->comboBoxAimPokemon->clear();
    Game version = (profile.getVersion() & Game::XY) != Game::None ? profile.getVersion() : Game::X;
    for (const WildArea6 *area : Encounters6::getWildAreas(version, WildType6::Grass))
    {
        if (std::string(area->location) != "Route 8")
        {
            continue;
        }
        std::vector<u16> species;
        for (u8 slot = 0; slot < area->count; slot++)
        {
            if (std::find(species.begin(), species.end(), area->pokemon[slot].specie) == species.end())
            {
                species.push_back(area->pokemon[slot].specie);
            }
        }
        for (u16 specie : species)
        {
            QVariantList slotList;
            for (u8 slot = 0; slot < area->count; slot++)
            {
                if (area->pokemon[slot].specie == specie)
                {
                    slotList.append(slot);
                }
            }
            ui->comboBoxAimPokemon->addItem(QString::fromStdString(Translator::getSpecie(specie)), slotList);
        }
        break;
    }
    ui->comboBoxAimCaught->clear();
    ui->comboBoxAimCaught->addItem(tr("No Battle"), -1);
    ui->comboBoxAimCaught->addItem(tr("Horde"), -2);
    for (int i = 0; i < ui->comboBoxAimPokemon->count(); i++)
    {
        ui->comboBoxAimCaught->addItem(ui->comboBoxAimPokemon->itemText(i), ui->comboBoxAimPokemon->itemData(i));
    }
    int index = ui->comboBoxAimPokemon->findText(previous);
    ui->comboBoxAimPokemon->setCurrentIndex(std::max(index, 0));
}

void FieldTiny6::useRead(const QModelIndex &index)
{
    if (!index.isValid() || spot() == FieldSpot6::AmbretteLab)
    {
        return;
    }
    ui->comboBoxAimAfter->setCurrentIndex(spot() == FieldSpot6::Route8FirstFree ? 2 : FieldModel6::afterRead(spot()) ? 1 : 0);
    ui->comboBoxAimSpot->setCurrentIndex(FieldModel6::hasTimer(spot()) ? 1 : 0);
    const FieldResult6 &read = model->getItem(index.row());
    ui->textBoxAimTiny->setText(QString::number(read.seed, 16).toUpper());
    ui->spinBoxAimDraws->setValue(static_cast<int>(read.draws));
    ui->spinBoxAimTimer->setValue(read.timer);
    ui->spinBoxAimNpc->setValue(read.look);
    ui->doubleSpinBoxAimDelay->setValue(read.delay);
    if (spot() == FieldSpot6::Route8FirstFree)
    {
        ui->spinBoxAimImage->setValue(0); // after moves the read's frames carry their own origin (the delay)
    }
    ui->tabWidget->setCurrentWidget(ui->tabGenerator);
}

void FieldTiny6::generate()
{
    if (currentProfile == nullptr || (currentProfile->getVersion() & Game::XY) == Game::None)
    {
        QMessageBox msg(QMessageBox::Warning, tr("X/Y only"), tr("Select an X or Y profile."));
        msg.exec();
        return;
    }
    if (ui->textBoxAimTiny->text().isEmpty() || ui->textBoxAimSeed->text().isEmpty() || ui->comboBoxAimPokemon->count() == 0)
    {
        QMessageBox msg(QMessageBox::Warning, tr("Missing information"), tr("Please insert missing information"));
        msg.exec();
        return;
    }

    FieldAimInput6 input;
    input.tinySeed = ui->textBoxAimTiny->getUInt();
    input.draws = static_cast<u32>(ui->spinBoxAimDraws->value());
    input.arm = ui->comboBoxAimAfter->currentData().toInt();
    input.timer = ui->comboBoxAimSpot->currentData().toBool();
    input.afterMoves = !input.timer && input.arm == 0;
    input.visibleLag = ui->doubleSpinBoxAimTapLag->value();
    input.image = ui->spinBoxAimImage->value();
    input.delay = ui->doubleSpinBoxAimDelay->value();
    input.now = ui->spinBoxAimNow->value();
    input.mtSeed = ui->textBoxAimSeed->getUInt();
    input.offset = ui->spinBoxAimOffset->value();
    input.frames = static_cast<u32>(ui->spinBoxAimFrames->value());
    input.settings.tsv = currentProfile->getTSV();
    input.settings.trv = currentProfile->getTRV();
    input.settings.pidRolls = Wild6Model::pidRolls(WildType6::Grass, currentProfile->getShinyCharm(), 0);
    for (const QVariant &slot : ui->comboBoxAimPokemon->currentData().toList())
    {
        input.targetSlots.push_back(static_cast<u8>(slot.toInt()));
    }

    // Every timer variant the read left for this seed and draw count, else the one typed in
    for (int row = 0; row < model->rowCount(); row++)
    {
        const FieldResult6 &read = model->getItem(row);
        if (read.seed == input.tinySeed && read.draws == input.draws && (read.timer != 0) == input.timer)
        {
            input.variants.push_back({ read.timer, read.look });
        }
    }
    if (input.variants.empty())
    {
        input.variants.push_back({ static_cast<u8>(ui->spinBoxAimTimer->value()), static_cast<s16>(ui->spinBoxAimNpc->value()) });
    }

    QGuiApplication::setOverrideCursor(Qt::WaitCursor);
    auto plan = FieldAim6::plan(input);
    QGuiApplication::restoreOverrideCursor();
    if (!plan)
    {
        aimModel->clearModel();
        QMessageBox msg(QMessageBox::Warning, tr("No plan"), tr("No shiny frame fits within Max Frames"));
        msg.exec();
        return;
    }
    aimModel->setPlan(*plan, ui->comboBoxAimPokemon->currentText());
    ui->tableViewAim->resizeColumnsToContents();
    lastInput = input;
    lastPlan = *plan;
}

QByteArray FieldTiny6::askTimer(const QByteArray &line)
{
    QLocalSocket socket;
    socket.connectToServer(XYTid::SOCKET_NAME);
    QByteArray reply;
    if (socket.waitForConnected(1000))
    {
        socket.write(line + "\n");
        if (socket.waitForBytesWritten(1000) && socket.waitForReadyRead(3000))
        {
            reply = socket.readLine().trimmed();
        }
        socket.disconnectFromServer();
    }
    return reply;
}

void FieldTiny6::getTaps()
{
    QByteArray reply = askTimer("taps");
    auto taps = StretchTaps::parseTaps(reply.toStdString());
    if (!taps)
    {
        QMessageBox msg(QMessageBox::Warning, tr("No Taps"),
                        reply.isEmpty() ? tr("PokeTimerPlus isn't open.") : tr("PokeTimerPlus has no taps."));
        msg.exec();
        return;
    }
    // After moves every tap is a stretch; else the first tap is the map image and the stretches count from it
    std::vector<double> frames = taps->frames;
    const bool free = spot() == FieldSpot6::Route8FirstFree;
    // The plan starts a few seconds from now on PokeTimerPlus's clock (time to plan and send)
    ui->spinBoxAimNow->setValue(static_cast<int>(std::lround(taps->now)) + 300);
    if (!free && !frames.empty())
    {
        const double image = frames.front();
        ui->spinBoxAimImage->setValue(static_cast<int>(std::lround(image)));
        frames.erase(frames.begin());
        for (double &f : frames)
        {
            f -= image;
        }
    }
    QStringList list;
    for (double f : frames)
    {
        list.append(QString::number(f, 'f', 1));
    }
    ui->lineEditStretches->setText(list.join(" "));
    if (!taps->start.empty())
    {
        QTime time = QTime::fromString(QString::fromStdString(taps->start), "HH:mm:ss.zzz");
        if (time.isValid())
        {
            ui->dateTimeEditStart->setTime(time);
        }
    }
    // Hand taps scatter more than a film's onsets, and the map image tap has its own lag
    ui->doubleSpinBoxTolerance->setValue(std::max(ui->doubleSpinBoxTolerance->value(), 7.0));
    if (!free)
    {
        ui->doubleSpinBoxDelayMin->setValue(-10);
        ui->doubleSpinBoxDelayMax->setValue(40);
    }
}

void FieldTiny6::sendPlan()
{
    if (!lastPlan)
    {
        return;
    }
    std::vector<double> frames;
    for (const auto &step : lastPlan->steps)
    {
        frames.push_back(step.frame);
        if (step.action == FieldAimStep6::Action::Bumps)
        {
            frames.push_back(step.until);
        }
    }
    QByteArray reply = askTimer(QByteArray::fromStdString(StretchTaps::targetsLine(frames)));
    if (reply == "OK")
    {
        return;
    }
    QMessageBox msg(QMessageBox::Warning, tr("Not Sent"),
                    reply == "BUSY"       ? tr("Start a continuous 3DS timer in PokeTimerPlus first.")
                        : reply.isEmpty() ? tr("PokeTimerPlus isn't open.")
                                          : tr("PokeTimerPlus refused the targets."));
    msg.exec();
}

void FieldTiny6::calibrate()
{
    if (!lastInput || !lastPlan || lastInput->timer)
    {
        return;
    }
    FieldOutcome6 got;
    const QVariant data = ui->comboBoxAimCaught->currentData();
    if (data.typeId() == QMetaType::Int && data.toInt() == -1)
    {
        got.kind = FieldOutcome6::Kind::NoBattle;
    }
    else if (data.typeId() == QMetaType::Int && data.toInt() == -2)
    {
        got.kind = FieldOutcome6::Kind::Horde;
    }
    else
    {
        got.kind = FieldOutcome6::Kind::Single;
        for (const QVariant &slot : data.toList())
        {
            got.slotList.push_back(static_cast<u8>(slot.toInt()));
        }
    }
    auto lags = FieldAim6::consistentLags(*lastInput, *lastPlan, got, 0, 60);
    std::set<int> fits(lags.begin(), lags.end());
    if (aimsCalibrated > 0)
    {
        std::set<int> both;
        std::set_intersection(lagsKept.begin(), lagsKept.end(), fits.begin(), fits.end(), std::inserter(both, both.begin()));
        fits = both;
    }
    if (fits.empty())
    {
        lagsKept.clear();
        aimsCalibrated = 0;
        QMessageBox msg(QMessageBox::Warning, tr("No Tap Lag"), tr("No tap lag explains every aim: start again from this one."));
        msg.exec();
        return;
    }
    lagsKept = fits;
    aimsCalibrated++;
    lastPlan.reset(); // one calibration per aim
    const int low = *lagsKept.begin();
    const int high = *lagsKept.rbegin();
    ui->doubleSpinBoxAimTapLag->setValue((low + high) / 2.0);
    QMessageBox msg(QMessageBox::Information, tr("Tap Lag"), tr("%1 to %2 frames (%3 aims)").arg(low).arg(high).arg(aimsCalibrated));
    msg.exec();
}
