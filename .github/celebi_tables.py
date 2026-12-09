# PokeFinderPlus: new file.
# The Gen 2 Celebi tables in CI. They are not in the repo (about 48 MB per language): CI downloads the zip pinned in
# .github/celebi-tables.env (a pre-release asset of PokeFinderPlus) and
#   unpack <zip> <sha256> <dir>   checks the zip's SHA-256, unpacks it into <dir> and writes CELEBI_TABLES_DIR (and
#                                 POKEFINDERPLUS_GEN2_PACK, for the pack tests, outside Windows) to $GITHUB_ENV;
#   check <path>...               fails unless each package (a .zip, a .tar.gz or a folder) holds celebi/<lang>/manifest.json
#                                 for every language of the tables.
# Only derived numbers and hashes are in the tables: never a ROM, save or .code.

import hashlib
import json
import os
import sys
import tarfile
import zipfile
from pathlib import Path


def langs(tables: Path) -> list[str]:
    found = sorted(p.parent.name for p in tables.glob("*/manifest.json"))
    if not found:
        sys.exit(f"::error::No <lang>/manifest.json in {tables}")
    return found


def unpack(archive: str, sha256: str, dest: str) -> None:
    digest = hashlib.sha256(Path(archive).read_bytes()).hexdigest()
    if digest != sha256.lower():
        sys.exit(f"::error::{archive}: SHA-256 {digest}, expected {sha256} (.github/celebi-tables.env)")
    out = Path(dest).resolve()
    with zipfile.ZipFile(archive) as z:
        for name in z.namelist():
            if name.startswith("/") or ".." in Path(name).parts:
                sys.exit(f"::error::{archive}: unsafe path {name}")
        z.extractall(out)
    found = langs(out)
    for lang in found:
        manifest = json.loads((out / lang / "manifest.json").read_text())
        if manifest.get("lang") != lang:
            sys.exit(f"::error::{lang}/manifest.json says lang {manifest.get('lang')!r}")
    print(f"Celebi tables {', '.join(found)} in {out.as_posix()}")
    env = os.environ.get("GITHUB_ENV")
    if env:
        with open(env, "a") as f:
            f.write(f"CELEBI_TABLES_DIR={out.as_posix()}\n")
            # the pack tests split this list on ':', which a Windows drive letter would break
            if os.name != "nt":
                f.write("POKEFINDERPLUS_GEN2_PACK=" + ":".join((out / l).as_posix() for l in found) + "\n")


def members(package: Path) -> list[str]:
    if package.is_dir():
        return [p.relative_to(package).as_posix() for p in package.rglob("*") if p.is_file()]
    if package.suffix == ".zip":
        with zipfile.ZipFile(package) as z:
            return z.namelist()
    with tarfile.open(package) as t:
        return t.getnames()


def check(packages: list[str]) -> None:
    expected = langs(Path(os.environ["CELEBI_TABLES_DIR"]))
    for package in packages:
        names = [n.replace("\\", "/") for n in members(Path(package))]  # Compress-Archive may write backslashes
        missing = [l for l in expected if not any(n.endswith(f"celebi/{l}/manifest.json") for n in names)]
        if missing:
            sys.exit(f"::error::{package} has no Celebi tables for {', '.join(missing)}")
        print(f"{package}: Celebi tables {', '.join(expected)}")


if __name__ == "__main__":
    if len(sys.argv) == 5 and sys.argv[1] == "unpack":
        unpack(*sys.argv[2:])
    elif len(sys.argv) >= 3 and sys.argv[1] == "check":
        check(sys.argv[2:])
    else:
        sys.exit(__doc__ or "usage: celebi_tables.py unpack <zip> <sha256> <dir> | check <package>...")
