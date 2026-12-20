# 2026-11-05: Automobile.cpp links from source on arm64 (#1909)

**Done:** `Code/Vehicles/Automobile.cpp` links from source on arm64, and its row is out of
`config/nonmatching-arm64.csv`. `CPed::MakeTyresMuddySectorList` matches on both builds with one `pCar` and one
`pBike`, which also removes armv7's FAKEMATCH copies.

**Learned:**
- The per-case phi webs are InstCombine's `optimizeBitCastFromPhi`, one web per `bitcast pCar to CEntity*`
  (`docs/symptoms/a-copy-of-a-variable-per-base-cast-is-optimizebitcastfromphi.md`). The source goes through `pEntity`:
  `pEntity` from the node, the scan code through it, `pVehicle` from it, `pCar` and `pBike` from it. This also clears
  the `this` differences `dwcmp --inlined` showed on `GetScanCode` and `SetScanCode`.
- What led there: the order of the webs' phis, the cases' only pointer uses being `CEntity` calls, and `pEntity`'s
  missing location. Earlier passes had ruled out declaration orders and address-taken variables correctly; those were
  the wrong family.
- With every function matching, the unit still differed in two `ldr` offsets of `PreRender`: 3.2 and -0.55
  swapped in `.rodata.cst4`. `funcdiff.py` can't see that: it ignores relocated bytes. An empty `case 400: break;` at
  the top of the siren switch moves 427 ahead of 407 in the case list. Value and slot are unknowable (no line rows
  in the cases), and any of the three slots before 407 works.

**Next:** other FAKEMATCH copies of a pointer local may have the same cause; **unconfirmed**, none were checked.
`CMaths::Abs`/`Min` in this function are probably `ABS`/`MIN` macros (`dwcmp` lists them as extra calls), not tried.
