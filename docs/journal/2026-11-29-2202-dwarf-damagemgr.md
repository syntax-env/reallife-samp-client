# 2026-11-29: DWARF pass over DamageMgr

**Done**
- `DamageMgr.cpp`: dwcmp `--types --scopes --loclists` 13 -> 0 (`--inlined` 13 -> 2, both left from before):
  the set helpers keep the status in `lStatus` (the inlined `SetLightStatus` in `ApplyDamage` gives its
  `const 1`), `nCompIndex` in the aeroplane helpers, `Status` locals in the progress functions (no `DoorID` or
  `PanelID`), `fDamageValue` in `ApplyDamage`, `Int32 C` / `Int16 C` loop counters, and
  `GetCarNodeIndexFrom*` through `CarNodeIndex = -1` and `break`s.
- Bytes identical on armv7 and arm64; the rows stay as they were.

**Learned**
- In `CVehicle::IsUpsideDown`/`IsOnItsSide` the original's `vCarUp`/`vCarRight` have no location, but reading
  `GetMatrix().GetUp()` directly (the locals declared and unused) made the rows worse, so they stay.
- `SetupPassenger`'s taxi test reads `m_nModelIndex` in the original (no inlined `GetModelIndex`), but writing it so
  changes the bytes on both targets.
