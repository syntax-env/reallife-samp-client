# 2026-11-29: DWARF for Event and Objects units (EventGroup, Events, BreakObject, Hand/Dummy/CutsceneObject)

**Done.** Brought the DWARF of six units closer to the original's without changing a byte (`make` and
`make ARCH=arm64` identical); counts are `tools/dwcmp.py ... --types --scopes --loclists` functions flagged:

- `Event/EventGroup.cpp` 17 -> 0: the original declares its loop counters at function scope (`int i; for (i = 0; ...)`),
  names its locals as the DWARF does (`pEventToKeep`, `bAcceptEvent`, `bInformFrnds`, `bLookAt`,
  `rEventEditableResponse`, `fNoiseTotal`/`fEventNoise`, `p`, `b`), and `Add` keeps everything in the `if (m_pPed)`
  block with `if (!rEvent.AffectsPed(m_pPed)) { bAffectsPed = false; bAcceptEvent = false; }` (the `=1 =0` location
  lists of both flags). `GetSoundLevel` calls `GetSourceEntity()` before testing `pCause`.
- `Objects/BreakObject.cpp` 9 -> 4: `BreakableStreamRead` returns early (all its locals at function scope),
  `Init` and `Render` keep their bodies in `if (... == rpATOMIC)` / `if (m_numGroups > 0)` blocks, `Init` tests
  `version == 0` first (the original's line order), `SetBreakInfo` uses `MIN` (no `CMaths::Min` inlined), renames.
- `Event/Events.cpp` 10 -> 8 (11 differences fixed in 3 functions: `CEventGunShot::AffectsPed`'s single
  `if (... || ...) return false; else { ... }`, `CEvent::GetSoundLevel`'s `fRange = 1000.0f` initialiser,
  `CEventKnockOffBike::CalcForcesAndAnims`'s `fForceMult` set by an `if`).
- `HandObject.cpp` 2 -> 1, `DummyObject.cpp` 1 -> 0, `CutsceneObject.cpp` 1 -> 0.

**Learned.**
- A bool flag that the original initialises and then assigns from a call (`bool b = false; ... b = Call();`) gets a
  `DW_AT_const_value 0` in LLVM 5 (the later dbg.values are lost through the phi): `const=0` against our `-` means
  the original had the initialiser.
- A local whose location list starts with a constant mid-function and runs to the end (`GenerateEmergencyServicesCar`'s
  `SearchDist`, `[0x1b0, end) = 30.0f`) was assigned there, not initialised at its declaration (that gives a
  `DW_AT_const_value`).
- Two locals on one line keep the original's DWARF order with `a = b = 1000.0f;`, not `float a = 1000.0f, b = 1000.0f;`.
- Worktrees share `refs/stash`: a `git stash` / `git stash pop` in one worktree can pop another agent's stash. Don't
  stash in a shared clone.

**Left.** `BreakObject`: `info`'s location list, `DoCollisionResponse`'s three location-less constants, `Render`'s
`pRaster` spill, `SetBreakInfo`'s static order; `Events`: values-only location differences in `ComputeDeathAnim`/
`ComputeDamageAnim`, `fDot`/`dz` with no location in the original, the array destructor's extra inlined call;
`HandObject::PreRender`'s `pMatrix`.
