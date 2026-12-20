# 2026-11-02: FAKEMATCH cleanup, follow-up batch N2 (audio, effects, frontend, weather)

**Done**

- #732 closed: `CAEVehicleAudioEntity::ProcessDummyTrainEngine` tests `bDerailed` twice: `if (!bDerailed) fLinearSpeed
  = LinearSpeed; else fLinearSpeed = 0.0f;`, the direction negation, then `if (!bDerailed) fRatio = MAX(0.0f,
  MIN(1.0f, ABS(fLinearSpeed))); else fRatio = 0.0f;`. Jump threading duplicates the direction line into the derailed
  path (the original's single line-table copy); the location lists now agree (`fRatio` d9 only, `fLinearSpeed` d13
  `=-0 =0 =-0`), and the clamp is a macro at two tabs, as 9325:12 says. The second test's polarity is undecidable
  (both give the same code and DWARF); the issue's next step (direction and clamp in a block with the load) wasn't
  needed: it's a second test, not a block.
- #1087 closed: `CWeather::Update`'s heat haze sets `bFadeOut` from the compare (`else if (hCurrent >= hEnd) bFadeOut =
  true;` after the fade-in test) and tests it with a separate `if (bFadeOut)`, not `else if (... || bFadeOut)`. That
  is the single-term condition at 648:7 the issue's lead pointed to, and no `__builtin_assume` is needed. The line
  sequence and location lists agree; a plain `if` instead of the `else if` gives the same.
- #807 closed as undecidable: the `if (IsJapaneseBuild())` shape is the line table's, and the condition's name can't
  be recovered. The original's MobileMenu CU has no language/region getter (no `CLocalisation` anywhere in the
  binary), and an inline free function folding to false leaves no DIE at all (checked on our object), so any such
  condition gives the same code and DWARF. The FAKEMATCH tag is replaced by a comment saying so.
- #372, #956: not solved, `Released.` comments with what's new.
- `make` identical; `make fakematches` 90 to 87.

**Learned**

- A condition tested twice with statements between makes jump threading duplicate those statements into each path,
  and the constant side folds (`docs/symptoms/retested-condition-duplicates-the-code-between.md`).
- A flag set from a compare and tested by a separate `if` leaves the compare at that `if`'s condition column, threads
  away where the flag is known, and keeps the arms' stores apart
  (`docs/symptoms/flag-set-from-a-compare-tested-by-a-separate-if.md`).
- PostEffects `Render`'s colour clamps (#956) are at two tabs (the `=` columns 11/13/12 for red/green/blue), inside a
  block that leaves no code and no lexical block; wrapping our clamps in `{}`, `if (inlineTrue())` or `do {} while
  (inlineFalse())` changes nothing with the plain macro (3860 bytes).
- The original's MobileMenu CU lists enum types that ours doesn't (`AssocGroupId`, `eRadioStations`, `eSaveTypes`):
  clang emits an enum's DIE when code uses one of its enumerators, so the original's MobileMenu.cpp names constants
  of those enums somewhere ours doesn't (**unconfirmed** which functions; check with `llvm-dwarfdump` on both).

**Next**

- #956: what the two-tab block around the clamps is, and whether its condition keeps them opaque until inlining.
- #372: still no source for a `gep(gep(txd, len), -4)` `'P'` address at 61:21.
