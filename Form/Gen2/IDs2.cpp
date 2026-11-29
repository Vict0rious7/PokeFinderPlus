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
 * PokeFinderPlus: new file. Gen 2 trainer IDs (Crystal VC), see IDs2.hpp.
 */

#include "IDs2.hpp"
#include <Form/Controls/TableView.hpp>
#include <Form/Controls/TextBox.hpp>
#include <QCheckBox>
#include <QComboBox>
#include <QFile>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QSettings>
#include <QSpinBox>
#include <QStandardItemModel>
#include <QTabWidget>
#include <QVBoxLayout>
#include <algorithm>

static void initTidResource()
{
    Q_INIT_RESOURCE(tid); // Form/Gen2/tid.qrc (big resource in a static library)
}

namespace
{
    using Gen2::TidPrecision;
    using Gen2::TidSetting;
    using Gen2::TidTables;

    QString typeText(TidPrecision p)
    {
        switch (p)
        {
        case TidPrecision::NewGameOnly:
            return QObject::tr("Hold A");
        case TidPrecision::WideWindow:
            return QObject::tr("Window");
        case TidPrecision::NarrowWindow:
            return QObject::tr("Narrow Window");
        default:
            return QObject::tr("Exact Frame");
        }
    }

    /// First press column: "Hold A" (from the Reset), the window "595-614" or the exact frame
    QString firstPressText(const TidSetting &s)
    {
        if (s.kind == 0)
        {
            return QObject::tr("Hold A");
        }
        return s.kind == 1 ? QString("%1-%2").arg(s.first).arg(s.last) : QString::number(s.first);
    }

    QString tidText(std::uint16_t tid)
    {
        return QString("%1").arg(tid, 5, 10, QChar('0'));
    }

    /// PokeTimerPlus phases, as typed in the timer: "533 / 242"
    QString phasesText(const TidSetting &s, std::uint32_t poll)
    {
        QStringList out;
        for (int p : TidTables::phases(s, poll))
        {
            out << QString::number(p);
        }
        return out.join(" / ");
    }

    QStandardItem *item(const QString &text, const QVariant &sort)
    {
        auto *i = new QStandardItem(text);
        i->setData(sort, Qt::UserRole);
        i->setEditable(false);
        return i;
    }

    TableView *table(QStandardItemModel *model, const QString &name)
    {
        model->setSortRole(Qt::UserRole);
        auto *view = new TableView;
        view->setObjectName(name);
        view->setModel(model);
        view->setSortingEnabled(true);
        view->horizontalHeader()->setSortIndicator(-1, Qt::AscendingOrder);
        view->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        return view;
    }
}

const Gen2::TidTables &IDs2::tables()
{
    static Gen2::TidTables t = [] {
        Gen2::TidTables out;
        initTidResource();
        QFile f(":/gen2/tid_tables.bin");
        if (f.open(QIODevice::ReadOnly))
        {
            QByteArray b = f.readAll();
            out.load(reinterpret_cast<const std::uint8_t *>(b.constData()), static_cast<std::size_t>(b.size()));
        }
        return out;
    }();
    return t;
}

IDs2::IDs2(QWidget *parent) : QWidget(parent)
{
    setAttribute(Qt::WA_QuitOnClose, false);
    setAttribute(Qt::WA_DeleteOnClose);
    setWindowTitle(tr("Gen 2 TID"));

    auto *layout = new QVBoxLayout(this);
    auto *top = new QHBoxLayout;
    language = new QComboBox;
    language->setObjectName("comboBoxLanguage");
    const std::pair<const char *, QString> langs[] = { { "en", tr("English") }, { "fr", tr("French") },  { "de", tr("German") },
                                                       { "it", tr("Italian") }, { "es", tr("Spanish") }, { "jp", tr("Japanese") } };
    for (const auto &[code, name] : langs)
    {
        language->addItem(name, QString(code));
    }
    language->setCurrentIndex(std::max(0, language->findData(QSettings().value("gen2Tid/language", "en").toString())));
    top->addWidget(new QLabel(tr("Crystal (3DS VC)")));
    top->addWidget(language);
    top->addStretch();
    layout->addLayout(top);

    auto *body = new QHBoxLayout;
    layout->addLayout(body, 1);
    auto *tabs = new QTabWidget;
    tabs->setObjectName("tabWidgetIDs2");
    body->addWidget(tabs, 3);

    // ======== Searcher ========
    auto *searcherPage = new QWidget;
    auto *searcherLayout = new QGridLayout(searcherPage);
    auto *searcherInfo = new QGroupBox(tr("RNG Info"));
    auto *searcherInfoLayout = new QGridLayout(searcherInfo);
    maxTime = new QSpinBox;
    maxTime->setObjectName("spinBoxMaxTime");
    maxTime->setRange(1, 60);
    maxTime->setValue(60);
    maxTime->setSuffix(tr(" min"));
    searcherInfoLayout->addWidget(new QLabel(tr("Max Time")), 0, 0);
    searcherInfoLayout->addWidget(maxTime, 0, 1);
    for (int i = 0; i < 4; i++)
    {
        type[i] = new QCheckBox(typeText(static_cast<TidPrecision>(i)));
        type[i]->setObjectName(QString("checkBoxType%1").arg(i));
        type[i]->setChecked(true);
        searcherInfoLayout->addWidget(type[i], 1 + i / 2, i % 2);
    }
    auto *searcherFilters = new QGroupBox(tr("Filters"));
    auto *searcherFiltersLayout = new QGridLayout(searcherFilters);
    searchTids = new QLineEdit;
    searchTids->setObjectName("lineEditSearchTIDs");
    searcherFiltersLayout->addWidget(new QLabel(tr("TID")), 0, 0);
    searcherFiltersLayout->addWidget(searchTids, 0, 1);
    searcherFiltersLayout->setRowStretch(1, 1);
    search = new QPushButton(tr("Search"));
    search->setObjectName("pushButtonSearch");
    searcherInfoLayout->addWidget(search, 3, 0, 1, 2);
    searcherLayout->addWidget(searcherInfo, 0, 0);
    searcherLayout->addWidget(searcherFilters, 0, 1);
    searchModel = new QStandardItemModel(this);
    searchModel->setHorizontalHeaderLabels({ tr("TID"), tr("Type"), tr("First Press"), tr("NEW GAME"), tr("Phases"), tr("Time") });
    searchTable = table(searchModel, "tableViewSearcher");
    searcherLayout->addWidget(searchTable, 1, 0, 1, 2);
    searcherLayout->setRowStretch(1, 1);

    // ======== Generator ========
    auto *generatorPage = new QWidget;
    auto *generatorLayout = new QGridLayout(generatorPage);
    auto *generatorInfo = new QGroupBox(tr("RNG Info"));
    auto *generatorInfoLayout = new QGridLayout(generatorInfo);
    firstPress = new QComboBox;
    firstPress->setObjectName("comboBoxFirstPress");
    frame = new QSpinBox;
    frame->setObjectName("spinBoxFrame");
    frame->setRange(219, 594);
    frame->setValue(400);
    initialFrame = new TextBox;
    initialFrame->setObjectName("textBoxInitialFrame");
    initialFrame->setValues(InputType::Advance32Bit);
    initialFrame->setText("0");
    maxFrame = new TextBox;
    maxFrame->setObjectName("textBoxMaxFrame");
    maxFrame->setValues(InputType::Advance32Bit);
    maxFrame->setText("3600");
    generatorInfoLayout->addWidget(new QLabel(tr("First Press")), 0, 0);
    generatorInfoLayout->addWidget(firstPress, 0, 1);
    generatorInfoLayout->addWidget(new QLabel(tr("Frame")), 1, 0);
    generatorInfoLayout->addWidget(frame, 1, 1);
    generatorInfoLayout->addWidget(new QLabel(tr("Initial Frame")), 2, 0);
    generatorInfoLayout->addWidget(initialFrame, 2, 1);
    generatorInfoLayout->addWidget(new QLabel(tr("Max Frame")), 3, 0);
    generatorInfoLayout->addWidget(maxFrame, 3, 1);
    auto *generatorFilters = new QGroupBox(tr("Filters"));
    auto *generatorFiltersLayout = new QGridLayout(generatorFilters);
    generateTids = new QLineEdit;
    generateTids->setObjectName("lineEditGenerateTIDs");
    generatorFiltersLayout->addWidget(new QLabel(tr("TID")), 0, 0);
    generatorFiltersLayout->addWidget(generateTids, 0, 1);
    generatorFiltersLayout->setRowStretch(1, 1);
    generate = new QPushButton(tr("Generate"));
    generate->setObjectName("pushButtonGenerate");
    generatorInfoLayout->addWidget(generate, 4, 0, 1, 2);
    generatorLayout->addWidget(generatorInfo, 0, 0);
    generatorLayout->addWidget(generatorFilters, 0, 1);
    generateModel = new QStandardItemModel(this);
    generateModel->setHorizontalHeaderLabels({ tr("NEW GAME"), tr("Phases"), tr("Time"), tr("TID") });
    generateTable = table(generateModel, "tableViewGenerator");
    generatorLayout->addWidget(generateTable, 1, 0, 1, 2);
    generatorLayout->setRowStretch(1, 1);
    tabs->addTab(generatorPage, tr("Generator")); // PokéFinder order: Generator, then Searcher
    tabs->addTab(searcherPage, tr("Searcher"));

    // ======== Frame Finder ========
    auto *finderSide = new QVBoxLayout;
    auto *finder = new QGroupBox(tr("Frame Finder"));
    auto *finderLayout = new QGridLayout(finder);
    obtainedTid = new TextBox;
    obtainedTid->setObjectName("textBoxObtainedTID");
    obtainedTid->setValues(InputType::TIDSID);
    plannedFirst = new TextBox;
    plannedFirst->setObjectName("textBoxPlannedFirst");
    plannedFirst->setValues(InputType::Advance32Bit);
    plannedFirst->setText("0");
    plannedNewGame = new TextBox;
    plannedNewGame->setObjectName("textBoxPlannedNewGame");
    plannedNewGame->setValues(InputType::Advance32Bit);
    maxOffset = new QSpinBox;
    maxOffset->setObjectName("spinBoxMaxOffset");
    maxOffset->setRange(0, 3000);
    maxOffset->setValue(60);
    find = new QPushButton(tr("Find"));
    find->setObjectName("pushButtonFind");
    finderLayout->addWidget(new QLabel(tr("TID Obtained")), 0, 0);
    finderLayout->addWidget(obtainedTid, 0, 1);
    finderLayout->addWidget(new QLabel(tr("First Press")), 1, 0);
    finderLayout->addWidget(plannedFirst, 1, 1);
    finderLayout->addWidget(new QLabel(tr("NEW GAME")), 2, 0);
    finderLayout->addWidget(plannedNewGame, 2, 1);
    finderLayout->addWidget(new QLabel(tr("Max Offset")), 3, 0);
    finderLayout->addWidget(maxOffset, 3, 1);
    finderLayout->addWidget(find, 4, 0, 1, 2);
    findModel = new QStandardItemModel(this);
    findModel->setHorizontalHeaderLabels({ tr("Type"), tr("First Press"), tr("NEW GAME"), tr("First Offset"), tr("NEW GAME Offset") });
    findTable = table(findModel, "tableViewFinder");
    findTable->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    findTable->horizontalHeader()->setStretchLastSection(true);
    finderSide->addWidget(finder);
    finderSide->addWidget(findTable, 1);
    body->addLayout(finderSide, 2);

    fillFirstPress();
    if (!tables().loaded())
    {
        search->setEnabled(false);
        generate->setEnabled(false);
        find->setEnabled(false);
    }

    connect(language, &QComboBox::currentIndexChanged, this, [this] {
        QSettings().setValue("gen2Tid/language", QString::fromStdString(lang()));
        searchModel->removeRows(0, searchModel->rowCount());
        generateModel->removeRows(0, generateModel->rowCount());
        findModel->removeRows(0, findModel->rowCount());
    });
    connect(firstPress, &QComboBox::currentIndexChanged, this, [this] { frame->setEnabled(firstPress->currentData().toInt() < 0); });
    connect(search, &QPushButton::clicked, this, &IDs2::runSearch);
    connect(generate, &QPushButton::clicked, this, &IDs2::runGenerate);
    connect(find, &QPushButton::clicked, this, &IDs2::runFind);

    resize(1100, 620);
}

IDs2::~IDs2() = default;

std::string IDs2::lang() const
{
    return language->currentData().toString().toStdString();
}

bool IDs2::parseTids(const QString &text, std::bitset<65536> &want) const
{
    want.reset();
    for (const QString &p : text.split(QRegularExpression("[,;\\s]+"), Qt::SkipEmptyParts))
    {
        bool ok = false;
        int v = p.toInt(&ok);
        if (!ok || v < 0 || v > 65535)
        {
            QMessageBox msg(QMessageBox::Warning, tr("Invalid TID"), tr("Enter TIDs from 0 to 65535."));
            msg.exec();
            return false;
        }
        want.set(v);
    }
    return true;
}

void IDs2::fillFirstPress()
{
    // the windows are the same in every language: S0 hold A from the Reset, S1-S11, then the exact frames
    const auto &all = tables().settings("en");
    for (const auto &s : all)
    {
        if (s.kind == 2)
        {
            break;
        }
        firstPress->addItem(s.kind == 0 ? tr("Hold A") : tr("Window %1").arg(firstPressText(s)), s.index);
    }
    firstPress->addItem(tr("Exact Frame"), -1);
    frame->setEnabled(false);
}

void IDs2::runSearch()
{
    std::bitset<65536> want;
    if (!parseTids(searchTids->text(), want) || want.none())
    {
        return;
    }
    unsigned types = 0;
    for (int i = 0; i < 4; i++)
    {
        types |= type[i]->isChecked() ? 1u << i : 0;
    }
    auto plans = tables().search(lang(), want, maxTime->value() * 60.0, types);

    searchModel->removeRows(0, searchModel->rowCount());
    searchTable->horizontalHeader()->setSortIndicator(-1, Qt::AscendingOrder); // easiest first, then time
    const auto &all = tables().settings(lang());
    for (const auto &p : plans)
    {
        const auto &s = all[p.setting];
        auto prec = s.precision();
        double time = TidTables::seconds(TidTables::aimFrame(p.poll));
        QList<QStandardItem *> row;
        row << item(tidText(p.tid), p.tid);
        row << item(typeText(prec), static_cast<qlonglong>(static_cast<int>(prec)) * 100000000LL + p.poll);
        row << item(firstPressText(s), s.kind == 0 ? 0 : static_cast<int>(s.first));
        row << item(QString("%1-%2").arg(p.poll - 3).arg(p.poll), p.poll);
        row << item(phasesText(s, p.poll), p.poll);
        row << item(QString::number(time, 'f', 3), time);
        searchModel->appendRow(row);
    }
}

void IDs2::runGenerate()
{
    std::bitset<65536> want;
    if (!parseTids(generateTids->text(), want))
    {
        return;
    }
    bool filtered = want.any();
    const auto &all = tables().settings(lang());
    int index = -1;
    int s = firstPress->currentData().toInt();
    for (std::size_t i = 0; i < all.size(); i++)
    {
        if ((s >= 0 && all[i].kind != 2 && all[i].index == s) || (s < 0 && all[i].kind == 2 && all[i].first == frame->value()))
        {
            index = static_cast<int>(i);
            break;
        }
    }
    generateModel->removeRows(0, generateModel->rowCount());
    generateTable->horizontalHeader()->setSortIndicator(-1, Qt::AscendingOrder);
    if (index < 0)
    {
        return;
    }
    // NEW GAME frame range: a poll p is listed when its press window p-3..p overlaps [initial, max]
    std::uint32_t lo = initialFrame->getUInt(), hi = maxFrame->getUInt();
    auto rows = tables().browse(lang(), static_cast<std::uint16_t>(index), TidTables::seconds(lo) - 1, TidTables::seconds(hi) + 1);
    for (const auto &r : rows)
    {
        if (r.poll < lo || r.poll - 3 > hi || (filtered && !want.test(r.tid)))
        {
            continue;
        }
        double time = TidTables::seconds(TidTables::aimFrame(r.poll));
        QList<QStandardItem *> row;
        row << item(QString("%1-%2").arg(r.poll - 3).arg(r.poll), r.poll);
        row << item(phasesText(all[index], r.poll), r.poll);
        row << item(QString::number(time, 'f', 3), time);
        row << item(tidText(r.tid), r.tid);
        generateModel->appendRow(row);
    }
}

void IDs2::runFind()
{
    const auto &all = tables().settings(lang());
    auto matches = tables().find(lang(), obtainedTid->getUShort(), plannedFirst->getUInt(), plannedNewGame->getUInt(),
                                 static_cast<std::uint32_t>(maxOffset->value()));
    findModel->removeRows(0, findModel->rowCount());
    findTable->horizontalHeader()->setSortIndicator(-1, Qt::AscendingOrder); // nearest first
    for (const auto &m : matches)
    {
        const auto &s = all[m.setting];
        QList<QStandardItem *> row;
        row << item(typeText(s.precision()), static_cast<int>(s.precision()));
        row << item(firstPressText(s), s.kind == 0 ? 0 : static_cast<int>(s.first));
        row << item(QString("%1-%2").arg(m.poll - 3).arg(m.poll), m.poll);
        row << item(QString("%1%2").arg(m.firstOffset > 0 ? "+" : "").arg(m.firstOffset), m.firstOffset);
        row << item(QString("%1%2").arg(m.newGameOffset > 0 ? "+" : "").arg(m.newGameOffset), m.newGameOffset);
        findModel->appendRow(row);
    }
}
