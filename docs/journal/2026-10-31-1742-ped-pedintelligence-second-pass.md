# 2026-10-31: Ped.cpp and PedIntelligence.cpp, second pass (chunks #154, #159)

**Done**

- `wip/Code/Peds/Ped.cpp` 132 → 133 of 149: `GiveWeapon` matches with the `AddWeaponModel` argument written as the
  draft's other three copies write it, `GetWeapon()->GetWeaponType()` (`m_WeaponSlots[m_nCurrentWeapon]` also
  matches; `m_WeaponSlots[nSlot]` loaded the type through the slot pointer and moved every register). Same DWARF for
  both shapes, so the choice follows the unit's other copies.
- `wip/Code/Peds/PedIntelligence.cpp` 186 → 188 of 204: `IsFriendlyWith` and `AreFriends` (the ped-type compare is the
  first `||` operand: line 4864's columns; the binary tests the bitmask first).
- `IsScanPermitted` now byte-identical except its tail call to `FindRespectedFriendInInformRange` (which isn't 188 bytes
  yet): `bool bIsPermitted;` assigned in the mission block (its DWARF location list starts there) and the two flag tests
  as `if (a && b) bIsPermitted = true;`; `if (!ped.IsAlive())` (the `!` at column 5 of line 2096).
- `ScanForAttractorsInPtrList`: a logic fix. The original tests `bHasExploded` and `GetIsStatic()` only for objects
  (both at line 751: `cmp #4; bne` jumps straight to the model info); the draft tested `GetIsStatic()` for every
  entity. Now `if (bHasExploded || !GetIsStatic()) continue;` inside the object block; only `ands` vs `tst` is left.

**Learned**

- `FindRespectedFriendInInformRange`: Early CSE already has `!flag && i < 16` as one `and i1` in the loop header, which
  JumpThreading can't thread, so ours keeps the flag test the original doesn't have. Every flag position (first,
  middle, last, none), with `break`, `continue`, `i = N`, `return true` or nothing gives 166-206 bytes; none gives the
  original's unrotated loop without the flag test. The DWARF's `bFoundFriendInRange = const 0` is in ours too.
- Line columns calibrate per function: `ScanForAttractorsInPtrList` and `ProcessStaticCounter` are space-indented
  (`while` at column 5, `if(` without a space), `IsFriendlyWith` tab-indented.
- `ProcessStaticCounter`: the wrap check's store becomes a select in the SimplifyCFG right after InstCombine, before
  inlining, whether the tolerance is a frontend constant or a load (definition moved after the function).
- Symptoms: `docs/symptoms/flag-local-declared-where-its-location-list-starts.md`, and the integer case added to
  `or-of-fp-compares-reordered-by-merge-and-split.md`.

**Next**

- `FindRespectedFriendInInformRange` (unlocks `IsScanPermitted`): find what keeps the original's header test to
  `i <= 15` alone with the flag's `orr` loop-carried; IR surgery on the `and` in the header is the next step.
- `ScanForAttractorsInPtrList`'s `ands`: the and and its branch end up in different blocks in the original.
