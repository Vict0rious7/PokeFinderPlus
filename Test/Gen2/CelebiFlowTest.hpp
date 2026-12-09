/*
 * PokeFinderPlus: new file. Checks Core/Gen2/CelebiFlow (the release hunt logic). Needs a final-farm FR pack
 * (POKEFINDERPLUS_GEN2_PACK=<dir>, skipped without): Victor's FR calibration round 2 of 2026-11-30 (1,594 ms) is accepted by the
 * guarded early stop at 4 attempts, Kenji 1, hunt timer 1,527 ms (= the v0.6 tool's X +4 on 2026-12-01); a replay of the
 * events gives the same flow; peek never changes the state; misfit and re-save handling; stats only a shiny has end the night on
 * every attempt (calibration, hunt, after a recalibration); stats a non-shiny can share are an ordinary attempt. The full logic is gated
 * against the research simulator in runs/t56 (player for player), not here.
 *
 * Copyright (C) 2026 Vict0rious7. GPL-3.0-or-later (see LICENSE).
 */

#ifndef CELEBIFLOWTEST_HPP
#define CELEBIFLOWTEST_HPP

#include <QObject>

class CelebiFlowTest : public QObject
{
    Q_OBJECT
private slots:
    void victorRound2();
    void replayAndPeek();
    void shinyOnEveryAttempt();
};

#endif // CELEBIFLOWTEST_HPP
