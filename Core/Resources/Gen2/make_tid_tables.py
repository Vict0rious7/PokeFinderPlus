# PokeFinderPlus (unofficial fork of PokeFinder): packs the Gen 2 VC trainer ID tables into tid_tables.bin.
# Inputs (research workspace, not in the repo): set60_<lang>_S<i>.json (S0-S11, 60 min of NEW GAME polls) and
# t2b/<lang>_<k>.json (exact first frames 219-594, 120 s), made with the VC-faithful core (gen_settings.py,
# gen_ext60.py, gen_tier2b.py; research doc gen2-vc-tid-RESULTS.md, 2026-11-29).
#
# Layout (little-endian): "PFT2", u32 version = 1, u32 nBlocks, nBlocks x (u32 count, u32 offset in u16 units),
# u32 nLangs, per language: char[4] code, u32 nEntries, nEntries x (u8 kind, u8 index, u16 first, u16 last, u32 p0,
# u32 block), then the u16 TIDs of every block. kind 0 = hold A from Reset (S0), 1 = intro window (S1-S11),
# 2 = exact frame. Identical tables are stored once.
import glob
import json
import struct
import sys

LANGS = ["fr", "de", "it", "es", "en", "jp"]
WIN = {0: (0, 218), 1: (595, 614), 2: (615, 680), 3: (810, 854), 4: (987, 1049), 5: (1220, 1282), 6: (1578, 1626),
       7: (1841, 1903), 8: (2038, 2100), 9: (2248, 2310), 10: (2416, 2478), 11: (2743, 2786)}


def main():
    blocks, index, langs = [], {}, []

    def block(tids):
        key = struct.pack("<%dH" % len(tids), *tids)
        if key not in index:
            index[key] = len(blocks)
            blocks.append(key)
        return index[key]

    for lang in LANGS:
        entries = []
        for i in range(12):
            d = json.load(open("set60_%s_S%d.json" % (lang, i)))
            assert not d["bad"] and min(d["tid"]) >= 0
            first, last = WIN[i]
            entries.append((0 if i == 0 else 1, i, first, last, d["p0"], block(d["tid"])))
        for fn in sorted(glob.glob("t2b/%s_*.json" % lang), key=lambda f: int(f.split("_")[-1][:-5])):
            d = json.load(open(fn))
            assert min(d["tid"]) >= 0
            entries.append((2, 0, d["k"], d["k"], d["p0"], block(d["tid"])))
        langs.append((lang, entries))

    out = bytearray(b"PFT2") + struct.pack("<II", 1, len(blocks))
    offset = 0
    for b in blocks:
        out += struct.pack("<II", len(b) // 2, offset)
        offset += len(b) // 2
    out += struct.pack("<I", len(langs))
    for lang, entries in langs:
        out += lang.encode().ljust(4, b"\0") + struct.pack("<I", len(entries))
        for e in entries:
            out += struct.pack("<BBHHII", *e)
    for b in blocks:
        out += b
    open(sys.argv[1] if len(sys.argv) > 1 else "tid_tables.bin", "wb").write(out)
    print("blocks", len(blocks), "bytes", len(out))


if __name__ == "__main__":
    main()
