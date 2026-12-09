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
 * Modified 2026-12-09 by Vict0rious7 for PokeFinderPlus (unofficial fork): the Poke*Plus Settings dialog (PokePlusUi).
 * The base form's rows move into it (Theme first, Profiles Path last) and are saved on OK, with the same keys; the
 * theme applies at once, a new language still asks for a restart.
 */

#include "Settings.hpp"
#include "ui_Settings.h"
#include <Core/Parents/ProfileLoader.hpp>
#include <PokePlusUi/Palette.hpp> // PokeFinderPlus
#include <QApplication>
#include <QFileDialog>
#include <QFormLayout> // PokeFinderPlus
#include <QHBoxLayout> // PokeFinderPlus
#include <QHeaderView>
#include <QMessageBox>
#include <QProcess>
#include <QSettings>
#include <QThread>

// PokeFinderPlus: the theme is the base "style" setting (auto / dark / light)
Settings::Settings(QWidget *parent) :
    PokePlus::SettingsDialog(QSettings().value("settings/style").toString(), QString(), parent), ui(new Ui::Settings)
{
    // PokeFinderPlus: the base form builds the rows in a hidden holder, then they move into the dialog
    auto *holder = new QWidget(this);
    ui->setupUi(holder);
    holder->hide();
    setAttribute(Qt::WA_QuitOnClose, false);
    setAttribute(Qt::WA_DeleteOnClose);

    QSettings setting;
    setting.beginGroup("settings");

    // Language
    QString language = setting.value("locale").toString();
    QStringList languages = { "zh", "en", "fr", "de", "it", "ja", "ko", "es" };
    for (int i = 0; i < languages.size(); i++)
    {
        const QString &lang = languages[i];
        ui->comboBoxLanguage->setItemData(i, lang);
        if (language == lang)
        {
            ui->comboBoxLanguage->setCurrentIndex(i);
        }
    }

    // Profiles
    QString profile = setting.value("profiles").toString();
    ui->lineEditProfiles->setText(profile);

    // Table header size
    auto size = setting.value("headerSize").value<QHeaderView::ResizeMode>();
    std::array<QHeaderView::ResizeMode, 2> sizes = { QHeaderView::ResizeToContents, QHeaderView::Stretch };
    for (int i = 0; i < sizes.size(); i++)
    {
        auto s = sizes[i];
        ui->comboBoxTableHeaderSize->setItemData(i, s);
        if (size == s)
        {
            ui->comboBoxTableHeaderSize->setCurrentIndex(i);
        }
    }

    // Threads
    int threads = setting.value("threads").toInt();
    for (int i = 1; i <= QThread::idealThreadCount(); i++)
    {
        ui->comboBoxThreads->addItem(QString::number(i), i);
        if (i == threads)
        {
            ui->comboBoxThreads->setCurrentIndex(i - 1);
        }
    }

    setting.endGroup();

    // PokeFinderPlus: rows after Theme, in the base order without Style; Profiles Path last
    addRow(ui->labelLanguage->text(), ui->comboBoxLanguage);
    addRow(ui->labelTableHeaderSize->text(), ui->comboBoxTableHeaderSize);
    addRow(ui->labelThreads->text(), ui->comboBoxThreads);
    auto *profiles = new QWidget;
    auto *profilesRow = new QHBoxLayout(profiles);
    profilesRow->setContentsMargins(0, 0, 0, 0);
    profilesRow->addWidget(ui->lineEditProfiles, 1);
    profilesRow->addWidget(ui->pushButtonProfile);
    ui->lineEditProfiles->setMinimumWidth(220);
    ui->pushButtonProfile->setText(tr("Change…")); // opens a file dialog
    addRow(ui->labelProfiles->text(), profiles);

    connect(ui->pushButtonProfile, &QPushButton::clicked, this, &Settings::changeProfiles);

    if (setting.contains("settingsForm/geometry"))
    {
        this->restoreGeometry(setting.value("settingsForm/geometry").toByteArray());
    }
}

Settings::~Settings()
{
    QSettings setting;
    setting.setValue("settingsForm/geometry", this->saveGeometry());

    delete ui;
}

void Settings::accept()
{
    // PokeFinderPlus: what the base form saved on each change, saved on OK
    QSettings setting;
    setting.beginGroup("settings");
    if (setting.value("style").toString() != theme())
    {
        setting.setValue("style", theme());
        PokePlus::applyTheme(theme());
    }
    setting.setValue("headerSize", ui->comboBoxTableHeaderSize->currentData());
    setting.setValue("threads", ui->comboBoxThreads->currentData().toInt());

    QString fileName = ui->lineEditProfiles->text();
    if (setting.value("profiles").toString() != fileName)
    {
        setting.setValue("profiles", fileName);
        ProfileLoader::init(fileName.toStdWString());
    }

    QString language = ui->comboBoxLanguage->currentData().toString();
    bool restart = false;
    if (setting.value("locale").toString() != language)
    {
        setting.setValue("locale", language);

        QMessageBox msg(QMessageBox::Question, tr("Language update"), tr("Restart for changes to take effect. Restart now?"),
                        QMessageBox::Yes | QMessageBox::No);
        restart = msg.exec() == QMessageBox::Yes;
    }
    setting.endGroup();

    PokePlus::SettingsDialog::accept();
    if (restart)
    {
        QProcess::startDetached(QApplication::applicationFilePath());
        QApplication::quit();
    }
}

void Settings::changeProfiles()
{
    QString fileName = QFileDialog::getSaveFileName(this, "Select Profile json", QDir::currentPath(), "json (*.json)");
    if (!fileName.isEmpty())
    {
        if (!QFile::exists(fileName))
        {
            QFile f(fileName);
            if (!f.open(QIODevice::WriteOnly))
            {
                QMessageBox msg(QMessageBox::Information, tr("Profile File"), tr("There was a problem creating the file"));
                msg.exec();
                return;
            }
        }

        ui->lineEditProfiles->setText(fileName); // PokeFinderPlus: saved on OK
    }
}
