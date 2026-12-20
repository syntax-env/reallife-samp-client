# 2026-11-06: #1606, the intent read of Init_overlay.cpp

**Done:** started from dwcmp's differences, then read the file in order. No `dwcmp` difference is new; these went away
on both architectures: `CPopCycle::Initialise`'s `Zone` and `Time` were swapped (`Zone` is the outer counter over the
zone types and `Time` the 12 times of day; the comment saying the names were backwards was wrong), `LoadPedGroups` keeps
`start` across the loop and ends with `start = end` as `LoadCarGroups` does, `CameraCreate` assigns its unused `rect`,
`LoadHandlingData`'s `veh` starts at 0, `LoadWeaponData` regained `pModelInfo`, `int16 WeaponTypeSlot`, the order of
`WeaponTypeSlot`/`nSkillLevel` in the `else`, and lost two blocks of ours (`BASE_FRAME`, `nFindAnimGroup`). Its weapon
skill slots use `GetWeaponInfo`'s spelling and its 11...31 are `ANIM_ATTACK_PYTHON...ANIM_ATTACK_SPRAYCAN`.

**Learned:** `bAssocWeaponModel` is `DW_AT_const_value 0`, yet the code clearly sets it. A const needs one surviving
`dbg.value`, at the scope's start, so the variable is initialised at its declaration, and every later assignment lost
its `dbg.value` with an emptied block. See `docs/symptoms/const-local-assigned-in-empty-blocks.md`. dwcmp's `order:` on
locals of one source line isn't the declaration order: `CPopCycle`'s DWARF lists `nMaxNumCars` first, but the stack slots
need `nMaxNumPeds` declared first.

**Unconfirmed:** `LoadWeaponData`'s `else { bAssocWeaponModel = false; }` and the reset at the loop's end. They give the
original's code and DWARF, and the lines have room for them, but per-branch assignments do too. The `and` of the flag is
at 4781:4 in the original and on our `&&`; no shape tried moves it. `LoadHandlingData`'s `token` at 2537 and 2611 still
lacks the original's `sp+0x58` range on armv7 (a difference from before this read); not chased.
