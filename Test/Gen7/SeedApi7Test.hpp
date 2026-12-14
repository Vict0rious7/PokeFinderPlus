/*
 * Copyright (C) 2026 Vict0rious7. GPL-3.0-or-later (see LICENSE).
 *
 * PokeFinderPlus: new file. Gen 7 needle → seed service: URLs, reply parsing and the local check of every returned
 * seed, on the probes in Test/Gen7/seedapi7_probes.json (also used live by Tools/check_seed_api.py).
 */

#ifndef SEEDAPI7TEST_HPP
#define SEEDAPI7TEST_HPP

#include <QObject>

class SeedApi7Test : public QObject
{
    Q_OBJECT
private slots:
    void probesReproduce();
    void url();
    void parseOk();
    void parseWithoutAdd();
    void parseNoResult();
    void parseBadReply();
};

#endif // SEEDAPI7TEST_HPP
