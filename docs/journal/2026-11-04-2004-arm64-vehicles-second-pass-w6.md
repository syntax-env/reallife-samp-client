# 2026-11-04: arm64 for Vehicles and savegame_overlay, second pass (wave 6)

**Done (#1876, #1917, #1909):** `savegame_overlay.cpp` links from source on arm64 (its last function,
`CTheScripts::Save`, matches both builds), and its row is gone from `config/nonmatching-arm64.csv`. `Vehicle.cpp` goes
from 230 to 231/233 on arm64 (`ApplyBoatWaterResistance`). `Automobile.cpp` stays at 138/144, with two of
`ProcessAI`'s three differences fixed. armv7 stays identical and every changed function still matches there.
`Bike.cpp` (#1910, blocked by `tools/split64.py`'s constant-pool merge) wasn't touched.

- **`CTheScripts::Save`:** the phi order the previous pass couldn't get on both builds comes from the SROA that runs
  after inlining, where an arm64-only local (`CRunningScriptSerialize`'s two quick-path partitions) shifts mem2reg's
  processing order (new symptom file `arm64-only-quick-path-allocas-flip-a-join-phi-order.md`). A simulation of the
  list for both builds found the source: `int StreamedScriptIndex = -1; if (...) StreamedScriptIndex = ...;` (two
  stores, so it leaves the quick path; the line table has the save on 2697 and `baseStackSpace` on 2699, so there is
  no `else` line) with the `UInt32`s in the DWARF's order, `loop, EntType, BuildingIndex, EntityIndex` (as `Load`
  declares them). The DWARF's unused `TempInt8`, `TempInt16` and `number_of_scripts_written` are declared too; they
  fill the declaration lines 2502-2511 exactly and change no code.
- **`CVehicle::ApplyBoatWaterResistance`:** `ABS(1.0f + fDragDv)`, the macro (the DWARF has no inlined
  `CMaths::Abs`): its compare is a root for the SLP vectoriser, which then pairs the dot product's y and z products
  as the arm64 original does (new symptom file `abs-macro-compare-seeds-the-slp-vectoriser.md`). `m_fMass` is now the
  last factor of `fWaterResistance` (columns 97 and 98: `...*fVolumeUnderWater*m_fMass`, no spaces).
- **`CVehicle::FlyingControl`** (still differs): `MIN(MAX(...))` for the autogyro rotor clamp (no inlined
  `CMaths::Min/Max` on 3918), and the lift's base force as one product `(0.5f - z) * CVector(0, 0, 1) * 0.008f *
  m_fMass * CTimer::GetTimeStep()`, which gives the original's code for line 3976 (the columns, `-` at 51 and
  `m_fMass` at 93, say the line had more text before it: **unconfirmed**).
- **`CAutomobile::ProcessAI`** (still differs): the trailer case sets brake, handbrake, steer, gas (the arm64 DWARF's
  inlined setters on 6537-6540); `m_vecCOM.z = -m_fHeightAboveRoad + 0.3f * m_fSuspensionLength[0]` (arm64 loads the
  height first; armv7 matches either way; **unconfirmed** against the columns, 22 for the height and 47-48 for the
  product).

**Learned:**
- An assertions build of the original compiler with the AArch64 target works: configure `build/clang-r15c-src`
  as `tools/build-debug-clang.sh` does but with `-DLLVM_TARGETS_TO_BUILD="ARM;AArch64"`, into a scratch directory
  (about 15 minutes at -j8), and call it with `tools/cc.sh`'s arm64 flags. Its `-debug-only=sroa` trace and the value
  names it keeps made the phi order readable in a few minutes. Worth a `--arch arm64` in the tools (maintainer).
- `-mllvm -print-before=sroa` fails in this clang ("Cannot find option named 'sroa'"), and `-print-after-all` doesn't
  print the inliner (a CGSCC pass), so the IR SROA gets after inlining isn't in the dumps; the debug build's trace is
  the way to see it.
- `tools/irfunc.py` doesn't round-trip `FlyingControl` (7924 bytes against 7960), nor does the whole module's IR.
  Not investigated.

**Next:**
- `FlyingControl`: two load placements left, both scheduling (the `AUTOGYRO_ROTORSPIN_MULT` GOT load before the time
  step's at +0x85c; the roll section's `GetRight()` loads after the roll factor's products at +0xff8). Fix the IR
  round trip first.
- `ProcessAI`: the strong-grip `else` block (`pHandling->CentreOfMass.z - 0.5f * CAR_BALANCE_MULT * ...`, line 6324)
  is placed after the in-air section in the original. Swapping the `if`'s two tests didn't help.
- `CPed::MakeTyresMuddySectorList`: none of the 47 other declaration orders of `pCar0..3` and `pBike0/1` gives the
  arm64 preheader's zeroing order (`x21` first); work it from the second SROA as for `CTheScripts::Save`.
- `GetPlaneGunsAutoAimAngle`: the case order the last pass found would be a FAKEMATCH; the original's closing brace
  is on 9193, 29 lines after the `switch`, which may say how the cases were laid out.
