# FAKEMATCH cleanup round 4: Automobile and Vehicle

Issues #811 (four tags) and #735, led by the arm64 oracle and the IR method (`docs/decompiling.md` §5). `make` and
`make ARCH=arm64` identical before and after; `make fakematches` 62 to 61.

(The shared `lib/armeabi-v7a/libGTASA.so` was overwritten by a relinked build between 12:12 and 12:20 UTC. This
session's first `make` compared against it and reported 699/711; the rerun after the restore is identical.)

## Done

- **#811 OpenDoor's HideAllComps/ShowAllComps: undecidable, tag removed.** Both builds lay the two empty functions out
  right after OpenDoor (`nm -n` on armv7 and arm64), which only a reference from OpenDoor does. Calls at the start of
  the body and at the end give the same code and the same line table (modulo the line shift) on armv7 and arm64.

## Learned (not solved)

- **#735 `GetPlaneWeaponFiringStatus`:** the IR edit is confirmed. I named the positive form's optimised IR
  (`if (pTarget && ... && delta_ms > 1500) { ...; return pTarget; }`) and moved its fail block (`store 1` to
  `iFireOrdnance`) before the success block, which gives the original's 776 bytes. Clang emits the success block right
  after the compare, and no pass moves it. The return crosses two scopes with lifetime cleanups (`cleanup.dest.slot`),
  and JumpThreading threads both dispatch blocks. With two predecessors it factors them into a `.thr_comm` block placed
  before the dispatch block (after the success block). With one predecessor, the threaded block would land right after
  the compare, but it would be empty and SimplifyCFG would delete it again. So a source shape has to place real fail
  code (or a non-empty block) between the compare and the success block.
- **#811 pEnt compare:** natural `if (pEnt && pDriver)` matches all of VehicleDamage with
  `-mllvm -jump-threading-threshold=5` (`docs/symptoms/jump-threading-cost-at-threshold-duplicates-a-call.md`). Line
  3215's block costs exactly 6. Line 3192's columns (call 14, `==` 43, final branch 11) fit
  `if (!((FindPlayerVehicle(-1, false) == this) && ...))` with the extra parentheses. I left it unchanged because it
  has no effect on the code.
- **#811 ProcessControlInputs getters:** all four combinations (getter or direct for the handbrake bit and for
  `m_fSteerAngle`) give identical arm64 code; arm64's own difference (16 bytes) is the
  `IsPlayerAllowedToGoInThisDirection` block. The DWARF can't tell either. The original's Automobile.cpp unit has no
  `GetSteerAngle` declaration, but neither does ours, which calls it: an inlined call that leaves no code leaves no
  DIE.
- **#811 MakeTyresMuddySectorList:** arm64 confirms the per-case copies. A single pCar/pBike is 1336 bytes there
  against the original's 1492, and the FAKEMATCH form is 1492 with the copies' registers in another order.

## Next

- #735: a source whose fail code is emitted between the compare and the success block without negating the condition.
- #811 pEnt: what in the original's line-3215 block adds one instruction of cost, or keeps the edge's pEnt unknown.
- #811 MakeTyresMuddySectorList: the declaration order of the copies that gives arm64's register order (armv7 accepts
  only pCar3..pCar0, pBike1, pBike0).
