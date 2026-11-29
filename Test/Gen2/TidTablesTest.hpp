/*
 * PokeFinderPlus: new file. Gen 2 TID tables (Core/Gen2/TidTables): the shipped file loads, gives the research tool's
 * values (golden TIDs per language from the Python tables, coverage, plan counts) and ranks plans as decided.
 *
 * Copyright (C) 2026 Vict0rious7. GPL-3.0-or-later (see LICENSE).
 */

#ifndef TIDTABLESTEST_HPP
#define TIDTABLESTEST_HPP

#include <QObject>

class TidTablesTest : public QObject
{
    Q_OBJECT
private slots:
    void loads();
    void rejectsBadFiles();
    void goldens_data();
    void goldens();
    void coverage_data();
    void coverage();
    void searchOrder();
    void pressWindow();
    void browse();
    void phases();
    void finder();
};

#endif // TIDTABLESTEST_HPP
