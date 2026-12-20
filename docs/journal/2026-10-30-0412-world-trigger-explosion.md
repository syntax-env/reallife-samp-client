# 2026-10-30: Code/Core/World.cpp: TriggerExplosionSectorList and three more matches (#136)

**Done**

- Drafted `CWorld::TriggerExplosionSectorList` (2856 bytes) from the binary; it matches. `wip/Code/Core/World.cpp`
  goes from 85 to 88 of 90 functions: also `CameraToIgnoreThisObject` (with its three inlined copies) and
  `GetIsLineOfSightClear`. Left: `ProcessLineOfSight` (same size, one `vmul` operand order twice) and
  `ProcessVerticalLineSectorList_FillGlobeColPoints` (4 bytes over); the draft's first comment has what was tried.
- `CEventDamage` gets `friend class CWorld` (`TriggerExplosionSectorList` passes `m_pedDamageResponse` directly;
  no accessor is inlined in its DWARF).

**Learned**

- The vehicle path of `TriggerExplosionSectorList` assigns the function-scope `LocalStrength` (not the block's
  `fForce`): the register holding the loop-carried local ends that path holding the force, so the statements must
  write the local (`docs/symptoms/loop-carried-local-overwritten-in-one-path.md`).
- `VEHICLE_EXPLOSION_THIS_EXPLODING_MULT` and `VEHICLE_EXPLOSION_STD_MASS` are listed at function scope with no
  location: written as non-const `static float`s (folded by GlobalOpt). When the unit moves to `src/`, check they
  leave no symbol behind.
- `cmp #1; bne` vs `cmp #0; beq` on an inlined bool helper's result can come from the cleanup scopes around the
  call: `DiCo` declared once before the diagonal `if` instead of in each half (as the DWARF has it) flipped 8 tests in
  `GetIsLineOfSightClear` (`docs/symptoms/bool-test-polarity-from-cleanup-scopes.md`). Found by printing which block
  follows each test after every pass (`-mllvm -print-after-all`): jump threading set it.
- `CameraToIgnoreThisObject`'s out-of-line and inlined copies both match with `if (bPedMode) return false; return
  true;` style cases (`docs/symptoms/switch-case-return-as-if.md`), as tonight's lead about bool helper returns said.
- `ProcessLineOfSight`'s `vmul` order is Reassociate's rank (lower rank on the left); in ours DiCo's loads are fresh
  in the else block and outrank the product. `FillGlobeColPoints`' extra register is a second (`CEntity**`) phi of the
  node from InstCombine's bitcast-of-phi fold on `GetPtr`'s load.

**Next**

- `FillGlobeColPoints`: find a shape where the node isn't phi'd twice (an incoming load with a second use stops the
  fold, unconfirmed); `ProcessLineOfSight` could then go in `config/nonmatching.csv` and the unit to `src/`.
