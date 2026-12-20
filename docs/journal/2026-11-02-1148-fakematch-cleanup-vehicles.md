# 2026-11-02: FAKEMATCH cleanup, vehicles (#735, #811, #886, #966, #1046, #1162)

## Done

- `CVehicle::SetupPassenger` (#735): the nested ifs are one condition again,
  `if (pk && pNewPassenger && pk != pNewPassenger && pk->GetModelIndex() == iModelIndex)`. Of the 12 term orders only
  two match. The columns pick this one: on line 2711 the model compare is at the condition's start and the pointer
  compare 3 columns on, at the first `&&`.
- `CVehicle::AddUpgrade` (#735): the damaged-part `switch` is an else-if chain in enum order. Each branch tests the
  part and its own damaged descriptor. SimplifyCFG makes the `tbb` and sinks the lookups, which also puts
  BONNET_LEFT's constant before the jump table. Evidence:
  - `upgrade`'s location list has no constants;
  - the one inlined `GetUpgradeDescriptor` left has `const_value 3` (BONNET_DAMAGED);
  - the switch compare sits at line 8178's `&&`.

  This is the "3 against -1" from the `dwcmp --inlined` audit.
- `CAutomobile` (#811), four FAKEMATCHes gone:
  - **`nNoOfTris`/`nOtherNoOfTris`:** now declared in the DWARF's order. That matches once the
    `TEST_CAR_LINE_COL_*` constants are `static const` (the DWARF has them at function scope, no location).
  - **Line 6016's tractor test:** `if (m_pTowingVehicle && (x != 0 || y != 0 || z != 0)) {} else {...}`, from the
    columns.
  - **`SetTowLink`'s bar-before-hitch declarations:** the DWARF can't order two declarations on one line.
  - **`UpdateMovingCollision`'s `||` order:** the `||`'s column only fits `VehicleCreatedBy` first.

  Also: `ProcessControlInputs`' two tuning values are `static float`, and `OpenDoor`'s `bClosedAtStart` is set after
  the `IsClosed()` call, which its `DW_AT_const_value 0` asks for.
- `CStuntJumpManager::Update` (#1162): line 300 is `if (!(pPlayerPed->m_nPedFlags.bInVehicle) || pVehicle == NULL)`,
  which gives the original's columns (the `orn` at the `||`). The null test leaves no code. The FAKEMATCH (`uint8`)
  stays, with the mechanism in its comment.
- Six FAKEMATCH comments removed in all (`make fakematches`). `make` stays identical.

## Learned

- **Static locals.** A block's constants that the DWARF puts at the function's scope with no location are `static`
  locals. Declared automatic, their allocas change mem2reg's order and force other declarations out of the DWARF's
  order (`docs/symptoms/static-local-at-function-scope-shifts-mem2reg-order.md`).
- **Else-if chains that become switches.** A `switch` whose case blocks only set a constant for one shared lookup
  can be an else-if chain (`docs/symptoms/if-chain-on-one-variable-becomes-the-switch.md`).
- **bool vs i8 phis is pass order** (`docs/symptoms/bool-promoted-after-the-first-instcombine-keeps-i8-phis.md`).
  A bool local's i8 phis survive only if the first InstCombine sees the local still in memory: it then turns the
  final test's `trunc` into `icmp ne`. `bool bRestore` matches when one assignment goes through an inline
  `SetTrue(bool &)`, whose address escape lasts until the inliner. Which construct did that in the original is open.
- **ProcessBuoyancyBoat (#886):**
  - Calling `GetWaterLevel` through an `int`/`bool8`-returning cast makes BPI's zero heuristic weight the branch
    20:12. That gives the original's whole register allocation, but `cmp r0, #0; beq` instead of
    `cmp r0, #1; bne`. So the weight theory holds, and the original's branch was on an i1 (bool) value.
  - Floater.cpp's compile unit has no `CWaterLevel` declaration, so the DWARF doesn't fix the return type there.
  - Our `__builtin_expect` gives the branch its own row at the wrapper's column. The original's call and branch share
    column 6, so the original didn't wrap the call.
- **CBike::PreRender (#1046):**
  - In the original, `bWheelBloody[i]`'s load and address are on line 4086, column 7, with the `i == 0` compare and
    the `orreq`. `nWheelParticleFlags = bWheelBloody[i];` is not a line of its own before the test.
  - `nWheelParticleFlags`'s location list is `=4` just before the `orreq`, then `r4`.
  - 24 spellings tried. Only the inverted ternary keeps the hoisted select. Two orders with the bloody OR last also
    match, still with the ternary.
- **CVehicle::GetPlaneGunsRateOfFire (#735):**
  - ConstantFoldTerminator removes the cases that equal the default's 60 by swapping the last case into their slot.
  - The code depends on that leftover case list together with the case blocks' source order.
  - Only 24 of the 9! orders of ten separate cases give both, none of them natural.

## Next

- #735:
  - GetPlaneGunsRateOfFire needs a different source structure.
  - GetPlaneWeaponFiringStatus needs something that keeps the success block from directly following the delta
    compare.
- #811: the getters in ProcessControlInputs, OpenDoor's HideAllComps/ShowAllComps, the pEnt compare (line 3186's
  columns aren't reproduced yet), the model-first test on 8178, MakeTyresMuddySectorList's copies, and
  SpawnFlyingComponent's `zz`.
- #1162: find the by-reference use of `bRestore`.
- #886: find a natural source of a weight on an i1 branch (none in LLVM 5's heuristics).
- #966: unchanged.
- #1046: a shape that gives the `=4` location before the `orreq` and keeps the select.
