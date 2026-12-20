# 2026-11-04: arm64: script11, script8, fx, fxEmitter, fluff link (#1825, #1833, #1836, #1837, #1796)

**Done:** all five units match and link on arm64, and stay identical on armv7. `config/nonmatching-arm64.csv` 285 rows
to 280; 431 of 711 units link alone.

- `fx.cpp` `AddWheelSand`, `AddWheelDust`: `distSqr > 8.0f * 8.0f || pPlayerVehicle == NULL` (the columns have
  `pPlayerVehicle` second).
- `fluff.cpp`: `CPlaneTrails::Update` builds `Coors = CVector(...)`. `CEscalator::AddThisOne`: `LengthB` before
  `LengthA` (lines 3066, 3067), `tx = ty = tz = 0.0f` as a chain (columns 16 and 32 of line 3095).
- `fxEmitter.cpp`: `CreateParticle`'s scale in both arms of `radius < 0.0f`. `Render`:
  `size.x = size.x + (... - 0.5f) * sizeBias.x` (fmadd's operands; columns 39, 97).
- `script11.cpp`: `NewX`/`NewY`/`NewZ` then `TempCoors` or `TempVec = CVector(...)` (2035, 2115, 2133, 2138),
  `MAX` before `MIN` (2064), `DoCamBump(NewX, NewY)`, armour test as `FloatDamage <= m_nArmour` with arms
  swapped (2129), `m_fAirResistance` assigned in both arms and then `*=` (2187), `pVehicle = NULL` then
  `if (iVehicleID >= 0)` (2023).
- `script8.cpp`: **the `(bool)!` FAKEMATCH of case 1456 is gone (#1015)**: `if (determinant1 == 0.0f)` with the fail arm
  first, and the chain written plainly. Case 1447 uses `*= GetTimeStep()` and `/= 50.0f` (the DWARF's inlined
  operators). Case 1525 is a `switch (iTime)`, `case -1:` first. Case 1591 sets `.x`, `.y`, `.z` and no temporary.

**Learned:** four new symptoms in `docs/symptoms/` (`inverted-if-decides-a-block-frequency-tie`,
`assignment-from-a-temporary-merges-copied-floats`, `second-compare-on-line-0-is-a-switch`,
`arm-assigns-then-compound-gives-a-phi-with-no-local`). Case 1456's way there: `!prof` sweeps on both builds gave
erratic sets with only 12:20 on the determinant branch in common, so a rounding tie rather than a probability; then
source variants scored by a script against both originals, a few seconds each. Corrected
`docs/decompiling.md` §4.2's row and `sunk-and-term-operand-keeps-first-test-unmerged.md`.

**Tools:** `tools/casediff.py` and `tools/switchcases.py`' decoding only know `tbb`/`tbh`: on arm64, "no switch #0 in
the original". `tools/idiff.py` and `tools/lines.py --cols` were enough. Unchanged.

**Unconfirmed:** spellings the code can't tell apart. `0.5f * drag` could be `0.50f` (the column fits 5 characters).
`8.0f * 8.0f` doesn't fit `AddWheelSand`'s columns, which leave 8 characters for the constant. `LatestCmpFlagResult` has 7 constant ranges in
the original's location list and 2 in ours (cases around lines 1147, 1531, 1576), so other cases of
`ProcessCommands1400To1499` assign it where ours doesn't; the code matches anyway. Why swapping the arms settles the
tie isn't traced (`-debug-only=block-freq`).

**Next:** the five issues can close. #1015 (case 1456) is done: check whether it has other items left.
