#!/usr/bin/env python3
"""PokeFinderPlus: new file. Live check of the Gen 7 needle -> seed service (odanado's rng-api, used by Gen 7 windows).

Sends each probe of Test/Gen7/seedapi7_probes.json and checks the service returns the expected seed (and shift).
Exit 0 = the service answers correctly; 1 = it doesn't (down, changed or wrong): then players need a local seed table.

    python3 Tools/check_seed_api.py [--base URL] [--probes FILE]
"""
import argparse
import json
import pathlib
import sys
import urllib.error
import urllib.request

ROOT = pathlib.Path(__file__).resolve().parent.parent
DEFAULT_BASE = "https://rng-api.odanado.com"


def url(base, probe):
    path = ("/sm" if probe["game"] == "sm" else "/usm") + "/sfmt/seed" + ("/id" if probe["screen"] == "name" else "")
    return f"{base.rstrip('/')}{path}?needle={','.join(str(n) for n in probe['needles'])}"


def check(base, probe):
    u = url(base, probe)
    try:
        with urllib.request.urlopen(u, timeout=20) as r:
            body = json.load(r)
    except (urllib.error.URLError, TimeoutError, json.JSONDecodeError) as e:
        return False, f"{u}: no answer ({e})"
    for res in body.get("results", []):
        if str(res.get("seed", "")).lower() == probe["seed"] and (probe["screen"] == "continue" or res.get("add", probe["add"]) == probe["add"]):
            return True, f"{u}: {probe['seed']} OK"
    return False, f"{u}: expected seed {probe['seed']} add {probe['add']}, got {body}"


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--base", default=DEFAULT_BASE)
    ap.add_argument("--probes", default=str(ROOT / "Test/Gen7/seedapi7_probes.json"))
    a = ap.parse_args()
    probes = json.loads(pathlib.Path(a.probes).read_text())["probes"]
    ok = True
    for p in probes:
        good, msg = check(a.base, p)
        print(("OK   " if good else "FAIL ") + msg)
        ok &= good
    if not ok:
        print("\nThe Gen 7 seed service does not answer correctly. Gen 7 players need a local seed table "
              "(plan: Pokemon/Docs/Research/gen7-sm-usum-rng/needle-seed-RESULTS.md).")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
