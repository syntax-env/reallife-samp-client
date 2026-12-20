# dwcmp --inlined leads 2: MatFXMaterialStreamRead matches, FireProjectile's operator- locations agree

Two leads from `tools/dwcmp.py --inlined` (PR #1295, used from its branch without committing it).

## Done

- **`MatFXMaterialStreamRead` matches (#1242 closes).** The inlined `MatFXGetData`'s `pass` was `=0 =1` in the
  original and `const=0` in ours, in every copy across `rpmatfx.cpp` (matching functions too). The DWARF types
  `MatFXGetData`'s and `MatFXGetConstData`'s `pass` as `RwUInt8`, like the unit's other five `pass` counters; the
  draft had `RwUInt32`. With `RwUInt8` every copy's location list matches and the dual case's two-instruction
  difference (`movs r5, #0` against `add.w r11, sp, #0x28`) goes: `rpmatfx.o` is 57/57 and has no rows left in
  `config/nonmatching.csv`.
- **`CWeapon::FireProjectile` (#1265): the `operator-` lead is resolved, the bytes aren't.** Both
  `vecDirn = (pTargetEnt ? pTargetEnt->GetPosition() : *pTargetPosn) - vecStart;` sites are now
  `if (pTargetEnt) vecDirn = pTargetEnt->GetPosition() - vecStart; else vecDirn = *pTargetPosn - vecStart;`. The
  original's line table has the test (`2074:8`, `2139:6`), `GetPosition()` on the next line and the single inlined
  `operator-` two lines further (`2077`, `2142`): SimplifyCFG sinks the two subtractions into one and keeps the
  else line. `dwcmp --inlined --loclists --scopes --frame` and the default call comparison are now clean on the
  function. The code is the same, so the pTargetEnt reload placement is still the only difference.

## Learned

- A loop counter's integer type shows in an unrolled inline copy's location list (`=0 =1` against `const=0`), and
  it moved a rematerialisation in one caller (`docs/symptoms/loop-counter-type-from-an-inlined-copys-location-list.md`).
- An inlined operator whose reference arguments have no locations in the original, where ours keeps them in a
  register, can be one call per branch of an if/else that SimplifyCFG sank into one
  (`docs/symptoms/inlined-operator-arguments-without-locations-from-sunk-branches.md`).
- The original writes `if(` with no space in this function: the pTargetEnt tests' columns (`2074:8` at 4 tabs,
  `2139:6` at 2 tabs), `else if(pEntity->GetIsTypePed())` at `2124:11` and `if(!CWorld::TestSphereAgainstWorld` at
  `2129:7`/`:8` all fit a three-character `if(`. The second vecDirn block's statements are at 2 tabs (`Normalise`
  at column 11, both `AddProjectile`s at 3), so its `if` is at one tab: an `else if` after the line-of-sight test,
  not an `if` inside `else { }`. The draft now reads that way (same bytes and DWARF).
- The pTargetEnt reload (`tools/cc-debug.sh ... -mllvm -debug-only=regalloc`, vreg401 in our build): greedy's
  region split keeps it in a register straight through the RemoveNotAdd block (`BB#50 live-through 1 -> 1`), where
  the original spills around that call and reloads in the ped-test block after the `ldrb`. The `?:` form of
  `vecShotVector` and swapping the rocket branches' `FireWeaponType`/`pTargetEnt` assignments change nothing.

## Next

- `FireProjectile`'s reload: the branch weights into the RemoveNotAdd block or the vreg's use count are the levers;
  nothing in the DWARF points at a source shape yet.
- `FireInstantHitFromCar`: `dwcmp` only reports the three `CVector` constructors' call lines 3 lines later in the
  original (a layout difference, not a lead for the scheduling row).
