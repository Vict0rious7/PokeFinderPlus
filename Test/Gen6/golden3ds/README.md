# golden3ds (PokeFinderPlus)

Makes `Test/Gen6/static6_3dsrngtool.json`, the reference the Gen 6 static generator is tested against, by running
**3DSRNGTool 1.0.6's own code** (github.com/wwwwwwzx/3DSRNGTool, MIT) without its Windows UI:
`Stationary6` through `RNGPool.Generate6`, the path of 3DSRNGTool's "Normal" Gen 6 search.

```sh
git clone --branch 1.0.6 https://github.com/wwwwwwzx/3DSRNGTool.git /tmp/3DSRNGTool
dotnet run -p:RngTool=/tmp/3DSRNGTool/3DSRNGTool -- ../static6_3dsrngtool.json
```

- Needs the .NET 8 SDK only (no NuGet packages; `nuget.config` clears the sources). Runs on Linux and macOS.
- `Shim.cs` replaces the two WinForms-only pieces the core touches (`Program.mainform`, the embedded personal tables).
- It also writes `static6_3dsrngtool.templates.json` (every Gen 6 static template after 3DSRNGTool's `UseTemplate`),
  which `Core/Gen6/Encounters6.cpp` was generated from.
- Cases: every X, Y, OR, AS static template (Pokémon Link / Transporter excluded), 2 seeds, 3 settings
  (sync nature, shiny charm, TSV/TRV, delay considered, TinyMT sync assumed), advances 0–29 and 2000–2004.

## Wild and eggs (PokeFinderPlus)

```sh
dotnet run -p:RngTool=/tmp/3DSRNGTool/3DSRNGTool -- wild6 ../wild6_3dsrngtool.json
dotnet run -p:RngTool=/tmp/3DSRNGTool/3DSRNGTool -- egg6 ../egg6_3dsrngtool.json
```

- `WildEgg.cs` runs `Wild6` and `Egg6` through `RNGPool.Generate6`, the "Normal" Gen 6 search (no TinyMT timeline),
  with the settings 3DSRNGTool's `getWildSetting` / `getEggRNG` give them.
- Wild: 16 species (every gender-ratio kind, a baby), Normal / Rock Smash / Friend Safari (with and without the hidden
  ability) / fishing chains 0, 5 and 25, 3 settings, 2 seeds, advances 0–29 and 2000–2004. It also writes
  `wild6_3dsrngtool.undiscovered.txt`, the Undiscovered egg-group species (3 perfect IVs in the wild).
- Eggs: 6 parent pairs (items: none, Everstone, Destiny Knot, Power items, both Everstone, both Power), 7 species kinds,
  Accept without the Charm (main RNG egg), Charm, Masuda, both, and Reject, 2 seeds, delay 0 or 38.
- With only a newer SDK: add `-p:GoldenTfm=net10.0`.
