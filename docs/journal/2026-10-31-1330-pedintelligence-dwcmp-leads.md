# 2026-10-31: PedIntelligence.cpp, leads from the DWARF and the line table (chunk #159)

**Done**

- `CPedStuckChecker::TestPedStuck`: `float fZ2, fZ1;` in the DWARF's order (no code change).
- `FindRespectedFriendInInformRange` rewritten from the line table's columns: nested `if(pNextPed)` and
  `if(nRespected & CPedType::GetPedFlag(...))` (4149:6, 4151:7/20), `i++` on its own line (4148:4),
  `if(f2 < (d * d)) { bFoundFriendInRange = true; break; }` (4156:11/14/40, the `break` at 4159:6, depth 5).
  196 bytes against 188 but idiff 0.977 (was 0.646): only ours' `!bFoundFriendInRange` test at the loop top is
  left. Line 4145's columns fit `while(i<N && i<m_iMaxNumFriendsToInform)` exactly, but without the flag in the
  condition the code shrinks to 176; `i = N` instead of the `break` gives 188 bytes at 0.88.
- No new matching functions (186/204).

**Learned**

- `ScanForCollisionEvents`' fHitSpeed chain: `-mllvm -print-after-all` shows the first SimplifyCFG after inlining
  sinking the three DotProducts' z term (load, fmul, fadd; two phis), before InstCombine folds the `-1.0f *`
  into the original's `vsub`. Swapping one DotProduct's arguments makes the sinking unprofitable (the function
  gets the original's 2888 bytes) but turns the fmul operands round (0.95), so the original stopped the sinking
  some other way. The DWARF has an unused `uint16 nForceStep` (const 0, line 3338) next to `fHitSpeed`.
- `TestPedStuck`'s fZ selects: the original compares `GetIsLineOfSightClear`'s result with `cmp r0, #1` and
  if-converts a diamond; ours `cmp r0, #0` and a speculated load.
- The DWARF has `CPlaceable::SetOrientation(float, float, float)` as `CVector vec = GetTranslate(); SetRotate();
  m_pMat->Translate(vec)` (`CMatrix::Translate` inlined); `src/Code/Core/Placeable.h` uses `+=`. Not changed: 25
  inlined copies elsewhere would need checking.
- `IsFriendlyWith` (88 against 86): `!= 0`, if-statement and operand-order variants of the return all give 88
  bytes; the original's three-way phi (a hoisted `movs r4, #1`) isn't reproduced.

**Next**

- The `Placeable.h` SetOrientation shape (check its users with `make`), the fHitSpeed sinking blocker, the loop
  condition of `FindRespectedFriendInInformRange`.
