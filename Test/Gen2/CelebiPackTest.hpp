/*
 * PokeFinderPlus: new file. Checks Core/Gen2/CelebiPack: the loader accepts a pack of a known core and pipeline version and
 * refuses an unknown core, an unknown pipeline, a damaged file, another ROM and non-standard options (ROM-free, synthetic
 * pack); with POKEFINDERPLUS_GEN2_PACK=<pack dir> also the real pack (all variants load, every setup has its switch grids),
 * and with the title ROM the no-ROM phases table (Core/Resources/Gen2/celebi_phases.json) = the phases timer() computes.
 * POKEFINDERPLUS_GEN2_PHASES_OUT=<file> writes the table instead of checking it. timerDirection: the sign of the timer
 * correction, from Victor's two calibration rounds of 2026-12-01 on the FR pack; misfitAttempts: attemptsFit on round 1.
 * twoCarryClocks: the hour-00 two-carry clocks (CARRY2) and their jobs; twoCarryAttempts: round 1's misfits fit them (the pack's
 * twocarry.grids, and one grid recomputed from the title ROM).
 *
 * Copyright (C) 2026 Vict0rious7. GPL-3.0-or-later (see LICENSE).
 */

#ifndef CELEBIPACKTEST_HPP
#define CELEBIPACKTEST_HPP

#include <QObject>

class CelebiPackTest : public QObject
{
    Q_OBJECT
private slots:
    void loadAndRefuse();
    void variants();
    void realPack();
    void phasesTable();
    void timerDirection();
    void misfitAttempts();
    void twoCarryClocks();
    void twoCarryAttempts();
    void farmPack();
};

#endif // CELEBIPACKTEST_HPP
