# Garages from source (chunk #89)

## Done

- **`src/Code/Control/garages.cpp`** (moved from `wip/`): 72 of 74 functions match; `CGarage::TidyUpGarageClose`
  and `CGarage::FindDoorsWithGarage` (same size) are in `config/nonmatching.csv`. `make` is identical.
- New symptom files: `caller-test-folded-into-inlined-switch.md`, `removed-noop-cases-reorder-literal-pool.md`
  (4.1), `this-passed-only-if-callee-used-it.md` (4.4), `bool-set-on-one-path-tested-with-lsls.md` (4.8),
  `identical-call-in-both-arms-keeps-stores-apart.md` (4.3), `loop-invariant-clamp-in-loop-condition.md` (4.5).

## Learned

- **`CGarage::Update`'s two jump-table copies of `FindSafeHouseIndexForGarageType`** (lines 2305 and 2344) were
  `if (Type != GARAGE_HIDEOUT_SEVENTEEN)` around the call: the compare folds into the inlined switch (new switch
  at the `if`, no inlined DIE), and case 44 going past the call keeps it a jump table. The jump table's odd case
  (44 to the return / to `SetState(GSTATE_OPENING)`) gave it away. That fixed the 228 bytes.
- The rest of `Update`: `Fix()` in both arms of the car/bike `m_BlowUpTimer` `if`/`else`; `bChangedColour = false`
  inside the vehicle block (uninitialised otherwise: `lsls #31` test); `else if (!IsPlayerOutsideGarage(0.0f))
  {...} else if (LastGaragePlayerWasIn == MyIndex)` (line 935/940); `this` passed to
  `RestoreCarsForThisImpoundingGarage` because its unused `Offset` local was computed from members (what from is
  **unconfirmed**); and the literal pool order of the hideout and mods cases, fixed by empty cases for the garage
  types the original no longer handles (which labels and where is **unconfirmed**: any two or more before the
  hideouts match; the line table has 447- and 238-line gaps after `GARAGE_MISSION` and
  `GARAGE_FORCARTOCOMEOUTOF`).
- `ThrowCarsNearDoorOutOfGarage` was a logic bug in the draft: the original pushes cars whose sphere is *outside*
  the garage (`!IsPointInsideGarage`). `StoreAndRemoveCarsFor...`: the original removes every non-mission car
  inside, storing only those that fit, and clamps `MaxNumStored` in the loop condition.
- The three "call encoding only" functions settled once their callers matched (no link needed).
- Moving to `src/`: `make` showed a new GOT entry: `CGarages::Init` cleared `NoResprays`, not `bDebugDisplayGarages`
  (funcdiff ignores relocation targets, so only the link caught it), and assigns `MessageStartTime =
  MessageEndTime = 0` (literal order).

## Next

- `TidyUpGarageClose`: the original tests `IsEntityTouching3D`'s result with `cmp #1`; only a separate bool
  local (absent from the DWARF) gives it. `FindDoorsWithGarage`: block order of the two door updates; the DWARF has
  no `Dist` local, but writing the distance at each use is far longer.
