# 2026-11-06: Pad.cpp's closing intent pass

**Done** (#1595, closing): every function of `Code/Core/Pad.cpp` read top to bottom; `tools/cuenums.py` now has
nothing only on one side, and `tools/dwcmp.py -a --types --inlined --scopes` lists only two location-list hints.
Both builds stay identical.

- Scopes: nine functions declared a pointer in the function's scope where the original has a block. Most are
  condition-variable ifs (`if (CWidgetPlayerInfo *p = ...)`). The line table's columns show the declaration's name
  where an `if (` would put it. `GetExitTargeting` runs its whole body under `if (CPlayerPed *pPlayer = ...)`. Its
  bytes only stay with `else return false;` after that block. A `return false;` after the block moves the
  `DisablePlayerControls` test before the prologue (shrink-wrapping) and reorders the blocks.
- `CWidgetButtonHydraulics::HydraulicStates` was in the original's compile unit only. It sits in a
  declaration-only class DIE, so something in the unit used an enumerator in an expression. The two
  `switch (eSuspensionState)` statements became `==`/`||` chains. That gives the same bytes and puts the enum in
  the DWARF, and `GetCarGunLeftRight`'s line table has the first `||` at 2376:67, where that `if` puts it.
- `EditCodesForControls` declares a function-local `struct KeyMapping { OSKeyboardKey oskey; RwInt32 keyCode; }`
  and an unused `KeyMapping mappings[36]` (no location in the DWARF). We declare them without the unknown
  initialiser.
- `CMouseControllerState`'s constructor doesn't inline `Clear()` in the original. Setting the seven flags with a
  chained assignment matches armv7 and arm64. The original's merged store is at the line's first `=`, and ours is
  at the sixth, so the exact spelling is unconfirmed.

**Learned**

- `=0 =1` in `dwcmp --loclists` (a bool that is constant false, then constant true) is `if (a && b) x = true;`,
  not `x = a && b;` or `if (a) x = b;`. Three locals here (`bHasHydraulics`, two `bJetpackButton`s) matched it with
  the same bytes. `=0 d0` on a float is an initialiser (`float Distance = 0.0f;`). A missing `=0` before `d0` is the
  `x = cond ? 0.0f : x;` form, not `if (cond) x = 0.0f;`.
- A merged run of byte stores takes the location of the second store in program order. That's `m_bRightButton`'s
  `=` for separate statements in field order, and the sixth `=` of a chain (evaluated right to left).

**Next**: nothing for #1595. The remaining hints (`nAccelerometerModifier` has no location in the original, and
two inlined `this` kept in `r1`) are explained in the issue.
