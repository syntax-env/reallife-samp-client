# 2026-11-02: Logic audit 3: constant locals the drafts leave out

**Done:** the check part 2 (`2026-11-02-0732-...`) left over: locals whose value in the original's DWARF is a
constant (`DW_AT_const_value` or a location list of only `=N` entries) where ours has no location at all, or where
our draft lacks the local. `tools/dwcmp.py --loclists --inlined` (PR #1295's version, patched in a scratch copy to
print the locals only the original has, with their shapes) over all 631 objects `make` builds from `src/`, after
#1303 and #1307: 696 hits (295 own locals with no location, 323 missing locals, 78 inlined callees' parameters and
locals). 175 are in files of open PRs and 7 in functions of `config/nonmatching.csv`; of the 518 left, 115 are gone
now, each change checked by rerunning `dwcmp` on its object (no new hit appeared). `make` identical, `--check-src`
558/558.

- Spelling fixes, no change in behaviour (the code matched already):
  - `CTaskSimpleGoToPoint::ProcessPed`: the duck speed `fSpeed` is 1.1f or 0.75f and the move takes `-fSpeed`
    (the draft had negative literals).
  - `ProcessCommands1600To1699` (1675): the passengers' leave delay is `(loop + 1) * 500 +
    GetRandomNumberInRange(-250, 250)`; the draft had the folded `(loop * 500 + 250, loop * 500 + 750)` range.
  - `CMaths::Min`/`Max` operand order: the original passes the constant first in `CCurves::CalcSpeedScaleFactor`/
    `CalcCurvePoint` (`Min(5.0f, x)`), the in-air mouse steering of `CAutomobile`/`CQuadBike::ProcessAI`
    (`Min(1.5f, Max(-1.5f, x))`), `CPhysical::ProcessShiftSectorList`, `CTaskSimpleJetPack::RenderJetPack` and
    `CCarCtrl::FlyAIHeliInCertainDirection`, and second in `CWeaponEffects::Render`. `dwcmp --inlined` shows which
    parameter holds the constant (`v1` or `v2`).
  - `YesNoScreen::Render`: the help line hangs from `atY = 456.0f`, as `FlowScreen::Render` in part 2.
- Dead initialisers and unused constants the original declares, added where the DWARF puts them: 46 unused locals
  given their value at the declaration by a script (each declared and never used in our source), and by hand
  `CModelInfoAccelerator`'s `sizeRead`/`sizeWrite` (41100), plugin sizes, `CShadows`' `SHADOW_SCALE_FACTOR`,
  `CVisibilityPlugins`' `tailgatMul`/`doorsMul`, `CTouchInterface::CreateAll`'s `rhythmExitEnum` and
  `nVideoPokerFlags`, `CTaskSimpleGunControl::MakeAbortable`'s `nFrames = 10` then `2` when urgent, and others (the
  PR's table).
- Names: the texture loops' `Counter`, `CAEPedSpeechAudioEntity`'s `SampleGlobalSpeechContext`,
  `KeyboardControlsScreen::WhitelistAdd`'s `nMappingIndex0`/`1`.

**Learned:**

- Only a few hits are wrong values in our source. Most are dead initialisers, unused locals, and constants written as
  literals where the original names them, which `-` can't tell apart from a local that holds a computed value.
  Hits whose name our draft declares but never uses (`decl/uses: 1` against the function body) can be filled in by a
  script. The `=0 =1` flags our draft assigns elsewhere can't.
- An inlined `CMaths::Min`/`Max` with `v1` constant in the original and `v2` in ours is a swapped operand order. It
  costs no bytes here (every one tried matched), so the DWARF is the only evidence for it. There are more of them
  where our DWARF keeps a register for the operand the original has as a constant (`CAutomobile`, `CTaskSimpleJetPack`,
  `CPhysical` and others); they aren't in this list.
- A constant that our edit doesn't bring back into our DWARF (`CQuadTreeNode::FindSector`'s `ChildIndex = -1`,
  `CPlantMgr::UpdateAmbientColor`'s 255s, `CAutomobile::PreRender`'s `nChassisComponent` 21) means a different
  shape (a select or a clamp whose other values left no `DBG_VALUE`), not a missing initialiser. Those were left.

**Next:** the 403 hits left outside open PRs (flags assigned in some branch, loop counters under other names, the
`Serialize` methods' `slot` -1 from a header macro, `CTaskComplexSeekEntity<...>::Serialize`'s `seektype`), the 175
in files of open PRs (Camera's `Process_1stPerson` and `Process_1rstPersonPedOnPC` constants, `Events.cpp`'s
`iTaskTypeToAvoid1..3`, `CWeapon`'s `koBaseAnim` 15 and `nHeliDamage` 4, `CTheZones::Init`'s `MaxZCoord`), and
the `Min`/`Max` operand swaps outside this list.
