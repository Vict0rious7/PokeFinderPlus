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
 * PokeFinderPlus: new file. See Celebi2.hpp. The flow and texts follow the prototype's CLI (celebi_tool.py v0.6).
 */

#include "Celebi2.hpp"
#include <Core/Gen2/VcInputs.hpp>
#include <Core/Gen6/XYTid.hpp>
#include <Form/Controls/TableView.hpp>
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QCloseEvent>
#include <QComboBox>
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QLocalSocket>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QRegularExpression>
#include <QSpinBox>
#include <QStandardItemModel>
#include <QStandardPaths>
#include <QTabWidget>
#include <QThread>
#include <QTimer>
#include <QVBoxLayout>
#include <cmath>
#include <fstream>

using json = nlohmann::json;
using namespace Gen2;

namespace
{
    constexpr const char *STAT_NAMES[6] = { "HP", "Atk", "Def", "SpA", "SpD", "Spe" };
    constexpr int FILE_VERSION = 1;

    Bytes readAll(const QString &path, bool *ok)
    {
        QFile f(path);
        *ok = f.open(QIODevice::ReadOnly);
        if (!*ok)
        {
            return {};
        }
        QByteArray b = f.readAll();
        return Bytes(b.begin(), b.end());
    }

    QString signedMs(int ms)
    {
        return (ms >= 0 ? "+" : "") + QString::number(ms) + " ms";
    }

    QString statsText(const std::array<int, 6> &s)
    {
        QStringList l;
        for (int v : s)
        {
            l << QString::number(v);
        }
        return l.join(" / ");
    }

    QString dvText(std::uint16_t dv)
    {
        return QString::fromStdString(dvHex(dv));
    }

    QString setText(const std::vector<int> &v)
    {
        return QString::number(v.size()) + "/60";
    }

    QStandardItem *cell(const QString &text, const QVariant &sort = {})
    {
        auto *i = new QStandardItem(text);
        i->setData(sort.isValid() ? sort : QVariant(text), Qt::UserRole);
        i->setEditable(false);
        return i;
    }

    /// A results table as Form/Gen2/IDs2.cpp: short headers, sortable by clicking a header.
    TableView *table(QStandardItemModel *model, const QStringList &headers)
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

    /// Rows refilled: sorted again by the header's column; each row's first cell keeps its attempt index (Qt::UserRole + 1).
    void resort(TableView *view, QStandardItemModel *model)
    {
        auto *h = view->horizontalHeader();
        if (h->sortIndicatorSection() >= 0)
        {
            model->sort(h->sortIndicatorSection(), h->sortIndicatorOrder());
        }
    }

    std::vector<int> selectedAttempts(TableView *view, QStandardItemModel *model)
    {
        std::vector<int> r;
        for (const auto &i : view->selectionModel()->selectedRows())
        {
            r.push_back(model->item(i.row(), 0)->data(Qt::UserRole + 1).toInt());
        }
        std::sort(r.rbegin(), r.rend());
        return r;
    }

    void fillPhases(QStandardItemModel *m, const std::vector<TimerRow> &rows)
    {
        m->removeRows(0, m->rowCount());
        for (int i = 0; i < static_cast<int>(rows.size()); i++)
        {
            const auto &r = rows[i];
            QString press = QString::fromStdString(r.press);
            if (press == "info")
            {
                press = QObject::tr("Info box A");
            }
            QList<QStandardItem *> row
                = { cell(press, i), cell(QString::number(r.phase), r.phase), cell(QString::number(r.gbFrame), r.gbFrame) };
            m->appendRow(row);
        }
    }

    QSpinBox *statBox()
    {
        auto *s = new QSpinBox;
        s->setRange(0, 999);
        s->setMinimumWidth(60);
        return s;
    }

    /// The six stat boxes (labels above) of an attempt, as one row of the RNG Info grid.
    void statRow(QGridLayout *g, int row, QSpinBox *boxes[6])
    {
        for (int i = 0; i < 6; i++)
        {
            g->addWidget(new QLabel(STAT_NAMES[i]), row, i);
            boxes[i] = statBox();
            g->addWidget(boxes[i], row + 1, i);
        }
    }

    void evenColumns(QGridLayout *g)
    {
        for (int i = 0; i < 6; i++)
        {
            g->setColumnStretch(i, 1);
        }
    }

    QLabel *resultLine()
    {
        auto *l = new QLabel;
        l->setWordWrap(true);
        l->setTextInteractionFlags(Qt::TextSelectableByMouse);
        return l;
    }

    QString signedInt(int v)
    {
        return (v >= 0 ? "+" : "") + QString::number(v);
    }

    /// After two re-saves (the core's RESAVE_HINT, in plain words).
    QString resaveHint()
    {
        return QObject::tr("Two re-saves without the shiny: if you tend to be late or early on one press (often YES, right after "
                           "the 6th prompt), practise it in PokeTimerPlus. The tool can't see a steady delay on one press.");
    }
}

Celebi2::Celebi2(QWidget *parent) :
    QWidget(parent), progressDone(std::make_shared<std::atomic<int>>(0)), progressTotal(std::make_shared<std::atomic<int>>(0))
{
    setAttribute(Qt::WA_QuitOnClose, false);
    setAttribute(Qt::WA_DeleteOnClose);
    setWindowTitle(tr("Gen 2 Celebi"));
    resize(1100, 720);

    auto *layout = new QVBoxLayout(this);
    // as Form/Gen2/IDs2.cpp: the game and its language on top; the session file next to it
    auto *top = new QHBoxLayout;
    languageBox = new QComboBox;
    languageBox->addItem(tr("Choose…"), QString());
    for (const char *code : { "fr", "de", "it", "es", "en" })
    {
        languageBox->addItem(QString::fromStdString(languageName(code)), QString::fromLatin1(code));
    }
    connect(languageBox, &QComboBox::currentIndexChanged, this, [this] {
        chosenLang = languageBox->currentData().toString();
        refresh();
    });
    auto *openB = new QPushButton(tr("Open…"));
    auto *newB = new QPushButton(tr("New…"));
    auto *exportB = new QPushButton(tr("Export…"));
    connect(openB, &QPushButton::clicked, this, &Celebi2::openSession);
    connect(newB, &QPushButton::clicked, this, &Celebi2::newSession);
    connect(exportB, &QPushButton::clicked, this, &Celebi2::exportSession);
    top->addWidget(new QLabel(tr("Crystal (3DS VC)")));
    top->addWidget(languageBox);
    top->addStretch();
    top->addWidget(new QLabel(tr("Session")));
    top->addWidget(openB);
    top->addWidget(newB);
    top->addWidget(exportB);
    layout->addLayout(top);

    tabs = new QTabWidget;
    tabs->addTab(generatorTab(), tr("Generator"));
    tabs->addTab(searcherTab(), tr("Searcher"));
    layout->addWidget(tabs, 1);

    auto *bar = new QHBoxLayout;
    progress = new QProgressBar;
    progress->setVisible(false);
    cancel = new QPushButton(tr("Cancel"));
    cancel->setVisible(false);
    connect(cancel, &QPushButton::clicked, this, [this] {
        if (cancelFlag)
        {
            cancelFlag->store(true); // stops after the jobs in progress; finished work is kept
            progress->setFormat(tr("Stopping…"));
        }
    });
    bar->addWidget(progress, 1);
    bar->addWidget(cancel);
    layout->addLayout(bar);

    auto *timer = new QTimer(this);
    auto *clock = new QElapsedTimer;
    connect(timer, &QTimer::timeout, this, [this, clock] {
        if (!worker)
        {
            clock->invalidate();
            return;
        }
        if (!clock->isValid())
        {
            clock->start();
        }
        int d = progressDone->load(), t = progressTotal->load();
        progress->setMaximum(std::max(1, t));
        progress->setValue(d);
        QString eta;
        static int d0 = 0;
        if (d == 0 || clock->elapsed() < 1000)
        {
            d0 = d;
        }
        else if (d > d0 && t > d)
        {
            double rate = (d - d0) / (clock->elapsed() / 1000.0);
            int left = static_cast<int>((t - d) / std::max(rate, 1e-6));
            eta = tr(" (%1 min)").arg(std::max(1, (left + 59) / 60));
        }
        if (!cancelFlag || !cancelFlag->load())
        {
            progress->setFormat(tr("%1: %v / %m%2").arg(workName, eta));
        }
    });
    timer->start(500);

    QDir().mkpath(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/Gen2");
    QString last = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/Gen2/celebi-session.json";
    if (QFileInfo::exists(last))
    {
        load(last);
    }
    else
    {
        sessionPath = last;
    }
    refresh();
}

Celebi2::~Celebi2()
{
    if (worker)
    {
        cancelFlag->store(true);
        worker->wait();
    }
}

void Celebi2::closeEvent(QCloseEvent *event)
{
    if (worker)
    {
        cancelFlag->store(true);
        worker->wait();
    }
    save();
    event->accept();
}

// ====================================================================== tabs

QWidget *Celebi2::generatorTab()
{
    auto *w = new QWidget;
    auto *v = new QVBoxLayout(w);
    auto *row = new QHBoxLayout;

    // ---- RNG Info: game files, timer, plan; Generate at the bottom
    auto *info = new QGroupBox(tr("RNG Info"));
    auto *g = new QGridLayout(info);
    auto *packB = new QPushButton(tr("Pack…"));
    connect(packB, &QPushButton::clicked, this, &Celebi2::choosePack);
    packLabel = new QLabel;
    g->addWidget(new QLabel(tr("Pack")), 0, 0);
    g->addWidget(packLabel, 0, 1);
    g->addWidget(packB, 0, 2);
    auto *romB = new QPushButton(tr("ROM…"));
    auto *ciaB = new QPushButton(tr("CIA…"));
    connect(romB, &QPushButton::clicked, this, [this] { loadFiles("rom"); });
    connect(ciaB, &QPushButton::clicked, this, [this] { loadFiles("cia"); });
    filesLabel = new QLabel;
    auto *fileButtons = new QHBoxLayout;
    fileButtons->addWidget(romB);
    fileButtons->addWidget(ciaB);
    g->addWidget(new QLabel(tr("ROM")), 1, 0);
    g->addWidget(filesLabel, 1, 1);
    g->addLayout(fileButtons, 1, 2);
    timerMsBox = new QSpinBox;
    timerMsBox->setRange(-5000, 20000);
    timerMsBox->setSuffix(" ms");
    timerMsBox->setValue(0);
    g->addWidget(new QLabel(tr("Calibration")), 2, 0);
    g->addWidget(timerMsBox, 2, 1, 1, 2);
    accuracyBox = new QComboBox;
    accuracyBox->addItem(tr("±3 frames"), 3);
    accuracyBox->addItem(tr("±2 frames"), 2);
    g->addWidget(new QLabel(tr("Accuracy")), 3, 0);
    g->addWidget(accuracyBox, 3, 1, 1, 2);
    genPlan = new QComboBox;
    genPlan->addItems({ tr("Calibration"), tr("Plan 1"), tr("Plan 2") });
    connect(genPlan, &QComboBox::currentIndexChanged, this, [this] { refreshGenerator(); });
    g->addWidget(new QLabel(tr("Plan")), 4, 0);
    g->addWidget(genPlan, 4, 1, 1, 2);
    generate = new QPushButton(tr("Generate"));
    send = new QPushButton(tr("Send"));
    connect(generate, &QPushButton::clicked, this, &Celebi2::generateClicked);
    connect(send, &QPushButton::clicked, this, [this] { sendPhases(genPlan->currentIndex(), false); });
    auto *buttons = new QHBoxLayout;
    buttons->addWidget(generate);
    buttons->addWidget(send);
    g->addLayout(buttons, 5, 0, 1, 3);
    g->setRowStretch(6, 1);
    row->addWidget(info);

    // ---- Settings: the game's options and the save
    auto *opts = new QGroupBox(tr("Settings"));
    auto *form = new QFormLayout(opts);
    textSpeed = new QComboBox;
    textSpeed->addItem(tr("Fast"), "fast");
    textSpeed->addItem(tr("Mid"), "mid");
    textSpeed->addItem(tr("Slow"), "slow");
    textSpeed->addItem(tr("Instant"), "instant");
    sound = new QComboBox;
    sound->addItem(tr("Mono"), "mono");
    sound->addItem(tr("Stereo"), "stereo");
    frame = new QSpinBox;
    frame->setRange(1, 8);
    roamers = new QComboBox; // PokeFinderPlus
    roamers->addItem("0", 0);
    roamers->addItem("1", 1);
    roamers->addItem("2", 2);
    swarm = new QCheckBox(tr("Swarm"));
    playTimeEdit = new QLineEdit;
    playTimeEdit->setPlaceholderText(tr("h:mm"));
    packHoursLabel = new QLabel(tr("In-Game Time"));
    packHours = new QLabel(tr("00:00–03:59"));
    form->addRow(tr("Text Speed"), textSpeed);
    form->addRow(tr("Sound"), sound);
    form->addRow(tr("Frame"), frame);
    form->addRow(tr("Roaming Beasts"), roamers);
    form->addRow(swarm);
    form->addRow(tr("Play Time"), playTimeEdit);
    form->addRow(packHoursLabel, packHours);
    row->addWidget(opts);

    // ---- Plan: what the calibration found, for the plan chosen in RNG Info
    auto *found = new QGroupBox(tr("Plan"));
    auto *pf = new QFormLayout(found);
    for (auto **l : { &infoKenji, &infoCarry, &infoRule, &infoTimer, &infoHunt, &infoPresses, &infoGrids })
    {
        *l = new QLabel;
        (*l)->setTextInteractionFlags(Qt::TextSelectableByMouse);
    }
    pf->addRow(tr("Kenji Class"), infoKenji);
    pf->addRow(tr("Carry Class"), infoCarry);
    pf->addRow(tr("Reset Rule"), infoRule);
    pf->addRow(tr("PokeTimerPlus"), infoTimer);
    pf->addRow(tr("Hunt Time"), infoHunt);
    pf->addRow(tr("6th / YES / Final A"), infoPresses);
    pf->addRow(tr("Advice Grids"), infoGrids);
    row->addWidget(found, 1);
    v->addLayout(row);

    phaseModel = new QStandardItemModel(this);
    phaseTable = table(phaseModel, { tr("Press"), tr("Phase"), tr("Frame") }); // beep = press frame
    v->addWidget(phaseTable, 1);
    return w;
}

QWidget *Celebi2::searcherTab()
{
    auto *w = new QWidget;
    auto *grid = new QGridLayout(w);

    // ---- Calibration
    auto *cal = new QGroupBox(tr("Calibration"));
    auto *cg = new QGridLayout(cal);
    statRow(cg, 0, calStats);
    cg->addWidget(new QLabel(tr("Time")), 2, 0);
    calTime = new QLineEdit("00:30"); // the packs' night block
    cg->addWidget(calTime, 2, 1);
    cg->addWidget(new QLabel(tr("Reset")), 2, 2);
    calReset = new QComboBox;
    calReset->addItems({ "A", "B" });
    cg->addWidget(calReset, 2, 3);
    calAdd = new QPushButton(tr("Add"));
    calRemove = new QPushButton(tr("Remove"));
    calNewRound = new QPushButton(tr("New Round"));
    calRun = new QPushButton(tr("Calibrate"));
    connect(calAdd, &QPushButton::clicked, this, &Celebi2::addCalAttempt);
    connect(calRemove, &QPushButton::clicked, this, &Celebi2::removeCalAttempt);
    connect(calNewRound, &QPushButton::clicked, this, &Celebi2::newCalRound);
    connect(calRun, &QPushButton::clicked, this, &Celebi2::runCalibration);
    auto *cb = new QHBoxLayout;
    cb->addWidget(calAdd);
    cb->addWidget(calRemove);
    cb->addWidget(calNewRound);
    cb->addWidget(calRun);
    cg->addLayout(cb, 3, 0, 1, 6);
    evenColumns(cg);
    calText = resultLine();
    calModel = new QStandardItemModel(this);
    calTable = table(
        calModel,
        { tr("Time"), tr("Reset"), tr("HP"), tr("Atk"), tr("Def"), tr("SpA"), tr("SpD"), tr("Spe"), tr("Best Fit"), tr("Any Fit") });

    // ---- Hunt
    auto *hunt = new QGroupBox(tr("Hunt"));
    auto *hg = new QGridLayout(hunt);
    statRow(hg, 0, huntStats);
    hg->addWidget(new QLabel(tr("Plan")), 2, 0);
    huntPlan = new QComboBox;
    huntPlan->addItems({ "1", "2" });
    hg->addWidget(huntPlan, 2, 1);
    hg->addWidget(new QLabel(tr("Timer Moved")), 2, 2, 1, 2);
    huntMoved = new QSpinBox;
    huntMoved->setRange(-20, 20);
    connect(huntMoved, &QSpinBox::valueChanged, this, [this] { refreshGenerator(); });
    hg->addWidget(huntMoved, 2, 4);
    huntAdd = new QPushButton(tr("Add"));
    huntRemove = new QPushButton(tr("Remove"));
    huntRecal = new QPushButton(tr("Recalibrate"));
    huntResave = new QPushButton(tr("Re-save"));
    connect(huntAdd, &QPushButton::clicked, this, &Celebi2::addHuntAttempt);
    connect(huntRemove, &QPushButton::clicked, this, &Celebi2::removeHuntAttempt);
    connect(huntRecal, &QPushButton::clicked, this, &Celebi2::recalibrate);
    connect(huntResave, &QPushButton::clicked, this, &Celebi2::resave);
    auto *hb = new QHBoxLayout;
    hb->addWidget(huntAdd);
    hb->addWidget(huntRemove);
    hb->addWidget(huntRecal);
    hb->addWidget(huntResave);
    hg->addLayout(hb, 3, 0, 1, 6);
    evenColumns(hg);
    huntText = resultLine();
    huntModel = new QStandardItemModel(this);
    huntTable = table(huntModel, { tr("Plan"), tr("HP"), tr("Atk"), tr("Def"), tr("SpA"), tr("SpD"), tr("Spe"), tr("Moved"), tr("Note") });

    // as Form/Gen4/IDs4.ui: the two boxes side by side, each table under its box
    grid->addWidget(cal, 0, 0);
    grid->addWidget(hunt, 0, 1);
    grid->addWidget(calText, 1, 0);
    grid->addWidget(huntText, 1, 1);
    grid->addWidget(calTable, 2, 0);
    grid->addWidget(huntTable, 2, 1);
    grid->setRowStretch(2, 1);
    return w;
}

// ====================================================================== worker

bool Celebi2::busy() const
{
    return worker != nullptr;
}

void Celebi2::run(const QString &name, std::function<void(const Progress &, const Cancel *)> work, std::function<void()> done)
{
    if (busy())
    {
        return;
    }
    cancelFlag = std::make_shared<std::atomic<bool>>(false);
    progressDone->store(0);
    progressTotal->store(0);
    workName = name;
    progress->setFormat(name);
    auto c = cancelFlag;
    auto pd = progressDone, pt = progressTotal;
    worker = QThread::create([work, c, pd, pt] {
        work(
            [pd, pt](int d, int t) {
                pd->store(d);
                pt->store(t);
            },
            c.get());
    });
    connect(worker, &QThread::finished, this, [this, done] {
        bool stopped = cancelFlag && cancelFlag->load();
        worker->deleteLater();
        worker = nullptr;
        (void)stopped; // finished work is kept: running it again continues
        done();
        save();
        refresh();
    });
    worker->start();
    refresh();
}

// ====================================================================== setup

void Celebi2::loadFiles(const QString &kind)
{
    if (busy())
    {
        return;
    }
    QString path = kind == "cia"
        ? QFileDialog::getOpenFileName(this, tr("Decrypted CIA of your Crystal VC title"), QString(), "CIA (*.cia);;All (*)")
        : QFileDialog::getOpenFileName(this, tr("Your Pokémon Crystal ROM"), QString(), tr("GBC ROM (*.gbc *.gb);;All files (*)"));
    if (path.isEmpty())
    {
        return;
    }
    QString error;
    if (!readFiles(kind, { path }, error))
    {
        QMessageBox::warning(this, tr("Game files"), error);
        return;
    }
    if (files && files->known && chosenLang.isEmpty())
    {
        languageBox->setCurrentIndex(languageBox->findData(QString::fromStdString(files->lang()))); // sets chosenLang
    }
    if ((calResult || !calAttempts.empty()) && files && plan && files->lang() != plan->lang)
    {
        QMessageBox::information(this, tr("Game files"), tr("This ROM is another language than this session: start a new session for it."));
    }
    save();
    refresh();
}

bool Celebi2::readFiles(const QString &kind, const QStringList &paths, QString &error)
{
    bool ok = true;
    Bytes b = readAll(paths.value(0), &ok);
    if (!ok)
    {
        error = tr("Can't read %1.").arg(paths.value(0));
        return false;
    }
    if (kind == "cia")
    {
        auto r = loadCia(b);
        if (!r.first)
        {
            error = QString::fromStdString(r.second);
            return false;
        }
        files = r.first;
    }
    else
    {
        files = loadRom(b);
    }
    filesKind = kind;
    filePaths = { paths.value(0) };
    return true;
}

QString Celebi2::filesProblem() const
{
    if (!files && !packDir.isEmpty())
    {
        return chosenLang.isEmpty() ? tr("Choose the language of your title.") : QString(); // no ROM: the pack serves everything
    }
    if (!files)
    {
        return tr("Choose your ROM first.");
    }
    if (!files->known)
    {
        return tr("This isn't a Pokémon Crystal ROM the tool knows for a supported language (French, German, Italian, Spanish, "
                  "English Rev 0 or Rev A). Check that you picked your title's ROM; the Japanese version isn't supported.");
    }
    if (chosenLang.isEmpty())
    {
        return tr("Choose the language of your title.");
    }
    if (QString::fromStdString(files->lang()) != chosenLang)
    {
        return tr("Your ROM is %1 but the language is set to %2: use the ROM of your title's language, or fix the setting.")
            .arg(QString::fromStdString(files->known->language), QString::fromStdString(languageName(chosenLang.toStdString())));
    }
    return {};
}

void Celebi2::readOptions()
{
    visible.textSpeed = textSpeed->currentData().toString() == "instant" ? TextSpeed::Instant
        : textSpeed->currentData().toString() == "mid"                   ? TextSpeed::Mid
        : textSpeed->currentData().toString() == "slow"                  ? TextSpeed::Slow
                                                                         : TextSpeed::Fast;
    visible.stereo = sound->currentData().toString() == "stereo";
    visible.frame = frame->value();
    int nr = roamers->currentData().toInt(); // 1 = the one-roamer variant (Raikou only = Entei only for plans)
    visible.raikou = nr == 2;
    visible.entei = nr >= 1;
    visible.swarm = swarm->isChecked();
    visible.lass = true; // absent only on edited saves
    accuracy = accuracyBox->currentData().toInt();
    timerMs = timerMsBox->value();
    playTime = playTimeEdit->text().trimmed();
}

void Celebi2::clearAfterOptions()
{
    m1.reset();
    pack.reset(); // the variant follows the options: reloaded when used
    plan.reset();
    calResult.reset();
    setup.reset();
    fsDone.clear();
    fsStopped = false;
    plan1.reset();
    plan2.reset();
    calCache.clear();
    switchCache.clear();
}

void Celebi2::startSession()
{
    if (busy())
    {
        return;
    }
    if (QString why = filesProblem(); !why.isEmpty())
    {
        QMessageBox::information(this, tr("Setup"), why);
        return;
    }
    Visible before = visible;
    int accBefore = accuracy;
    readOptions();
    if (playTime.endsWith(":59"))
    {
        QMessageBox::information(this, tr("Setup"),
                                 tr("Play time minutes are 59: the hour rolls over during the run. Play one more minute and save "
                                    "again first."));
        return;
    }
    bool changed = !(before == visible) || accBefore != accuracy;
    if (changed && (calResult || !calAttempts.empty()))
    {
        if (QMessageBox::question(this, tr("Setup"),
                                  tr("Your options changed after calibration attempts were made. The grids and results for the old "
                                     "options will be cleared (attempts are kept). Continue?"))
            != QMessageBox::Yes)
        {
            return;
        }
    }
    if (changed)
    {
        clearAfterOptions();
    }
    if (!files) // PokeFinderPlus: no ROM, the pack's plan
    {
        if (!reloadPack() || pack->lang != chosenLang.toStdString())
        {
            QMessageBox::information(this, tr("Setup"),
                                     pack ? tr("The pack isn't for this language.") : tr("This pack can't be used: %1.").arg(packProblem));
            pack.reset();
            return;
        }
        plan = pack->plan;
        plan->lang = pack->lang;
        seedCache(calCache, pack->cal);
        updatePhases();
        session.lang = pack->lang;
        session.accuracy = accuracy;
        session.timerMs = timerMs;
        save();
        refresh();
        return;
    }
    RomPtr rom = files->rom;
    Visible vis = visible;
    std::string lang = files->lang();
    auto result = std::make_shared<std::optional<Plan>>();
    run(
        tr("Finding the presses for your game"),
        [rom, vis, lang, result](const Progress &, const Cancel *) {
            Plan p = discover(rom, toolSave(vis, 2), chipRtc(hm(PLAN_INGAME), 0));
            p.lang = lang;
            *result = p;
        },
        [this, result] {
            plan = *result;
            updatePhases();
            session.lang = files->lang();
            session.accuracy = accuracy;
            session.timerMs = timerMs;
        });
}

void Celebi2::generateClicked()
{
    if (busy())
    {
        return;
    }
    Visible before = visible;
    int acc = accuracy, tms = timerMs;
    QString pt = playTime;
    readOptions();
    bool changed = !(before == visible) || acc != accuracy || tms != timerMs || pt != playTime;
    visible = before; // startSession reads them again (and asks before clearing results)
    accuracy = acc;
    timerMs = tms;
    playTime = pt;
    int which = genPlan->currentIndex();
    if (!plan || changed)
    {
        startSession();
    }
    else if (which > 0 && setup && (!plan1 || !plan2 || switchTodo(accuracy, switchCache) > 0))
    {
        runPlanSearch(); // the pack's plans, or the search and then the advice grids (ROM)
    }
    else
    {
        refresh();
    }
}

// ====================================================================== calibration

void Celebi2::addCalAttempt()
{
    Attempt a;
    for (int i = 0; i < 6; i++)
    {
        a.stats[i] = calStats[i]->value();
    }
    QRegularExpression re("^([01]?\\d|2[0-3]):([0-5]\\d)$");
    auto m = re.match(calTime->text().trimmed());
    if (!m.hasMatch())
    {
        QMessageBox::information(this, tr("Calibration"), tr("Enter the Pokégear time as hh:mm (24 h)."));
        return;
    }
    a.ingame = QString("%1:%2").arg(m.captured(1).toInt(), 2, 10, QChar('0')).arg(m.captured(2)).toStdString();
    a.reset = calReset->currentText().at(0).toLatin1();
    if (impossibleStats(a.stats))
    {
        QMessageBox::information(this, tr("Calibration"),
                                 tr("No level 30 Celebi has these stats: check them (HP / Atk / Def / SpA / SpD / Spe)."));
        return;
    }
    calAttempts.push_back(a);
    if (auto fits = calFits(); calResetLine(fits).back()) // PokeFinderPlus: exact presses, reset second past the save's seconds carry
    {
        int was = resetSecond;
        resetSecond = resetAdvice == 0 ? 28 : 12;
        resetAdvice++;
        if (QMessageBox::question(this, tr("Calibration"),
                                  (resetAdvice <= 2 ? tr("This Celebi fits your presses, but on a clock your plans don't cover: your reset "
                                                         "moment is right on your save's seconds line.\n\nFrom now on, reset %1, not "
                                                         "%2 s.")
                                                          .arg(resetText())
                                                          .arg(was)
                                                    : tr("This Celebi again fits a clock your plans don't cover. Check that you count "
                                                         "the seconds from the moment the Pokégear minute changes, and reset %1.")
                                                          .arg(resetText()))
                                      + "\n\n" + tr("Leave this attempt out?"))
            == QMessageBox::Yes)
        {
            calAttempts.pop_back();
        }
        save();
        refresh();
        return;
    }
    if (calFits().back() == false
        && QMessageBox::question(this, tr("Calibration"),
                                 tr("No Celebi fits these stats at any timer offset. Check them: if they are right, a press was off "
                                    "(a missed or late beep).\n\nLeave this attempt out?"))
            == QMessageBox::Yes)
    {
        calAttempts.pop_back();
        return;
    }
    for (auto *s : calStats)
    {
        s->setValue(0);
    }
    save();
    refresh();
}

void Celebi2::removeCalAttempt()
{
    for (int i : selectedAttempts(calTable, calModel))
    {
        if (i < static_cast<int>(calAttempts.size()))
        {
            calAttempts.erase(calAttempts.begin() + i);
        }
    }
    calResult.reset();
    save();
    refresh();
}

void Celebi2::runCalibration()
{
    if (busy() || !plan || (!files && packDir.isEmpty()))
    {
        return;
    }
    if (static_cast<int>(calAttempts.size()) < MIN_ATT)
    {
        QMessageBox::information(this, tr("Calibration"), tr("At least %1 attempts.").arg(MIN_ATT));
        return;
    }
    if (auto line = calResetLine(calFits()); resetAdvice == 0 && std::count(line.begin(), line.end(), true) > 0)
    {
        resetSecond = 28; // two-carry attempts not seen at Add (a reopened session): the first move, as Add would make it
        resetAdvice = 1;
    }
    RomPtr rom = files ? files->rom : nullptr;
    Plan p = *plan;
    Visible vis = visible;
    auto att = calAttempts;
    int acc = accuracy;
    int tms = timerMs;
    if (reloadPack())
    {
        seedCache(calCache, pack->cal); // same keys and bytes the tool would compute (packs: runs/t31 G1)
    }
    if (!files && (!pack || calibrationTodo(p, vis, att, acc, calCache) > 0)) // PokeFinderPlus: no ROM, never compute
    {
        QMessageBox::information(this, tr("Calibration"),
                                 pack ? tr("Make the attempts at in-game 00:00–03:59.")
                                      : tr("This pack can't be used: %1.").arg(packProblem));
        return;
    }
    auto cache = std::make_shared<GridCache>(calCache);
    auto result = std::make_shared<CalOutcome>();
    run(
        tr("Calibration grids"),
        [=](const Progress &pr, const Cancel *c) { *result = calibrate(rom, p, vis, att, acc, tms, *cache, 0, pr, c); },
        [this, cache, result] {
            calCache = std::move(*cache);
            saveGrids((basePath() + ".cal.grids").toStdString(), calCache);
            if (!result->complete)
            {
                return;
            }
            calResult = *result;
            const auto &r = *result;
            m1.reset();
            if (pack)
            {
                m1 = ruleM1(visible, calAttempts, accuracy, calCache, pack->flag);
            }
            if (m1 && m1->fires)
            {
                QMessageBox::information(this, tr("Calibration"),
                                         tr("Save once in game, then calibrate again, if a calendar day has passed or you moved the 3DS "
                                            "clock since your last in-game save. Your attempts fit the game's \"clock past day 140\" "
                                            "state (%1 of %2 explained) better than any normal one (%3): until you save in game, every "
                                            "attempt runs that way and the plans won't hit.")
                                             .arg(m1->flag)
                                             .arg(m1->N)
                                             .arg(m1->normal));
            }
            if (r.state == CalState::Accepted && !(r.band && r.band->more))
            {
                int k = r.band && r.band->kPlan ? *r.band->kPlan : (r.verdict.best.carries.empty() ? 0 : r.verdict.best.carries[0]);
                HuntSetup h;
                try
                {
                    h = huntSetup(visible, r.verdict.best.kenji, k, r.hour, r.minute);
                } catch (const std::exception &e)
                {
                    QMessageBox::warning(this, tr("Calibration"), QString::fromStdString(e.what()));
                    return;
                }
                sessionAfterCalibration(session, r.verdict, r.band, static_cast<int>(calAttempts.size()), timerMs, accuracy, gameLang());
                if (!setup || setup->kenji != h.kenji || setup->k != h.k || setup->hour != h.hour)
                {
                    fsDone.clear();
                    fsStopped = false;
                    plan1.reset();
                    plan2.reset();
                    switchCache.clear();
                }
                setup = h;
                applyPackPlans();
                updatePhases();
                genPlan->setCurrentIndex(1);
            }
        });
}

// ====================================================================== standard-setup pack

void Celebi2::choosePack()
{
    if (busy())
    {
        return;
    }
    QString dir = QFileDialog::getExistingDirectory(this, tr("Standard-setup pack folder"), packDir);
    if (dir.isEmpty())
    {
        return;
    }
    packDir = dir;
    pack.reset();
    applyPackStandard();
    if (!files) // no ROM: the pack is checked at Start, with the options it fixes
    {
        save();
        refresh();
        return;
    }
    if (!reloadPack())
    {
        QMessageBox::warning(this, tr("Standard-setup pack"), tr("This pack can't be used: %1.").arg(packProblem));
    }
    else
    {
        seedCache(calCache, pack->cal);
        applyPackPlans();
        updatePhases();
    }
    save();
    refresh();
}

std::vector<bool> Celebi2::calResetLine(const std::vector<std::optional<bool>> &fits)
{
    static const GridCache none;
    auto two = attemptsTwoCarry(calAttempts, reloadPack() ? pack->twoCarry : none);
    std::vector<bool> out;
    for (std::size_t i = 0; i < calAttempts.size(); i++)
    {
        out.push_back(i < fits.size() && fits[i] == false && i < two.size() && two[i] == true);
    }
    return out;
}

QString Celebi2::resetText() const
{
    return tr("about %1 s after the Pokégear minute changes").arg(resetSecond);
}

std::vector<std::optional<bool>> Celebi2::calFits()
{
    static const GridCache none;
    return attemptsFit(calAttempts, calCache, reloadPack() ? pack->flag : none);
}

bool Celebi2::reloadPack()
{
    packProblem.clear();
    if (packDir.isEmpty())
    {
        pack.reset();
        return false;
    }
    if (accuracy != 3)
    {
        pack.reset();
        packProblem = tr("packs are made for the default press accuracy (±3 frames)");
        return false;
    }
    if (!pack)
    {
        auto [p, err] = loadPack(packDir.toStdString(), visible, files ? files->sha1 : std::string());
        if (!p)
        {
            packProblem = QString::fromStdString(err);
            return false;
        }
        pack = std::move(p);
    }
    if (plan && !(plan->events == pack->plan.events && plan->presses == pack->plan.presses && plan->finalMin == pack->plan.finalMin))
    {
        pack.reset();
        packProblem = tr("the pack's presses differ from the ones found for your game");
        return false;
    }
    return true;
}

void Celebi2::applyPackPlans()
{
    if (!setup || !reloadPack())
    {
        return;
    }
    const PackSetup *s = pack->setup(setup->kenji, setup->k);
    if (!s || s->status != "ok" || s->plans.size() < 2)
    {
        return; // the tool searches plans itself, as without a pack
    }
    plan1 = s->plans[0];
    plan2 = s->plans[1];
    fsDone.clear();
    fsStopped = true;
    switchCache.clear();
    seedCache(switchCache, pack->switchGrids(*s));
    saveGrids((basePath() + ".switch.grids").toStdString(), switchCache);
}

const CarryModels *Celebi2::carryModels()
{
    if (!setup || !reloadPack())
    {
        return nullptr;
    }
    const PackSetup *s = pack->setup(setup->kenji, setup->k);
    if (!s || s->status != "ok" || s->kcheckFile.empty())
    {
        return nullptr;
    }
    std::string key = pack->variant + "/" + s->kcheckFile;
    if (carryModelsKey != key)
    {
        carryModelsCache = Gen2::carryModels(pack->kcheckGrids(*s), accuracy);
        carryModelsKey = key;
    }
    return &*carryModelsCache;
}

std::optional<CarryEvidence> Celebi2::carryNow()
{
    const CarryModels *m = carryModels();
    if (!m)
    {
        return std::nullopt;
    }
    return carryFold(*m, carryBase, huntAttempts);
}

void Celebi2::carryEndEpoch()
{
    if (auto e = carryNow())
    {
        carryBase = *e;
    }
}

bool Celebi2::carrySwitch()
{
    auto e = carryNow();
    auto d = e ? carryDecision(*e) : std::nullopt;
    if (!d || !setup || *d == setup->k || !pack || !pack->setup(setup->kenji, *d) || pack->setup(setup->kenji, *d)->status != "ok")
    {
        return false;
    }
    int from = setup->k;
    json hunt = json::array();
    for (const auto &a : huntAttempts)
    {
        hunt.push_back(Gen2::toJson(a));
    }
    auto p = e->posterior();
    history.push_back({ { "event", "carry-class switch" }, { "from_k", from }, { "to_k", *d }, { "posterior", p }, { "attempts", hunt } });
    session.log.push_back({ { "event", "carry-class switch" }, { "from_k", from }, { "to_k", *d } });
    carryBase = *e; // the evidence is about the player, whatever the plans: it carries over
    huntAttempts.clear(); // the timer moves stay (they're about the timer offset, not the carry class)
    session.kPlan = *d;
    setup = huntSetup(visible, setup->kenji, *d, setup->hour, setup->minute);
    applyPackPlans();
    updatePhases();
    genPlan->setCurrentIndex(1);
    save();
    QMessageBox::information(this, tr("Carry class"),
                             tr("Your hunt attempts fit carry class %1, not %2 (probability %3). Plans 1 and 2 are now carry class "
                                "%1's (Generator): hunt Plan 1. Your attempts so far are kept in the session history.")
                                 .arg(*d)
                                 .arg(from)
                                 .arg(p[*d], 0, 'f', 3));
    return true;
}

void Celebi2::newCalRound()
{
    if (busy())
    {
        return;
    }
    int ms = framesToMs(SHIFT);
    if (QMessageBox::question(this, tr("New calibration round"),
                              tr("Move your PokeTimerPlus calibration by %1 (to %2 ms) and make %3 new attempts? The attempts so far are "
                                 "kept in the session history.")
                                  .arg(signedMs(ms))
                                  .arg(timerMs + ms)
                                  .arg(MIN_ATT))
        != QMessageBox::Yes)
    {
        return;
    }
    json round = json::array();
    for (const auto &a : calAttempts)
    {
        round.push_back(Gen2::toJson(a));
    }
    history.push_back({ { "event", "calibration round" }, { "timer_ms", timerMs }, { "attempts", round } });
    calAttempts.clear();
    calResult.reset();
    timerMs += ms;
    timerMsBox->setValue(timerMs);
    session.timerMs = timerMs;
    genPlan->setCurrentIndex(0);
    save();
    refresh();
}

// ====================================================================== plans

void Celebi2::runPlanSearch()
{
    if (busy() || !plan || !setup)
    {
        return;
    }
    if (!files) // PokeFinderPlus: no ROM, plans 1 / 2 and their grids only from the pack
    {
        applyPackPlans();
        updatePhases();
        refresh();
        if (!plan1 || !plan2 || switchTodo(accuracy, switchCache) > 0)
        {
            QMessageBox::information(this, tr("Plans"), tr("The pack has no plans for this setup: choose your ROM to search them."));
        }
        return;
    }
    if (fsStopped)
    {
        runSwitchGrids();
        return;
    }
    RomPtr rom = files->rom;
    Plan p = *plan;
    HuntSetup h = *setup;
    auto done = std::make_shared<std::map<std::string, std::vector<Hit>>>(fsDone);
    auto result = std::make_shared<FsearchResult>();
    run(
        tr("Searching plans 1 and 2"), [=](const Progress &pr, const Cancel *c) { *result = planSearch(rom, p, h, *done, 0, pr, c); },
        [this, result] {
            for (const auto &[k, v] : result->jobs)
            {
                fsDone[k] = v;
            }
            fsStopped = result->stopped || result->committed == result->total;
            auto hits = result->hits();
            auto [a, b] = pick(hits);
            plan1.reset();
            plan2.reset();
            if (a)
            {
                plan1 = hits[*a];
            }
            if (b)
            {
                plan2 = hits[*b];
            }
            updatePhases();
            if (fsStopped && plan1 && plan2)
            {
                QTimer::singleShot(0, this, &Celebi2::runSwitchGrids);
            }
        });
}

void Celebi2::runSwitchGrids()
{
    if (busy() || !plan || !setup || !plan1 || !plan2)
    {
        return;
    }
    if (!files)
    {
        runPlanSearch(); // the pack's grids, or a message
        return;
    }
    RomPtr rom = files->rom;
    Plan p = *plan;
    HuntSetup h = *setup;
    Hit a = *plan1, b = *plan2;
    int acc = accuracy;
    auto cache = std::make_shared<GridCache>(switchCache);
    run(
        tr("Hunt-advice grids (you can hunt plan 1 meanwhile)"),
        [=](const Progress &pr, const Cancel *c) { switchGridsCached(rom, p, h, a, b, acc, *cache, 0, pr, c); },
        [this, cache] {
            switchCache = std::move(*cache);
            saveGrids((basePath() + ".switch.grids").toStdString(), switchCache);
        });
}

// ====================================================================== hunt

void Celebi2::addHuntAttempt()
{
    HuntAttempt a;
    a.plan = huntPlan->currentIndex() + 1;
    for (int i = 0; i < 6; i++)
    {
        a.stats[i] = huntStats[i]->value();
    }
    a.timerMoved = -huntMoved->value(); // the field is in frames added to the timer; the core counts frames late
    if (impossibleStats(a.stats))
    {
        QMessageBox::information(this, tr("Hunt"),
                                 tr("No level 30 Celebi has these stats: check them (HP / Atk / Def / SpA / SpD / Spe)."));
        return;
    }
    huntAttempts.push_back(a);
    for (auto *s : huntStats)
    {
        s->setValue(0);
    }
    if (shinyStats(a.stats))
    {
        QMessageBox::information(this, tr("Shiny!"), tr("These stats are a shiny Celebi's. Congratulations! Save the game now."));
    }
    else
    {
        carrySwitch();
    }
    save();
    refresh();
    genPlan->setCurrentIndex(huntPlan->currentIndex() + 1); // the advice set the plan to hunt (refreshHunt)
}

void Celebi2::removeHuntAttempt()
{
    for (int i : selectedAttempts(huntTable, huntModel))
    {
        if (i < static_cast<int>(huntAttempts.size()))
        {
            huntAttempts.erase(huntAttempts.begin() + i);
        }
    }
    save();
    refresh();
}

void Celebi2::resave()
{
    if (busy())
    {
        return;
    }
    if (!session.kenjiClass && session.classHistory.empty())
    {
        QMessageBox::information(this, tr("Re-save"), tr("Calibrate first: the re-save step needs the Kenji class from calibration."));
        return;
    }
    if (QMessageBox::question(this, tr("Re-save"),
                              tr("Record a re-save? Do it only when the tool told you to re-save, and after you saved again at "
                                 "the shrine."))
        != QMessageBox::Yes)
    {
        return;
    }
    json hunt = json::array();
    for (const auto &a : huntAttempts)
    {
        hunt.push_back(Gen2::toJson(a));
    }
    history.push_back({ { "event", "hunt before re-save" }, { "attempts", hunt } });
    carryEndEpoch(); // the carry class doesn't change at a re-save: its evidence carries over
    huntAttempts.clear();
    huntMoved->setValue(0);
    resaveStep(session); // the core's lines are the prototype's CLI steps; the window says them in its own words
    // plain wording (Victor, 2026-12-01): what the re-save changes, then the next step
    QStringList l = { tr("Re-save %1 recorded. The hunt advice starts again from this save.").arg(session.resaves),
                      tr("Hunt on a later in-game day (Pokégear weekday) than the re-save: on the same day the game skips its daily "
                         "reset.") };
    fsDone.clear();
    fsStopped = false;
    plan1.reset();
    plan2.reset();
    switchCache.clear();
    if (session.kenjiClass && setup)
    {
        // class 1 -> class >= 2: re-plan, no new attempts, timer unchanged
        setup = huntSetup(visible, *session.kenjiClass, setup->k, setup->hour, setup->minute);
        if (!files) // PokeFinderPlus: no ROM, plans 1 / 2 of the new class from the pack at once (the ROM path is unchanged)
        {
            applyPackPlans();
        }
        l << (plan1 && plan2 ? tr("Your save is now Kenji class ≥2: no new calibration and no timer change. Plans 1 and 2 are "
                                  "updated (Generator).")
                             : tr("Your save is now Kenji class ≥2: no new calibration and no timer change. Generate Plan 1 again "
                                  "to search the new plans."));
    }
    else
    {
        json round = json::array();
        for (const auto &a : calAttempts)
        {
            round.push_back(Gen2::toJson(a));
        }
        history.push_back({ { "event", "calibration round" }, { "timer_ms", timerMs }, { "attempts", round } });
        calAttempts.clear();
        calResult.reset();
        setup.reset();
        timerMs = timerFor(timerMs, session.X.value_or(0));
        timerMsBox->setValue(timerMs);
        l << tr("Your save may now be Kenji class 1 (the tool can't tell): calibrate again with 6 new attempts, with your "
                "PokeTimerPlus calibration at %1 ms. The plans are made again after the calibration.")
                 .arg(timerMs);
    }
    if (session.resaves >= 2)
    {
        l << resaveHint();
    }
    updatePhases();
    QMessageBox::information(this, tr("Re-save"), l.join("\n\n"));
    save();
    refresh();
    genPlan->setCurrentIndex(session.needsCalibration ? 0 : 1);
}

void Celebi2::recalibrate()
{
    if (busy())
    {
        return;
    }
    if (QMessageBox::question(this, tr("Recalibrate"),
                              tr("Start a new calibration with fresh attempts (same save)? Your hunt attempts so far are kept in the "
                                 "session history."))
        != QMessageBox::Yes)
    {
        return;
    }
    json hunt = json::array();
    for (const auto &a : huntAttempts)
    {
        hunt.push_back(Gen2::toJson(a));
    }
    json round = json::array();
    for (const auto &a : calAttempts)
    {
        round.push_back(Gen2::toJson(a));
    }
    history.push_back({ { "event", "recalibrate" }, { "hunt", hunt }, { "calibration", round }, { "timer_ms", timerMs } });
    int moved = huntAttempts.empty() ? 0 : huntAttempts.back().timerMoved;
    timerMs = timerFor(timerMs, session.X.value_or(0), moved);
    timerMsBox->setValue(timerMs);
    carryEndEpoch();
    huntAttempts.clear();
    huntMoved->setValue(0);
    calAttempts.clear();
    calResult.reset();
    session.needsCalibration = true;
    session.log.push_back({ { "event", "recalibrate" } });
    genPlan->setCurrentIndex(0);
    save();
    refresh();
}

// ====================================================================== PokeTimerPlus

std::string Celebi2::gameLang() const
{
    return files ? files->lang() : chosenLang.toStdString();
}

void Celebi2::applyPackStandard()
{
    json m;
    if (!packDir.isEmpty())
    {
        std::ifstream f((packDir + "/manifest.json").toStdString());
        m = json::parse(f, nullptr, false);
    }
    bool fixed = m.is_object() && m.contains("standard");
    for (QWidget *w : std::initializer_list<QWidget *> { textSpeed, sound, frame, swarm, languageBox })
    {
        w->setEnabled(!fixed);
    }
    swarm->setVisible(!fixed);
    packHoursLabel->setVisible(fixed);
    packHours->setVisible(fixed);
    if (!fixed)
    {
        return;
    }
    const json &st = m["standard"];
    textSpeed->setCurrentIndex(std::max(0, textSpeed->findData(QString::fromStdString(st.value("textspeed", "fast")))));
    sound->setCurrentIndex(st.value("sound", "mono") == "stereo" ? 1 : 0);
    frame->setValue(st.value("frame", 1));
    swarm->setChecked(false);
    QString lang = QString::fromStdString(m.value("lang", ""));
    languageBox->setCurrentIndex(std::max(0, languageBox->findData(lang))); // sets chosenLang
}

void Celebi2::updatePhases()
{
    for (int i = 0; i < 3; i++)
    {
        phases[i] = phasesOf(i);
    }
}

std::vector<TimerRow> Celebi2::phasesOf(int which) const
{
    if (!plan)
    {
        return {};
    }
    if (!files) // PokeFinderPlus: no ROM, the phases table made from the title ROM (CelebiPackTest::phasesTable)
    {
        static const json table = [] {
            QFile f(":/gen2/celebi_phases.json");
            return f.open(QIODevice::ReadOnly) ? json::parse(f.readAll().toStdString()) : json::object();
        }();
        if (!pack || !table.contains(pack->lang) || !table[pack->lang].contains(pack->variant))
        {
            return {};
        }
        const json &t = table[pack->lang][pack->variant];
        const json *rows = nullptr;
        if (which == 0)
        {
            rows = &t["cal"];
        }
        else
        {
            const auto &h = which == 1 ? plan1 : plan2;
            std::string key = setup ? "ke" + std::to_string(setup->kenji) + "_k" + std::to_string(setup->k) : "";
            if (!h || key.empty() || !t.contains(key) || !t[key].contains(std::to_string(which)))
            {
                return {};
            }
            const json &e = t[key][std::to_string(which)];
            if (e["d6"] != h->d6 || e["dyes"] != h->dyes || e["final"] != h->final)
            {
                return {};
            }
            rows = &e["rows"];
        }
        std::vector<std::tuple<std::string, int, int>> fr;
        for (const auto &r : *rows)
        {
            fr.emplace_back(r[0].get<std::string>(), r[1].get<int>(), r[2].get<int>());
        }
        return timerRows(fr);
    }
    if (which == 0)
    {
        return timer(files->rom, toolSave(visible, 2), *plan, 0, 0, CAL_FINAL);
    }
    const auto &h = which == 1 ? plan1 : plan2;
    if (!h || !setup)
    {
        return {};
    }
    return timer(files->rom, setup->sram, *plan, h->d6, h->dyes, h->final);
}

void Celebi2::sendPhases(int which, bool copyOnly)
{
    const auto &rows = phases[which];
    if (rows.empty())
    {
        return;
    }
    int cal = timerMs;
    if (which > 0 && session.X && !session.needsCalibration)
    {
        cal = timerFor(timerMs, *session.X, -huntMoved->value());
    }
    QStringList ph, phMs;
    for (const auto &r : rows)
    {
        ph << QString::number(r.phase);
        phMs << QString::number(std::lround(r.phase * 1000.0 / FPS));
    }
    QString name = which == 0 ? "calibration" : QString("plan%1").arg(which);
    QString line = QString("celebi plan=%1 lang=%2 calibration=%3 phases=%4")
                       .arg(name, QString::fromStdString(gameLang()))
                       .arg(cal)
                       .arg(ph.join(","));
    QString human = tr("Crystal VC Celebi, %1: phases %2 frames at 59.8312 fps = %3 ms; calibration %4 ms on the first phase "
                       "(timer starts on the Reset confirm)")
                        .arg(which == 0 ? tr("calibration plan") : tr("plan %1").arg(which), ph.join(" / "), phMs.join(" / "))
                        .arg(cal);
    if (copyOnly)
    {
        QApplication::clipboard()->setText(human);
        return;
    }
    QLocalSocket socket;
    socket.connectToServer(XYTid::SOCKET_NAME);
    QByteArray reply;
    if (socket.waitForConnected(1000))
    {
        socket.write((line + "\n").toUtf8());
        if (socket.waitForBytesWritten(1000) && socket.waitForReadyRead(3000))
        {
            reply = socket.readLine().trimmed();
        }
        socket.disconnectFromServer();
    }
    if (reply == "OK")
    {
        return;
    }
    QApplication::clipboard()->setText(human);
    QString why = reply == "BUSY" ? tr("PokeTimerPlus is running another timer.")
        : reply.isEmpty()         ? tr("PokeTimerPlus isn't open.")
                                  : tr("PokeTimerPlus refused the details (update it to the version with Crystal VC Celebi).");
    QMessageBox::information(this, tr("Not sent"), why + " " + tr("Copied to the clipboard instead."));
}

// ====================================================================== session file

QString Celebi2::basePath() const
{
    QString p = sessionPath;
    if (p.endsWith(".json"))
    {
        p.chop(5);
    }
    return p;
}

json Celebi2::toJson() const
{
    json j;
    j["app"] = "PokeFinderPlus Gen 2 Celebi";
    j["file_version"] = FILE_VERSION;
    j["visible"] = Gen2::toJson(visible);
    j["accuracy"] = accuracy;
    j["timer_ms"] = timerMs;
    j["play_time"] = playTime.toStdString();
    j["language"] = chosenLang.toStdString();
    if (files)
    {
        j["files"] = { { "kind", filesKind.toStdString() },
                       { "lang", files->lang() },
                       { "label", files->known ? files->known->label() : std::string("unknown ROM") },
                       { "same_emulator", files->sameEmulator } };
        json paths = json::array();
        for (const auto &p : filePaths)
        {
            paths.push_back(p.toStdString());
        }
        j["files"]["paths"] = paths;
    }
    json cal = json::array();
    for (const auto &a : calAttempts)
    {
        cal.push_back(Gen2::toJson(a));
    }
    j["calibration_attempts"] = cal;
    if (calResult)
    {
        const auto &r = *calResult;
        j["calibration_result"] = { { "state", static_cast<int>(r.state) },    { "X", r.verdict.best.X }, { "kenji", r.verdict.best.kenji },
                                    { "explained", r.verdict.best.explained }, { "hour", r.hour },        { "minute", r.minute } };
        if (r.band)
        {
            j["calibration_result"]["band"]
                = { { "rule", std::string(1, r.band->rule) }, { "p_band", r.band->pBand }, { "value", r.band->value } };
        }
    }
    j["session"] = session.toJson();
    if (setup)
    {
        j["setup"] = Gen2::toJson(*setup);
    }
    json fs = json::object();
    for (const auto &[k, v] : fsDone)
    {
        json hs = json::array();
        for (const auto &h : v)
        {
            hs.push_back(Gen2::toJson(h));
        }
        fs[k] = hs;
    }
    j["fsearch_jobs"] = fs;
    j["fsearch_done"] = fsStopped;
    json hunt = json::array();
    for (const auto &a : huntAttempts)
    {
        hunt.push_back(Gen2::toJson(a));
    }
    j["hunt_attempts"] = hunt;
    j["carry_evidence"] = Gen2::toJson(carryBase);
    j["reset_second"] = resetSecond;
    j["reset_advice"] = resetAdvice;
    j["history"] = history;
    if (!packDir.isEmpty())
    {
        j["pack_dir"] = packDir.toStdString();
    }
    return j;
}

void Celebi2::fromJson(const json &j)
{
    visible = visibleFromJson(j.value("visible", json::object()));
    accuracy = j.value("accuracy", 3);
    packDir = QString::fromStdString(j.value("pack_dir", std::string()));
    pack.reset();
    m1.reset();
    timerMs = j.value("timer_ms", 0);
    playTime = QString::fromStdString(j.value("play_time", std::string()));
    chosenLang = QString::fromStdString(j.value("language", j.contains("files") ? j["files"].value("lang", std::string()) : std::string()));
    calAttempts.clear();
    for (const auto &a : j.value("calibration_attempts", json::array()))
    {
        calAttempts.push_back(attemptFromJson(a));
    }
    session = Session::fromJson(j.value("session", json::object()));
    fsDone.clear();
    for (const auto &[k, v] : j.value("fsearch_jobs", json::object()).items())
    {
        std::vector<Hit> hs;
        for (const auto &h : v)
        {
            hs.push_back(hitFromJson(h));
        }
        fsDone[k] = hs;
    }
    fsStopped = j.value("fsearch_done", false);
    huntAttempts.clear();
    for (const auto &a : j.value("hunt_attempts", json::array()))
    {
        huntAttempts.push_back(huntAttemptFromJson(a));
    }
    carryBase = carryEvidenceFromJson(j.value("carry_evidence", json::object()));
    resetSecond = j.value("reset_second", 20);
    resetAdvice = j.value("reset_advice", 0);
    carryModelsCache.reset();
    carryModelsKey.clear();
    history = j.value("history", json::array());
    setup.reset();
    if (j.contains("setup"))
    {
        setup = huntSetupFromJson(visible, j["setup"]);
    }
    plan1.reset();
    plan2.reset();
    std::vector<Hit> hits;
    for (const auto &[k, v] : fsDone)
    {
        hits.insert(hits.end(), v.begin(), v.end());
    }
    auto [a, b] = pick(hits);
    if (a)
    {
        plan1 = hits[*a];
    }
    if (b)
    {
        plan2 = hits[*b];
    }
    files.reset();
    filePaths.clear();
    if (j.contains("files"))
    {
        filesKind = QString::fromStdString(j["files"].value("kind", std::string()));
        if (filesKind != "cia")
        {
            filesKind = "rom"; // sessions from 4.4.2-plus.2: "dump" or "rom+patch" (its first file is the ROM)
        }
        for (const auto &p : j["files"].value("paths", json::array()))
        {
            filePaths << QString::fromStdString(p.get<std::string>());
        }
        QString error;
        if (!readFiles(filesKind, filePaths, error))
        {
            QTimer::singleShot(0, this, [this, error] {
                QMessageBox::warning(this, tr("Game files"), tr("Can't reopen the game files (%1): choose them again.").arg(error));
            });
        }
    }
    // widgets
    textSpeed->setCurrentIndex(
        std::max(0, textSpeed->findData(QString::fromStdString(Gen2::toJson(visible)["textspeed"].get<std::string>()))));
    sound->setCurrentIndex(visible.stereo ? 1 : 0);
    frame->setValue(visible.frame);
    roamers->setCurrentIndex(static_cast<int>(visible.raikou) + static_cast<int>(visible.entei));
    swarm->setChecked(visible.swarm);
    accuracyBox->setCurrentIndex(accuracy == 2 ? 1 : 0);
    {
        QString keep = chosenLang;
        languageBox->setCurrentIndex(std::max(0, languageBox->findData(keep)));
        chosenLang = keep;
    }
    applyPackStandard();
    timerMsBox->setValue(timerMs);
    playTimeEdit->setText(playTime);
    if (!huntAttempts.empty())
    {
        huntMoved->setValue(-huntAttempts.back().timerMoved);
    }
    // calibration result: recompute from the cached grids when complete (fast)
    calResult.reset();
    plan.reset();
    if (!files && !packDir.isEmpty() && reloadPack()) // PokeFinderPlus: no ROM, the pack's plan and grids (no computing)
    {
        plan = pack->plan;
        plan->lang = pack->lang;
        seedCache(calCache, pack->cal);
        if (j.contains("calibration_result") && calAttempts.size() >= static_cast<std::size_t>(MIN_ATT)
            && calibrationTodo(*plan, visible, calAttempts, accuracy, calCache) == 0)
        {
            auto r = calibrate(nullptr, *plan, visible, calAttempts, accuracy, timerMs, calCache);
            if (r.complete)
            {
                calResult = r;
                m1 = ruleM1(visible, calAttempts, accuracy, calCache, pack->flag);
            }
        }
        if (fsDone.empty())
        {
            applyPackPlans();
        }
        updatePhases();
    }
    if (files)
    {
        RomPtr rom = files->rom;
        Visible vis = visible;
        std::string lang = files->lang();
        auto planOut = std::make_shared<std::optional<Plan>>();
        auto calOut = std::make_shared<std::optional<CalOutcome>>();
        auto cache = std::make_shared<GridCache>(calCache);
        auto att = calAttempts;
        int acc = accuracy, tms = timerMs;
        bool wantCal = j.contains("calibration_result");
        QTimer::singleShot(0, this, [=, this] {
            run(
                tr("Reopening the session"),
                [=](const Progress &pr, const Cancel *c) {
                    Plan p = discover(rom, toolSave(vis, 2), chipRtc(hm(PLAN_INGAME), 0));
                    p.lang = lang;
                    *planOut = p;
                    if (wantCal && att.size() >= static_cast<std::size_t>(MIN_ATT) && calibrationTodo(p, vis, att, acc, *cache) == 0)
                    {
                        *calOut = calibrate(rom, p, vis, att, acc, tms, *cache, 0, pr, c);
                    }
                },
                [=, this] {
                    plan = *planOut;
                    if (*calOut && (*calOut)->complete)
                    {
                        calResult = *calOut;
                        if (reloadPack())
                        {
                            m1 = ruleM1(visible, calAttempts, accuracy, calCache, pack->flag);
                        }
                    }
                    if (fsDone.empty())
                    {
                        applyPackPlans(); // plans 1 / 2 came from the pack (no fsearch jobs in the session)
                    }
                    updatePhases();
                    refresh();
                });
        });
    }
}

void Celebi2::save()
{
    if (sessionPath.isEmpty())
    {
        return;
    }
    QString tmp = sessionPath + ".tmp";
    {
        std::ofstream o(tmp.toStdString());
        o << toJson().dump(1);
    }
    QFile::remove(sessionPath);
    QFile::rename(tmp, sessionPath);
}

bool Celebi2::load(const QString &path)
{
    std::ifstream in(path.toStdString());
    json j;
    try
    {
        j = json::parse(in);
    } catch (...)
    {
        return false;
    }
    sessionPath = path;
    calCache = loadGrids((basePath() + ".cal.grids").toStdString());
    switchCache = loadGrids((basePath() + ".switch.grids").toStdString());
    try
    {
        fromJson(j);
    } catch (const std::exception &e)
    {
        QMessageBox::warning(this, tr("Session"), tr("This session file is damaged (%1).").arg(e.what()));
        return false;
    }
    return true;
}

void Celebi2::openSession()
{
    if (busy())
    {
        return;
    }
    QString p = QFileDialog::getOpenFileName(this, tr("Open a Celebi session"),
                                             QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/Gen2", "JSON (*.json)");
    if (p.isEmpty())
    {
        return;
    }
    save();
    load(p);
    refresh();
}

void Celebi2::newSession()
{
    if (busy())
    {
        return;
    }
    QString p = QFileDialog::getSaveFileName(this, tr("New Celebi session"),
                                             QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/Gen2/celebi-"
                                                 + QDateTime::currentDateTime().toString("yyyyMMdd-HHmm") + ".json",
                                             "JSON (*.json)");
    if (p.isEmpty())
    {
        return;
    }
    save();
    sessionPath = p;
    calAttempts.clear();
    huntAttempts.clear();
    carryBase = {};
    resetSecond = 20;
    resetAdvice = 0;
    history = json::array();
    session = Session();
    clearAfterOptions();
    genPlan->setCurrentIndex(0);
    save();
    refresh();
    tabs->setCurrentIndex(0);
}

void Celebi2::exportSession()
{
    QString p = QFileDialog::getSaveFileName(this, tr("Export for a report"), QDir::homePath() + "/celebi-report.json", "JSON (*.json)");
    if (p.isEmpty())
    {
        return;
    }
    json j = toJson();
    if (j.contains("files"))
    {
        j["files"].erase("paths");
    }
    j.erase("fsearch_jobs");
    json pl = json::array();
    for (const auto &h : { plan1, plan2 })
    {
        if (h)
        {
            pl.push_back(Gen2::toJson(*h));
        }
    }
    j["plans"] = pl;
    if (files)
    {
        j["files"]["rom_sha1"] = sha1Hex(*files->rom);
    }
    std::ofstream(p.toStdString()) << j.dump(1); // no game files, no file paths
}

// ====================================================================== display

void Celebi2::refresh()
{
    bool b = busy();
    progress->setVisible(b);
    cancel->setVisible(b);
    if (!files)
    {
        filesLabel->setText(packDir.isEmpty() ? tr("None") : tr("Not Needed"));
    }
    else
    {
        QString t = files->known ? QString::fromStdString(files->known->label()) : tr("Unknown ROM");
        if (files->kind == "cia")
        {
            t += tr(" (CIA)");
        }
        if (!files->titleCheck.empty())
        {
            t += " · " + QString::fromStdString(files->titleCheck);
        }
        filesLabel->setText(t);
    }
    packLabel->setText(packDir.isEmpty()                     ? tr("None")
                           : !pack && !packProblem.isEmpty() ? tr("%1 (Not Used)").arg(QDir(packDir).dirName())
                                                             : QDir(packDir).dirName());
    for (auto *w : std::initializer_list<QWidget *> { generate, calAdd, calRemove, calRun, calNewRound, huntResave, huntRecal })
    {
        w->setEnabled(!b);
    }
    refreshGenerator();
    refreshCal();
    refreshHunt();
}

void Celebi2::refreshGenerator()
{
    int which = genPlan->currentIndex();
    fillPhases(phaseModel, phases[which]);
    resort(phaseTable, phaseModel);
    send->setEnabled(!busy() && !phases[which].empty());
    for (auto *l : { infoKenji, infoCarry, infoRule, infoTimer, infoHunt, infoPresses, infoGrids })
    {
        l->clear();
    }
    int cal = timerMs; // what Send passes (sendPhases)
    if (which > 0 && session.X && !session.needsCalibration)
    {
        cal = timerFor(timerMs, *session.X, -huntMoved->value());
    }
    if (!phases[which].empty())
    {
        infoTimer->setText(tr("%1 ms").arg(cal));
    }
    if (which == 0 && plan)
    {
        infoPresses->setText(QString("+0 / +0 / %1").arg(CAL_FINAL));
    }
    else if (const auto &h = which == 1 ? plan1 : plan2; which > 0 && h)
    {
        infoPresses->setText(QString("%1 / %2 / %3").arg(signedInt(h->d6), signedInt(h->dyes)).arg(h->final));
    }
    if (setup && calResult && calResult->state == CalState::Accepted)
    {
        char rule = calResult->band ? calResult->band->rule : 'A';
        infoKenji->setText(setup->kenji == 0 ? "0" : setup->kenji == 1 ? "1" : "≥2");
        infoCarry->setText(QString::number(setup->k));
        infoRule->setText(rule == 'A' ? tr("A (%1)").arg(resetText()) : tr("B (right after the minute changes)"));
        // PokeFinderPlus: the hunt window. Plans are the same at any hour 00-03 for a carry class (FR hunt 2026-11-30); with no
        // minute carry, minutes from noMinuteCarryFrom keep the class; with one, stay at the calibration's hour and minutes.
        auto from = noMinuteCarryFrom(*calResult, calAttempts);
        QString mm = from ? QString::number(*from).rightJustified(2, '0') : QString();
        QString hh = QString::number(setup->hour).rightJustified(2, '0');
        infoHunt->setText(!from                  ? tr("%1:xx, around :%2").arg(hh, QString::number(setup->minute).rightJustified(2, '0'))
                              : setup->hour <= 3 ? tr("00:00–03:59, :%1–:59").arg(mm)
                                                 : tr("%1:%2–%1:59").arg(hh, mm));
    }
    if (plan1 && plan2)
    {
        int left = switchTodo(accuracy, switchCache);
        infoGrids->setText(left ? tr("%1 / 600 Left").arg(left) : tr("Ready"));
    }
    else if (!fsDone.empty())
    {
        int total = static_cast<int>(fsJobs(plan ? *plan : Plan {}, { setup ? setup->rtc : Rtc {} }).size());
        infoGrids->setText(tr("Plan Search %1 / %2").arg(fsDone.size()).arg(total));
    }
}

void Celebi2::refreshCal()
{
    auto fits = calFits();
    auto line = calResetLine(fits);
    int resetLines = static_cast<int>(std::count(line.begin(), line.end(), true));
    int misfits = static_cast<int>(std::count(fits.begin(), fits.end(), false)) - resetLines;
    calModel->removeRows(0, calModel->rowCount());
    for (int i = 0; i < static_cast<int>(calAttempts.size()); i++)
    {
        const auto &a = calAttempts[i];
        // Best Fit: the attempt at the calibration's fit (Yes, at another offset "X+1", or No); Any Fit: No when no Celebi of
        // the calibration grids fits it at any offset or class (attemptsFit), the attempts to remove (Victor, 2026-12-01)
        QString best;
        if (calResult && i < static_cast<int>(calResult->verdict.best.errorNote.size()))
        {
            const std::string &n = calResult->verdict.best.errorNote[i];
            best = n.empty() ? tr("Yes") : n == "none" ? tr("No") : QString::fromStdString(n);
        }
        QString any = line[i] ? tr("Reset") : !fits[i] ? QString() : *fits[i] ? tr("Yes") : tr("No");
        QList<QStandardItem *> row = { cell(QString::fromStdString(a.ingame), hm(a.ingame)), cell(QString(QChar(a.reset))) };
        for (int v : a.stats)
        {
            row << cell(QString::number(v), v);
        }
        row << cell(best) << cell(any);
        row[0]->setData(i, Qt::UserRole + 1);
        calModel->appendRow(row);
    }
    resort(calTable, calModel);

    int N = static_cast<int>(calAttempts.size());
    QStringList p;
    if (!plan)
    {
        // nothing yet: Generate first
    }
    else if (!calResult)
    {
        int todo = files ? calibrationTodo(*plan, visible, calAttempts, accuracy, calCache) : 0;
        if (N < MIN_ATT)
        {
            p << tr("%1 / %2 attempts.").arg(N).arg(MIN_ATT);
        }
        else if (todo > 0)
        {
            p << tr("%1 grid jobs to compute (about %2 min).")
                     .arg(todo)
                     .arg(std::max(1, todo * 13 / std::max(1, QThread::idealThreadCount()) / 60 + 1)); // ~13 s per job per thread
        }
    }
    else
    {
        const auto &r = *calResult;
        const Fit &best = r.verdict.best;
        switch (r.state)
        {
        case CalState::Accepted:
        {
            QString head = tr("Accepted: %1 / %2 explained · Kenji Class %3 · Timer %4")
                               .arg(best.explained)
                               .arg(N)
                               .arg(best.kenji == 0 ? "0" : best.kenji == 1 ? "1" : "≥2", signedMs(timerFor(0, best.X)));
            if (r.band)
            {
                head += tr(" · Reset %1").arg(QChar(r.band->rule));
            }
            p << head + ".";
            // the reset-band lines only for a conclusive calibration (Victor, 2026-12-01)
            if (r.band && r.band->confirm)
            {
                p << tr("Next: 2 attempts with Reset B (reset right after the Pokégear minute changes), then Calibrate.");
            }
            else if (r.band && r.band->more)
            {
                p << tr("Next: reset band unclear, 2 more attempts (same reset moment), then Calibrate.");
            }
            else if (setup)
            {
                p << tr("Next: set your PokeTimerPlus calibration to %1 ms (%2 %3), then hunt Plan 1.")
                         .arg(timerFor(timerMs, best.X))
                         .arg(timerMs)
                         .arg(signedMs(timerFor(0, best.X)));
            }
            break;
        }
        case CalState::NeedMore:
            p << tr("%1 / %2 attempts.").arg(N).arg(MIN_ATT);
            break;
        case CalState::AddTwo:
            p << tr("Not conclusive: add 2 attempts (same timer, same in-game hour), then Calibrate.");
            break;
        case CalState::ShiftTimer:
            // the attempts that fit nothing come first: without them the round may be conclusive (Victor, 2026-12-01)
            p << (misfits || resetLines ? tr("Not conclusive.")
                                        : tr("Not conclusive: New Round (timer %1, %2 new attempts). If this repeats, check Settings.")
                                              .arg(signedMs(framesToMs(SHIFT)))
                                              .arg(MIN_ATT));
            break;
        }
        if (resetLines && r.state != CalState::Accepted)
        {
            p << tr("%n attempt(s) fit a clock your plans don't cover (Any Fit: Reset): remove them, reset %1 from now on, and "
                    "calibrate again.",
                    "", resetLines)
                     .arg(resetText());
        }
        if (misfits && r.state != CalState::Accepted)
        {
            p << (misfits >= 3 ? tr("%1 attempts fit no Celebi (Any Fit: No): remove them and calibrate again. If new ones do the "
                                    "same, check Settings and that the timer starts on the Reset confirm.")
                                     .arg(misfits)
                               : tr("%n attempt(s) fit no Celebi (Any Fit: No): remove them and calibrate again.", "", misfits));
        }
        if (m1 && m1->fires)
        {
            p.prepend(tr("Save once in game, then calibrate again (clock past day 140: %1 of %2 explained, %3 normally).")
                          .arg(m1->flag)
                          .arg(m1->N)
                          .arg(m1->normal));
        }
    }
    if (resetAdvice > 0 && plan)
    {
        p.prepend(tr("Reset %1.").arg(resetText())); // the tool moved the reset second (two-carry attempts)
    }
    calText->setText(p.join("\n"));
}

void Celebi2::refreshHunt()
{
    huntModel->removeRows(0, huntModel->rowCount());
    for (int i = 0; i < static_cast<int>(huntAttempts.size()); i++)
    {
        const auto &a = huntAttempts[i];
        QList<QStandardItem *> row = { cell(QString::number(a.plan), a.plan) };
        for (int v : a.stats)
        {
            row << cell(QString::number(v), v);
        }
        row << cell(signedInt(-a.timerMoved), -a.timerMoved) << cell(shinyStats(a.stats) ? tr("Shiny") : QString());
        row[0]->setData(i, Qt::UserRole + 1);
        huntModel->appendRow(row);
    }
    resort(huntTable, huntModel);

    QStringList p;
    if (!plan1 || !plan2)
    {
        // no plans yet
    }
    else if (session.needsCalibration)
    {
        p << tr("Next: 6 new calibration attempts."); // the plans stay until the new calibration replaces them
    }
    else if (switchTodo(accuracy, switchCache) > 0)
    {
        p << (busy() ? tr("Hunt Plan 1: the advice comes when the grids are ready.")
                     : tr("Hunt Plan 1. The advice grids aren't computing: Generate on Plan 1."));
    }
    else if (huntAttempts.empty())
    {
        p << tr("Next: hunt Plan 1.");
    }
    else
    {
        auto adv = huntAdvice(switchCache, *plan1, *plan2, accuracy, huntAttempts);
        if (adv.recalibrate)
        {
            p << tr("Recalibrate: 2 of your last 3 attempts fit no frame within 2 frames of the timer (the calibration is likely off). "
                    "Click Recalibrate and make new calibration attempts (same save).");
        }
        else
        {
            if (adv.move)
            {
                int c = huntAttempts.back().timerMoved, add = -adv.move; // core frames late -> frames added to the timer
                p << tr("Move your timer %1 frame(s) (%2) and keep hunting; Timer Moved is now %3.")
                         .arg(signedInt(add), signedMs(framesToMs(add)), signedInt(-(c + adv.move)));
                huntMoved->setValue(-(c + adv.move));
            }
            QString what = QString::fromStdString(adv.advice);
            QString next = what == "stay on plan 1" ? tr("hunt Plan 1")
                : what == "stay on plan 2"          ? tr("hunt Plan 2")
                : what == "switch to plan 2"        ? tr("switch to Plan 2 (Generator: its phases)")
                : what == "re-save"                 ? tr("re-save at the shrine (same spot), then click Re-save")
                                                    : what;
            p << tr("Next: %1.").arg(next);
            huntPlan->setCurrentIndex(what == "switch to plan 2" || what == "stay on plan 2" ? 1 : 0);
        }
        if (session.resaves >= 2)
        {
            p << resaveHint();
        }
    }
    if (auto e = carryNow(); e && e->attempts > 0 && setup)
    {
        auto pr = e->posterior();
        int best = static_cast<int>(std::max_element(pr.begin(), pr.end()) - pr.begin());
        p << (best == setup->k && pr[best] > K_THETA
                  ? tr("Carry class %1, the one you're hunting (probability %2).").arg(best).arg(pr[best], 0, 'f', 3)
                  : tr("Carry class not settled: most likely %1 (probability %2), hunting %3.")
                        .arg(best)
                        .arg(pr[best], 0, 'f', 2)
                        .arg(setup->k));
    }
    huntText->setText(p.join("\n"));
}
