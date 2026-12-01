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
 * PokeFinderPlus: new file. Gen 2: shiny GS Ball Celebi in Pokémon Crystal (3DS Virtual Console). The steps of SPEC v0.6
 * (game files and options, calibration, plans 1 and 2, the hunt with the switch rule, re-saves) in a base-style window:
 * Generator (setup, the phases of each plan), then Searcher (calibration and hunt attempts side by side).
 */

#ifndef CELEBI2_HPP
#define CELEBI2_HPP

#include <Core/Gen2/CelebiCarryCheck.hpp>
#include <Core/Gen2/CelebiPack.hpp>
#include <Core/Gen2/CelebiSession.hpp>
#include <Core/Gen2/CelebiTool.hpp>
#include <QWidget>
#include <array>
#include <atomic>
#include <functional>
#include <memory>
#include <optional>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QProgressBar;
class QPushButton;
class QSpinBox;
class QTabWidget;
class QStandardItemModel;
class QThread;
class TableView;

/**
 * @brief Shiny GS Ball Celebi (Crystal, 3DS Virtual Console): calibration, plans, hunt advice.
 */
class Celebi2 final : public QWidget
{
    Q_OBJECT
public:
    Celebi2(QWidget *parent = nullptr);
    ~Celebi2() override;

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    // ---- state (saved in the session file)
    QString sessionPath;
    QString filesKind; // rom (.gbc) or cia
    QString chosenLang; // the language set in Setup (fr, de, it, es, en; empty = not chosen)
    QStringList filePaths;
    std::optional<Gen2::GameFiles> files;
    Gen2::Visible visible;
    int accuracy = 3;
    int timerMs = 0; // PokeTimerPlus calibration, ms (moves with calibration rounds and timer advice)
    QString playTime;
    std::optional<Gen2::Plan> plan; // discovered for the language + options (not saved: ~3 s)
    std::vector<Gen2::Attempt> calAttempts;
    nlohmann::json history = nlohmann::json::array(); // earlier calibration rounds and hunts
    std::optional<Gen2::CalOutcome> calResult;
    Gen2::Session session;
    std::optional<Gen2::HuntSetup> setup;
    std::map<std::string, std::vector<Gen2::Hit>> fsDone;
    bool fsStopped = false;
    std::optional<Gen2::Hit> plan1, plan2;
    std::vector<Gen2::HuntAttempt> huntAttempts;
    Gen2::GridCache calCache, switchCache;
    std::array<std::vector<Gen2::TimerRow>, 3> phases; // calibration plan, plan 1, plan 2
    QString packDir; // standard-setup pack folder (optional; saved)
    std::optional<Gen2::Pack> pack; // loaded from packDir for the current options
    QString packProblem; // why the pack isn't used (empty when used or none chosen)
    std::optional<Gen2::M1Result> m1; // day-140 flag check of the last calibration (needs a pack)
    Gen2::CarryEvidence carryBase; // carry-class evidence of the hunt epochs before the current one (saved)
    std::optional<Gen2::CarryModels> carryModelsCache; // the current pack setup's carry-check models (not saved)
    std::string carryModelsKey;
    int resetSecond = 20; // PokeFinderPlus: reset this many seconds after the Pokégear minute changes (rule A; moved by the tool; saved)
    int resetAdvice = 0; // times the tool moved resetSecond (attempts on a two-carry clock: 20 -> 28 -> 12)

    // ---- worker
    QThread *worker = nullptr;
    std::shared_ptr<std::atomic<bool>> cancelFlag;
    std::shared_ptr<std::atomic<int>> progressDone, progressTotal;
    QString workName;

    // ---- widgets (as Form/Gen3/Static3.ui: Generator, then Searcher; the Searcher as Form/Gen4/IDs4.ui)
    QTabWidget *tabs;
    QProgressBar *progress;
    QPushButton *cancel;
    QComboBox *languageBox;

    // generator: RNG Info, Settings, Plan, the phases of the chosen plan
    QLabel *filesLabel;
    QLabel *packLabel;
    QSpinBox *timerMsBox;
    QComboBox *accuracyBox;
    QComboBox *genPlan; // Calibration, Plan 1, Plan 2
    QPushButton *generate, *send;
    QComboBox *textSpeed, *sound;
    QSpinBox *frame;
    QComboBox *roamers; // PokeFinderPlus: 0 / 1 / 2 roaming (1 = the packs' one-roamer variant, Entei only)
    QCheckBox *swarm;
    QLabel *packHoursLabel, *packHours; // the pack's in-game hours (attempts at 00:00-03:59)
    QLineEdit *playTimeEdit;
    QLabel *infoKenji, *infoCarry, *infoRule, *infoTimer, *infoHunt, *infoPresses, *infoGrids;
    QStandardItemModel *phaseModel;
    TableView *phaseTable;

    // searcher: calibration
    QSpinBox *calStats[6];
    QLineEdit *calTime;
    QComboBox *calReset;
    QPushButton *calAdd, *calRemove, *calRun, *calNewRound;
    QLabel *calText;
    QStandardItemModel *calModel;
    TableView *calTable;

    // searcher: hunt
    QComboBox *huntPlan;
    QSpinBox *huntStats[6];
    QSpinBox *huntMoved;
    QPushButton *huntAdd, *huntRemove, *huntResave, *huntRecal;
    QLabel *huntText;
    QStandardItemModel *huntModel;
    TableView *huntTable;

    // ---- building
    QWidget *generatorTab();
    QWidget *searcherTab();

    // ---- actions
    void loadFiles(const QString &kind);
    bool readFiles(const QString &kind, const QStringList &paths, QString &error);
    void readOptions();
    void startSession();
    void generateClicked(); // Generate: options and plan (Start), or the plan search / advice grids for plans 1 / 2
    void addCalAttempt();
    void removeCalAttempt();
    void runCalibration();
    void newCalRound();
    void runPlanSearch();
    void runSwitchGrids();
    void addHuntAttempt();
    void removeHuntAttempt();
    void resave();
    void recalibrate();
    void sendPhases(int which, bool copyOnly);
    void exportSession();
    void openSession();
    void newSession();
    void choosePack();

    // ---- helpers
    void run(const QString &name, std::function<void(const Gen2::Progress &, const Gen2::Cancel *)> work, std::function<void()> done);
    bool busy() const;
    QString filesProblem() const; // why Start is refused for these files (unknown ROM, language mismatch); empty if fine
    void refresh();
    void refreshCal();
    void refreshGenerator();
    void refreshHunt();
    std::vector<Gen2::TimerRow> phasesOf(int which) const;
    std::string gameLang() const; // the ROM's language, or the language chosen for a pack with no ROM
    void applyPackStandard(); // a pack folder chosen: its fixed options in the widgets, locked // 0 calibration plan, 1 plan 1, 2 plan 2
    const Gen2::CarryModels *carryModels(); // the current pack setup's carry-check models, or null (no pack / no carry-check file)
    std::optional<Gen2::CarryEvidence> carryNow(); // carryBase + the current hunt epoch, or none without models
    void carryEndEpoch(); // folds the current epoch into carryBase (before the hunt attempts are cleared)
    bool carrySwitch(); // after a hunt attempt: moves to the decided carry class's pack setup; true if it did
    void updatePhases();
    nlohmann::json toJson() const;
    void fromJson(const nlohmann::json &j);
    void save();
    bool load(const QString &path);
    QString basePath() const;
    void clearAfterOptions();
    bool reloadPack(); // loads packDir for the current options / files / plan; false (and packProblem) when it can't be used
    std::vector<std::optional<bool>> calFits(); // per calibration attempt: fits some Celebi in the calibration grids (attemptsFit)
    std::vector<bool> calResetLine(const std::vector<std::optional<bool>> &fits); // fits no grid but a hour-00 two-carry one
    QString resetText() const; // "about 20 s after the Pokégear minute changes"
    void applyPackPlans(); // plans 1 / 2 and their switch-rule grids from the pack for the hunt setup
};

#endif // CELEBI2_HPP
