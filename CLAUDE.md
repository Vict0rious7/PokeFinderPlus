# PokeFinderPlus — notes for Claude

PokeFinderPlus is Victor's unofficial fork of PokéFinder (GPL-3.0). Read this before building or changing anything.

## UI: look like base PokéFinder (Victor, 2026-11-29)

*The suite look (`Pokemon/Docs/Design/DESIGN-SPEC.md`) comes from **PokePlusUi** (submodule `External/PokePlusUi`,
pinned): `main.cpp` calls `PokePlus::applyTheme` (setting key `style`, auto / dark / light), the main window's
generation tabs sit in `PokePlus::Frame` (header per tab, Settings… in the status bar and on ⌘,), Settings is a
`PokePlus::SettingsDialog`. Tool windows keep their base forms: `Form/Util/ToolWindows` turns their Generate / Search
buttons into primary buttons and adds "Guide ↗" where a PokeGuidePlus guide fits (every URL also in the site's
`src/app-links.txt`). New strings: `tr()` + French in `Form/i18n/PokeFinder_fr.ts` (PokePlusUi's in context `PokePlus`).
The rules below still hold for the tool windows.*

- **Copy the base app's windows, not the older PokeFinderPlus ones.** References: `Form/Gen3/Static3.ui`,
  `Form/Gen3/IDs3.ui`, `Form/Gen4/IDs4.ui`. `Celebi2` (a guided flow) predates this rule and is not a model.
- **Minimal text.** Short labels in Title Case ("Initial Advances", "Max Frame", "TID"). No instructions, explanations,
  help paragraphs, step lists, status sentences or tooltips that the base app wouldn't have. Errors: a short `QMessageBox`.
- **Same layout:** tabs **Generator, then Searcher** when a window has both; ID windows with a finder follow
  `Form/Gen4/IDs4.ui` (Searcher and Seed/Frame Finder side by side, each with its table below). Group boxes "RNG Info"
  (inputs, with the Generate / Search button at the bottom of the group), "Settings" when needed, "Filters".
- **Results:** `TableView` (Form/Controls), short column headers, sortable by clicking a header. Numbers as the base app
  shows them (frames / advances, seeds in hex); no prose in cells.
- **Inputs:** the base controls (`TextBox` with an `InputType`, combo boxes, check boxes, the existing filter widgets).
- **Main window:** buttons named like the base ones ("IDs", "Static", "Wild", "Eggs"), in the generation's tab.
  Window titles like "Gen 3 Static", "Gen 2 TID".
- **No bloat:** no extra panels, copy buttons, calibration fields or app-to-app links unless Victor asks. Gen 2 shows
  absolute frames (from the VC Reset confirm); players turn them into timer phases themselves. No reaction-time lead
  (e.g. Victor's 12 frames) in shown values: that belongs to the player's setup.
- When unsure, do what the base app does and ask Victor rather than adding UI.
- Language: PFP keeps base PokéFinder's translations and follows the language set in its Settings (Victor uses
  French). New windows still need `tr()` on every string.

## Code

- Changes to base files carry `// PokeFinderPlus` on the changed lines; new files say "PokeFinderPlus: new file." in
  the header comment. Keep base code untouched where possible.
- `clang-format -i` with the repo's `.clang-format` on every file you touch. C++23.
- Core logic in `Core/` (std types, no widgets); windows in `Form/`; tests in `Test/` (Qt Test; register in
  `Test/main.cpp`). Gen 2 details: `Core/Gen2/README.md`.
- Data: small tables through `Core/Resources/embed.py`; large binary tables as a big Qt resource (see `Form/Gen2/tid.qrc`).
  No Nintendo file (ROM, `.code`, save) in the repo, tests or CI; only hashes and derived numbers.

## Links to other tools

PokeFinderPlus talks to PokeTimerPlus (local socket, `Core/Gen6/XYTid.*` shared with it, Celebi constants) and the
PokeGuidePlus guides quote its labels and defaults. Before merging, check `Pokemon/Docs/MAP.md` ("If you change…").

## Build and test

- `./build-mac.sh` (build + open), `--test` (with tests), `--clean` (fresh build folder). Needs Homebrew Qt, CMake,
  Ninja, Python 3.14 (the script installs what's missing).
- Gen 2 tests that need game files read `POKEFINDERPLUS_GBC_ROMS`, `POKEFINDERPLUS_GEN2_SAVES`,
  `POKEFINDERPLUS_GEN2_CIAS` and are skipped (and counted) without them. `POKEFINDERPLUS_TEST_ONLY=<Class>[,<Class>]`
  runs only those classes.

## Git

- One branch per feature from `master`; commits titled like `[Gen 2] IDs: …`. Victor reviews and pushes; never push or
  merge into `master` without him.
