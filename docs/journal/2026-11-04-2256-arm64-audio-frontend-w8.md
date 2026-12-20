# 2026-11-04: arm64 Audio and FrontEnd, wave 8 (#1763, #1766, #1787)

**Done** (armv7 `make` identical, `make ARCH=arm64` identical; no FAKEMATCH added, no shared header touched)
- `MenuSystem.cpp` links on arm64 (#1787's last unit; its row is out of `config/nonmatching-arm64.csv`).
  `CMenuSystem::FillGridWithCarColours`: our `colour_count` and `num` had each other's roles. The columns say so:
  `while (num < 64)` (the `<` at 1055:13 needs a three-letter name), `cc <= num` with `cc++` at 1062:35,
  `colour_count++` at 1088:16 (three tabs). Swapping the names swaps the two allocas, which is the phi order of the
  original (the swapped `mov wzr` pair left by the earlier passes). The `found` test is `if (!found)` (the load at
  1078:8, the branch at 1078:7) with the store block in its first arm and again under `if (colour_count >= 128)` in
  the `else`: tail-merged, the stores keep only `color.h` rows as in the original (one copy gives rows of its own).
  Same bytes on armv7 (`docs/symptoms/locals-named-the-other-way-round.md`).
- `AEVehicleAudioEntity.cpp`: 108 -> 111/112 on arm64 (armv7 112/112; the unit now differs only in `.text`):
  - `ProcessPlayerVehicleEngine`: the five `m_State = AE_STATE_CAR_OFF; return;` are `break;`
    (`docs/symptoms/switch-case-break-not-return-merges-the-final-store.md`).
  - `ProcessVehicle` (the inlined `ProcessBoatMovingOverWater`'s swapped `s` registers): the locals in the DWARF's
    order (`fRatio`, `fVolume`, `fLinearVolume`, `fFrequency`, then `pBoat`, assigned at 9143) and no `fAbsSpeed`
    local (the DWARF has none): `fRatio = CMaths::Min(CMaths::Abs(VehicleParams.fSpeed), 0.75f) / 0.75f;`.
  - `PlayHornOrSiren`: both bools' `DW_AT_const_value 0` is their initialiser (`Bool8 bSlowSirenOnLastFrame = FALSE,
    bSlowSirenOn = FALSE;`; without one the DWARF has nothing). The columns' spelling `(bSirenOn && (!bFastSirenOn))`
    (the previous pass's reading) matches once the fast siren block is as the line table has it: `if (bFastSirenOn
    && !m_bFastSirenOn)` on one line (8833:6/:19), the bank and pointer tests at two tabs, `if (!m_FastSirenSoundPtr)
    { ... }` around the new sound (8847 at three tabs), `else if (m_bFastSirenOn && !bFastSirenOn)` (8857:11), then
    `if (m_FastSirenSoundPtr)`. `else if (!bFastSirenOn && m_bFastSirenOn)` gives the same bytes; the column fits
    the other.
  - `GetFreqForPlayerEngineSound` (still differs): the height arms are `-(AE_Z_OVER_SPEED_FREQ_RANGE * (MIN(...) /
    AE_MAX_Z_OVER_SPEED))` and `(AE_Z_OVER_SPEED_FREQ_RANGE * (MAX(...) / AE_MIN_Z_OVER_SPEED))` (the `*` at 4549:53
    and 4554:52, `MIN`/`MAX` at :56/:55); with them the start of the function matches (the arms' divide and multiply
    sink). Left: `fmin` where ours has `fminnm` at 4562 (`docs/symptoms/arm64-fmin-is-a-compare-without-nnan.md`:
    the IR edit is removing `nnan ninf` from that compare; the source isn't found: `MIN(1.0f, x)` and a `double` `1.0`
    don't give it) and a swapped `s4`/`s5` pair at +0x148 (the `AE_SOUND_PLAYER_CRZ` case), maybe the same cause.
    The bike block's line table also differs from ours: no row for a second `MIN` (4570), the `fmadd` at 4571:2 (one
    tab, outside the `if`), the `fabs` at 4567:58 in this file (an `ABS` macro or `fabsf`, not `CMaths::Abs`, which
    the DWARF doesn't list as inlined) after the `*` at :56.

**Not done**
- `CAEPedlessSpeechAudioEntity::Initialise` (#1763): claimed, not changed. Leads as in
  `2026-11-04-2132-arm64-audio-w7.md`; the arm64 line table also has `m_bFemale` (3098) before `m_PedType` (3096)
  and the byte store before the word store, from the natural order.
- Frontend.cpp (#1783), WidgetRegionHydraulics (#1781, in an open PR): not touched.

**Learned**
- When names come from the DWARF but the locals have only constants, the roles are a guess: check them against the
  columns before searching orders.
- A `return` vs `break` at the end of a switch case can be invisible on armv7 and show on arm64 as one extra store.
