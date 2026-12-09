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
 * PokeFinderPlus: new file (see Celebi2.hpp).
 */

#include "Celebi2.hpp"
#include <Core/Gen6/XYTid.hpp>
#include <Form/Controls/TableView.hpp>
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLocalSocket>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QSpinBox>
#include <QStandardItemModel>
#include <QStandardPaths>
#include <QTimeEdit>
#include <QTimer>
#include <QVBoxLayout>
#include <fstream>

using namespace Gen2;
using json = nlohmann::json;

namespace
{
    constexpr const char *FORMAT = "celebi-night-1";
    const char *STAT_NAMES[6] = { "HP", "Atk", "Def", "SpA", "SpD", "Spe" };

    QStandardItem *cell(const QString &text, const QVariant &sort = {})
    {
        auto *i = new QStandardItem(text);
        i->setData(sort.isValid() ? sort : QVariant(text), Qt::UserRole);
        i->setEditable(false);
        return i;
    }

    TableView *makeTable(QStandardItemModel *model, const QStringList &headers)
    {
        model->setHorizontalHeaderLabels(headers);
        model->setSortRole(Qt::UserRole);
        auto *view = new TableView;
        view->setModel(model);
        view->setSortingEnabled(true);
        view->horizontalHeader()->setSortIndicator(-1, Qt::AscendingOrder);
        view->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        view->setSelectionBehavior(QAbstractItemView::SelectRows);
        view->setEditTriggers(QAbstractItemView::NoEditTriggers);
        return view;
    }

    QString hhmm(int t)
    {
        return QString("%1:%2").arg(t / 60, 2, 10, QChar('0')).arg(t % 60, 2, 10, QChar('0'));
    }

    QString langName(const QString &code)
    {
        static const std::map<QString, const char *> n {
            { "fr", "French" }, { "de", "German" }, { "it", "Italian" }, { "es", "Spanish" }, { "en", "English" }
        };
        auto it = n.find(code);
        return it == n.end() ? code.toUpper() : QObject::tr(it->second);
    }

    QString stepName(const CelebiFlow::Next &n)
    {
        switch (n.ask)
        {
        case CelebiFlow::Ask::Calibrate:
            return QObject::tr("Calibration");
        case CelebiFlow::Ask::Hunt:
            return QObject::tr("Plan %1").arg(n.plan);
        case CelebiFlow::Ask::Wait:
            return QObject::tr("Wait");
        case CelebiFlow::Ask::Resave:
            return QObject::tr("Re-save");
        case CelebiFlow::Ask::Recalibrate:
            return QObject::tr("Recalibrate");
        case CelebiFlow::Ask::NightOver:
            return QObject::tr("Night Over");
        case CelebiFlow::Ask::Done:
            return QObject::tr("Shiny");
        }
        return {};
    }

    QString noteOf(const CelebiFlow::Outcome &o)
    {
        return o.shiny      ? QObject::tr("Shiny")
            : o.leftOut     ? QObject::tr("Left Out")
            : o.accepted    ? QObject::tr("Calibrated")
            : o.recalibrate ? QObject::tr("Recalibrate")
            : o.newRound    ? QObject::tr("New Round")
                            : QString();
    }

    QString sessionDir()
    {
        QString d = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/Gen2";
        QDir().mkpath(d);
        return d;
    }
}

QString Celebi2::tablesRoot()
{
    QString env = qEnvironmentVariable("POKEFINDERPLUS_CELEBI_TABLES");
    if (!env.isEmpty())
    {
        return env;
    }
    QString app = QCoreApplication::applicationDirPath();
    for (const QString &d : { app + "/../Resources/celebi", app + "/celebi" })
    {
        if (QDir(d).exists())
        {
            return QDir(d).canonicalPath();
        }
    }
    return {};
}

Celebi2::Celebi2(QWidget *parent) : QWidget(parent)
{
    setAttribute(Qt::WA_QuitOnClose, false);
    setAttribute(Qt::WA_DeleteOnClose);
    setWindowTitle(tr("Gen 2 Celebi"));
    resize(1000, 680);

    auto *layout = new QVBoxLayout(this);
    auto *top = new QHBoxLayout;
    layout->addLayout(top);

    // ---- RNG Info: tables and the starting timer
    auto *info = new QGroupBox(tr("RNG Info"));
    auto *infoForm = new QFormLayout(info);
    language = new QComboBox;
    QString root = tablesRoot();
    for (const QString &d : QDir(root).entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name))
    {
        if (QFile::exists(root + "/" + d + "/manifest.json"))
        {
            language->addItem(langName(d), d);
        }
    }
    roamers = new QComboBox;
    roamers->addItem(tr("Raikou and Entei"), "r11");
    roamers->addItem(tr("Entei"), "r01");
    roamers->addItem(tr("Raikou"), "r10");
    roamers->addItem(tr("None"), "r00");
    timerBox = new QSpinBox;
    timerBox->setRange(500, 5000);
    timerBox->setValue(timer0);
    newNight = new QPushButton(tr("New"));
    infoForm->addRow(tr("Language"), language);
    infoForm->addRow(tr("Roaming"), roamers);
    infoForm->addRow(tr("Timer (ms)"), timerBox);
    infoForm->addRow(newNight);
    top->addWidget(info);

    // ---- Next: what to do at the in-game time shown
    auto *next = new QGroupBox(tr("Next"));
    auto *nextForm = new QFormLayout(next);
    ingame = new QTimeEdit;
    ingame->setDisplayFormat("HH:mm");
    ingame->setTimeRange(QTime(0, 0), QTime(3, 59));
    step = new QLabel;
    reset = new QLabel;
    timerLabel = new QLabel;
    send = new QPushButton(tr("Send"));
    nextForm->addRow(tr("In-Game Time"), ingame);
    nextForm->addRow(tr("Step"), step);
    nextForm->addRow(tr("Reset (s)"), reset);
    nextForm->addRow(tr("Timer (ms)"), timerLabel);
    autoSend = new QCheckBox(tr("Auto Send"));
    autoSend->setChecked(QSettings().value("celebi/autoSend", false).toBool());
    auto *sendRow = new QHBoxLayout;
    sendRow->addWidget(send);
    sendRow->addWidget(autoSend);
    nextForm->addRow(sendRow);
    top->addWidget(next);

    phaseModel = new QStandardItemModel(this);
    phaseTable = makeTable(phaseModel, { tr("Press"), tr("Phase"), tr("Frame") });
    phaseTable->setSortingEnabled(false);
    phaseTable->setMinimumWidth(260);
    top->addWidget(phaseTable, 1);

    // ---- Attempt: Celebi's stats
    auto *attempt = new QGroupBox(tr("Attempt"));
    auto *grid = new QGridLayout(attempt);
    for (int i = 0; i < 6; i++)
    {
        stats[i] = new QSpinBox;
        stats[i]->setRange(0, 999);
        stats[i]->setMinimumWidth(56);
        grid->addWidget(new QLabel(tr(STAT_NAMES[i])), 0, i);
        grid->addWidget(stats[i], 1, i);
    }
    add = new QPushButton(tr("Add"));
    confirm = new QPushButton;
    undo = new QPushButton(tr("Undo"));
    grid->addWidget(add, 2, 0, 1, 2);
    grid->addWidget(confirm, 2, 2, 1, 2);
    grid->addWidget(undo, 2, 4, 1, 2);
    grid->setRowStretch(3, 1);
    top->addWidget(attempt);

    model = new QStandardItemModel(this);
    table = makeTable(model,
                      { tr("#"), tr("Time"), tr("Step"), tr("Reset"), tr("Timer"), tr("HP"), tr("Atk"), tr("Def"), tr("SpA"), tr("SpD"),
                        tr("Spe"), tr("Note") });
    layout->addWidget(table, 1);

    clock = new QTimer(this);
    clock->setInterval(2000);
    connect(clock, &QTimer::timeout, this, &Celebi2::checkNightOver);
    clock->start();

    connect(language, &QComboBox::currentIndexChanged, this, [this] {
        lang = language->currentData().toString();
        tablesChanged();
    });
    connect(roamers, &QComboBox::currentIndexChanged, this, [this] {
        variant = roamers->currentData().toString();
        tablesChanged();
    });
    connect(timerBox, &QSpinBox::valueChanged, this, [this](int v) {
        timer0 = v;
        rebuild();
    });
    connect(newNight, &QPushButton::clicked, this, &Celebi2::startNight);
    connect(ingame, &QTimeEdit::timeChanged, this, [this] {
        if (settingTime)
        {
            return;
        }
        nightOver = false;
        refresh();
    });
    connect(send, &QPushButton::clicked, this, [this] { sendNext(false); });
    connect(autoSend, &QCheckBox::toggled, this, [this](bool on) {
        QSettings().setValue("celebi/autoSend", on);
        sentKey.clear();
        if (on)
        {
            refresh();
        }
    });
    connect(add, &QPushButton::clicked, this, &Celebi2::addAttempt);
    connect(confirm, &QPushButton::clicked, this, &Celebi2::confirmAsk);
    connect(undo, &QPushButton::clicked, this, &Celebi2::undoLast);
    for (auto *s : stats)
    {
        connect(s, &QSpinBox::editingFinished, this, [this, s] {
            if (s == stats[5] && stats[5]->hasFocus())
            {
                addAttempt();
            }
        });
    }

    if (language->count() == 0)
    {
        QMessageBox::warning(this, tr("Tables"), tr("No Celebi tables were found."));
        for (QWidget *w : std::initializer_list<QWidget *> { roamers, timerBox, newNight, ingame, send, add, confirm, undo })
        {
            w->setEnabled(false);
        }
        return;
    }

    // the last night's session, else a new one
    QDir sd(sessionDir());
    QStringList files = sd.entryList({ "celebi-night-*.json" }, QDir::Files, QDir::Name);
    if (files.isEmpty() || !load(sd.filePath(files.last())))
    {
        lang = language->currentData().toString();
        variant = roamers->currentData().toString();
        tablesChanged();
        startNight();
    }
}

void Celebi2::tablesChanged()
{
    if (lang.isEmpty() || variant.isEmpty())
    {
        return;
    }
    QString dir = tablesRoot() + "/" + lang;
    Visible v;
    v.textSpeed = TextSpeed::Fast;
    v.stereo = false;
    v.raikou = variant[1] == '1';
    v.entei = variant[2] == '1';
    try
    {
        std::ifstream mf((dir + "/manifest.json").toStdString());
        v.frame = json::parse(mf)["standard"].value("frame", 1);
    } catch (...)
    {
    }
    QApplication::setOverrideCursor(Qt::WaitCursor);
    auto [pk, err] = loadPack(dir.toStdString(), v, "");
    QApplication::restoreOverrideCursor();
    pack = pk;
    tables.reset();
    if (!pack)
    {
        QMessageBox::warning(this, tr("Tables"), QString::fromStdString(err));
    }
    else
    {
        tables = FlowTables::fromPack(*pack, v);
    }
    rebuild();
}

void Celebi2::startNight()
{
    events = json::array();
    sessionPath = sessionDir() + "/celebi-night-" + QDateTime::currentDateTime().toString("yyyyMMdd-HHmm") + ".json";
    nightOver = false;
    sentKey.clear();
    rebuild();
    save();
}

void Celebi2::rebuild()
{
    model->removeRows(0, model->rowCount());
    flow.reset();
    if (tables)
    {
        flow.emplace(tables, timer0);
        int n = 0;
        for (const auto &e : events)
        {
            std::string k = e.at("e");
            int t = e.at("t");
            QList<QStandardItem *> row;
            n++;
            if (k == "att")
            {
                auto s = e.at("s").get<std::array<int, 6>>();
                CelebiFlow::Next nx = flow->peek(t);
                CelebiFlow::Outcome o;
                try
                {
                    o = flow->add(t, s);
                } catch (const std::exception &)
                {
                    break;
                }
                row << cell(QString::number(n), n) << cell(hhmm(t), t) << cell(stepName(nx))
                    << cell(QString::number(nx.resetSecond), nx.resetSecond) << cell(QString::number(nx.timerMs), nx.timerMs);
                for (int v : s)
                {
                    row << cell(QString::number(v), v);
                }
                row << cell(noteOf(o));
            }
            else
            {
                try
                {
                    k == "ack" ? flow->acknowledge(t) : flow->resaved(t);
                } catch (const std::exception &)
                {
                    break;
                }
                row << cell(QString::number(n), n) << cell(hhmm(t), t) << cell(k == "ack" ? tr("Recalibrate") : tr("Re-save"));
                for (int i = 0; i < 9; i++)
                {
                    row << cell("");
                }
            }
            model->appendRow(row);
        }
    }
    bool started = !events.empty();
    language->setEnabled(!started);
    roamers->setEnabled(!started);
    timerBox->setEnabled(!started);
    refresh();
}

int Celebi2::tmin() const
{
    QTime t = ingame->time();
    return t.hour() * 60 + t.minute();
}

int Celebi2::lastAttemptMinute() const
{
    for (auto it = events.rbegin(); it != events.rend(); ++it)
    {
        if (it->at("e") == "att")
        {
            return it->at("t").get<int>();
        }
    }
    return -1;
}

void Celebi2::checkNightOver()
{
    if (events.empty())
    {
        return;
    }
    const json &last = events.back();
    qint64 real = last.value("real", qint64(0));
    if (real <= 0)
    {
        return;
    }
    // the last event was entered after its reset, so this is never later than the in-game clock
    int est = last.at("t").get<int>() + static_cast<int>((QDateTime::currentMSecsSinceEpoch() - real) / 60000);
    bool over = est >= FLOW_NIGHT_END;
    if (over != nightOver)
    {
        nightOver = over;
        refresh();
    }
}

std::vector<TimerRow> Celebi2::phasesFor(const CelebiFlow::Next &n) const
{
    static const json table = [] {
        QFile f(":/gen2/celebi_phases.json");
        return f.open(QIODevice::ReadOnly) ? json::parse(f.readAll().toStdString()) : json::object();
    }();
    std::string l = lang.toStdString(), v = variant.toStdString();
    if (!table.contains(l) || !table[l].contains(v))
    {
        return {};
    }
    const json &t = table[l][v];
    const json *rows = nullptr;
    if (n.ask == CelebiFlow::Ask::Calibrate)
    {
        rows = &t["cal"];
    }
    else if (n.ask == CelebiFlow::Ask::Hunt && n.setup && n.plan >= 1 && n.plan <= static_cast<int>(n.setup->plans.size()))
    {
        std::string key = "ke" + std::to_string(n.setup->kenji) + "_k" + std::to_string(n.setup->k);
        if (n.setup->clock != "02:30")
        {
            key += "_t" + n.setup->clock.substr(0, 2) + n.setup->clock.substr(3, 2);
        }
        const Hit &h = n.setup->plans[n.plan - 1];
        std::string p = std::to_string(n.plan);
        if (!t.contains(key) || !t[key].contains(p))
        {
            return {};
        }
        const json &e = t[key][p];
        if (e["d6"] != h.d6 || e["dyes"] != h.dyes || e["final"] != h.final)
        {
            return {};
        }
        rows = &e["rows"];
    }
    if (!rows)
    {
        return {};
    }
    std::vector<std::tuple<std::string, int, int>> fr;
    for (const auto &r : *rows)
    {
        fr.emplace_back(r[0].get<std::string>(), r[1].get<int>(), r[2].get<int>());
    }
    return timerRows(fr);
}

void Celebi2::refresh()
{
    phaseModel->removeRows(0, phaseModel->rowCount());
    if (!flow)
    {
        step->clear();
        reset->clear();
        timerLabel->clear();
        for (QPushButton *b : { send, add, confirm, undo })
        {
            b->setEnabled(false);
        }
        confirm->hide();
        return;
    }
    CelebiFlow::Next n = flow->peek(nightOver ? FLOW_NIGHT_END : tmin());
    bool attempt = n.ask == CelebiFlow::Ask::Calibrate || n.ask == CelebiFlow::Ask::Hunt;
    step->setText(stepName(n));
    reset->setText(attempt ? QString::number(n.resetSecond) : "-");
    timerLabel->setText(attempt ? QString::number(n.timerMs) : "-");
    auto rows = attempt ? phasesFor(n) : std::vector<TimerRow> {};
    for (const auto &r : rows)
    {
        QString press = QString::fromStdString(r.press);
        phaseModel->appendRow({ cell(press == "info" ? tr("Info Box") : press), cell(QString::number(r.phase), r.phase),
                                cell(QString::number(r.gbFrame), r.gbFrame) });
    }
    add->setEnabled(attempt);
    send->setEnabled(attempt && !rows.empty());
    undo->setEnabled(!events.empty());
    bool ask = n.ask == CelebiFlow::Ask::Resave || n.ask == CelebiFlow::Ask::Recalibrate;
    confirm->setVisible(ask);
    confirm->setEnabled(ask);
    confirm->setText(n.ask == CelebiFlow::Ask::Resave ? tr("Re-saved") : tr("OK"));
    if (attempt && !rows.empty() && autoSend->isChecked())
    {
        sendNext(true);
    }
}

void Celebi2::addAttempt()
{
    if (!flow)
    {
        return;
    }
    int t = tmin();
    CelebiFlow::Next n = flow->peek(t);
    if (n.ask != CelebiFlow::Ask::Calibrate && n.ask != CelebiFlow::Ask::Hunt)
    {
        return;
    }
    if (t <= lastAttemptMinute()) // an attempt takes more than a minute: an earlier or equal minute is the last one's
    {
        QMessageBox::warning(this, tr("In-Game Time"), tr("Set the In-Game Time to the minute you reset in."));
        ingame->setFocus();
        return;
    }
    std::array<int, 6> s;
    for (int i = 0; i < 6; i++)
    {
        s[i] = stats[i]->value();
    }
    if (impossibleStats(s))
    {
        QMessageBox::warning(this, tr("Stats"), tr("No Celebi has these stats."));
        return;
    }
    CelebiFlow::Outcome o = flow->add(t, s);
    events.push_back({ { "e", "att" }, { "t", t }, { "s", s }, { "real", QDateTime::currentMSecsSinceEpoch() } });
    QList<QStandardItem *> row;
    int k = static_cast<int>(events.size());
    row << cell(QString::number(k), k) << cell(hhmm(t), t) << cell(stepName(n)) << cell(QString::number(n.resetSecond), n.resetSecond)
        << cell(QString::number(n.timerMs), n.timerMs);
    for (int v : s)
    {
        row << cell(QString::number(v), v);
    }
    row << cell(noteOf(o));
    model->appendRow(row);
    table->scrollToBottom();
    language->setEnabled(false);
    roamers->setEnabled(false);
    timerBox->setEnabled(false);
    for (auto *b : stats)
    {
        b->setValue(0);
    }
    stats[0]->setFocus();
    stats[0]->selectAll();
    save();
    refresh(); // no "Shiny Celebi!" box: the player sees the shiny, and the stats tell only 1 shiny DV set in 8 (shinyStats)
}

void Celebi2::confirmAsk()
{
    if (!flow)
    {
        return;
    }
    int t = tmin();
    CelebiFlow::Next n = flow->peek(t);
    if (n.ask == CelebiFlow::Ask::Resave)
    {
        flow->resaved(t);
        events.push_back({ { "e", "resave" }, { "t", t }, { "real", QDateTime::currentMSecsSinceEpoch() } });
    }
    else if (n.ask == CelebiFlow::Ask::Recalibrate)
    {
        flow->acknowledge(t);
        events.push_back({ { "e", "ack" }, { "t", t }, { "real", QDateTime::currentMSecsSinceEpoch() } });
    }
    else
    {
        return;
    }
    save();
    rebuild();
}

void Celebi2::undoLast()
{
    if (events.empty())
    {
        return;
    }
    events.erase(events.size() - 1);
    save();
    rebuild();
}

void Celebi2::sendNext(bool quiet)
{
    if (!flow)
    {
        return;
    }
    CelebiFlow::Next n = flow->peek(tmin());
    auto rows = phasesFor(n);
    if (rows.empty())
    {
        return;
    }
    QStringList ph, phMs;
    for (const auto &r : rows)
    {
        ph << QString::number(r.phase);
        phMs << QString::number(std::lround(r.phase * 1000.0 / FPS));
    }
    QString name = n.ask == CelebiFlow::Ask::Calibrate ? "calibration" : QString("plan%1").arg(n.plan);
    QString line = QString("celebi plan=%1 lang=%2 calibration=%3 phases=%4").arg(name, lang).arg(n.timerMs).arg(ph.join(","));
    if (quiet && line == sentKey)
    {
        return;
    }
    if (quiet)
    {
        sentKey = line; // an automatic send is tried once per change
    }
    else
    {
        line += " show=1"; // PokeTimerPlus comes to the front
    }
    QLocalSocket socket;
    socket.connectToServer(XYTid::SOCKET_NAME);
    QByteArray reply;
    if (socket.waitForConnected(quiet ? 300 : 1000))
    {
        socket.write((line + "\n").toUtf8());
        if (socket.waitForBytesWritten(1000) && socket.waitForReadyRead(3000))
        {
            reply = socket.readLine().trimmed();
        }
        socket.disconnectFromServer();
    }
    if (reply == "OK" || quiet)
    {
        return;
    }
    QApplication::clipboard()->setText(tr("Crystal VC Celebi, %1: phases %2 frames = %3 ms; calibration %4 ms")
                                           .arg(name, ph.join(" / "), phMs.join(" / "))
                                           .arg(n.timerMs));
    QString why = reply == "BUSY" ? tr("PokeTimerPlus is running another timer.")
        : reply.isEmpty()         ? tr("PokeTimerPlus isn't open.")
                                  : tr("PokeTimerPlus refused the details.");
    QMessageBox::information(this, tr("Not Sent"), why + " " + tr("Copied to the clipboard."));
}

void Celebi2::save()
{
    if (sessionPath.isEmpty())
    {
        return;
    }
    json j = { { "format", FORMAT },
               { "lang", lang.toStdString() },
               { "variant", variant.toStdString() },
               { "timer", timer0 },
               { "events", events } };
    std::ofstream(sessionPath.toStdString()) << j.dump(1) << "\n";
}

bool Celebi2::load(const QString &path)
{
    json j;
    try
    {
        std::ifstream f(path.toStdString());
        j = json::parse(f);
    } catch (...)
    {
        return false;
    }
    if (j.value("format", "") != FORMAT)
    {
        return false;
    }
    int li = language->findData(QString::fromStdString(j.value("lang", ""))),
        ri = roamers->findData(QString::fromStdString(j.value("variant", "")));
    if (li < 0 || ri < 0)
    {
        return false;
    }
    sessionPath = path;
    events = j.value("events", json::array());
    timer0 = j.value("timer", 1516);
    for (QWidget *w : std::initializer_list<QWidget *> { language, roamers, timerBox })
    {
        w->blockSignals(true);
    }
    language->setCurrentIndex(li);
    roamers->setCurrentIndex(ri);
    timerBox->setValue(timer0);
    for (QWidget *w : std::initializer_list<QWidget *> { language, roamers, timerBox })
    {
        w->blockSignals(false);
    }
    lang = language->currentData().toString();
    variant = roamers->currentData().toString();
    if (!events.empty())
    {
        int t = events.back().at("t").get<int>();
        settingTime = true;
        ingame->setTime(QTime(t / 60, t % 60));
        settingTime = false;
    }
    tablesChanged();
    checkNightOver();
    return true;
}
