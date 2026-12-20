# Closer pass 3: pickups, record, Floater, WeaponEffects

A third pass, with the new `locals.py`/`lines.py --cols` and IR surgery, at four chunks one to three functions from
closing (#93, #94, #187, #198).

## Done

- **#93 `pickups.cpp`: `CPickups::GenerateNewOne` matches (50/52).** IR surgery first: moving the bPingOutOfPlayer
  test after the `Type` switch and un-sinking the timeout adds made the whole function match. The source that gives
  that IR: `if (!(Type != A && Type != B && bPingOutOfPlayer == false))` (with the draft's enum names the first `&&`
  lands exactly on the original's column 46; the bool test is at the condition's column 6) and separate braced `if`s
  for the timeouts (the line table has an `if (` at 719:6 and the statements at 721/725/729, four lines apart).

## Learned

- **#94 `record.cpp` `RestoreInfoForCar`** (unchanged, 27/29): IR surgery shows what's missing. Moving the i64 load
  of `m_nVehicleFlags` up to just before the `m_vecMoveSpeed` stores (any of x/y/z, or before `m_vecTurnSpeed.z`)
  makes the function match exactly: the DAG then can't walk the flag store's chain back to the load and keeps the
  unchanged high-word store. With the load where clang puts it (after the brake store, as in every spelling tried),
  the store is dropped. No source shape found that loads the flags that early (`SetIsHandbrakeOn` in either form
  doesn't); the function has no DWARF locals to hint at one. **Unconfirmed** which statement did it.
- **#187 `Floater.cpp` `ProcessBuoyancyBoat`** (unchanged, 10/11): reordering the IR inside the ApplyTurnForce block
  changes nothing. The pass dumps show why: the three argument words are local live ranges allocated in order, the
  second gets r6 because r5 still holds a piece of `pCentreOfBuoyancy` (r3, spilled later) when it is allocated, and
  the third then evicts that piece to take r5. Not ascending, so no `ldm`. Whatever settles it is in the greedy
  allocator's global eviction order, not this block.
- **#198 `WeaponEffects.cpp` `Render`** (unchanged): the DWARF lists `TEST_EXTRA_TRI_SIZE` (401) and
  `TARGET_AIM_RADIUS_MULT` (467) at function scope with no location, i.e. `static` locals the optimizer folded (the
  draft has them as block locals); making them `static`/`static const` doesn't change the code. The original's
  `vmov.f32 s22, #3.0` before the triangle loop has no line of its own: it looks like the register allocator
  rematerialising the constant after splitting its range, not MachineLICM, so it's FP register pressure again.

## Next

- record: look for a statement between the matrix and the speed stores that reads `m_nVehicleFlags`.
- WeaponEffects: declare the two constants `static` when the draft next changes (DWARF shape, no code effect).
