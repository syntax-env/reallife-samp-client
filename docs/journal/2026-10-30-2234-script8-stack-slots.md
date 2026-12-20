# 2026-10-30: script8 variables from the DWARF's stack locations

Another pass on `wip/Code/Control/script8.cpp` (#107) with the casediff and locals tools from the tooling PR #795.
ProcessCommands1400To1499 is still 9332 bytes against 9308 (the unit's matching count is unchanged), but the cases
that differ went from seven to three.

Done:
- Cases 1441, 1442, 1446 and 1447 differed only in stack slots. The original's DWARF gives each local CVector one
  home (`DW_OP_breg13 SP+N` in its location list): TempVec at sp+0x2f8, VelocityVector at sp+0x2b8,
  CurrentObjectSpeed at sp+0x30, and NewCoors has no location at all. Reading the cases against those homes: 1441
  accumulates the turn speed in TempVec and rotates the increment in VelocityVector, 1442 rotates VelocityVector,
  1446 works on TempVec and 1447 on CurrentObjectSpeed (the draft used CurrentObjectSpeed, TempVec and NewCoors).
  The slot order also gives line 86's declaration order (ObjRightVec, ObjUpVec, ObjForwardVec: higher slots are
  earlier allocas). All four cases now align.
- The DWARF lists only one block-level task pointer (line 3335, case 1481); every other case assigns the
  function-scope `CTask *pTask`. Using it in 1483 fixed that case's swapped registers (the typed block-local
  pointer changed the order of the values).

Learned:
- A switch handler's locals are mostly function-scope, so a near-miss draft can use the right logic with the wrong
  variables: compare each local's `DW_OP_breg13` home with the slots the case uses (llvm-dwarfdump on the original
  and on our object) before suspecting stack coloring or frame layout.
- Out-of-line blocks that come in two groups ordered by case are placed by frequency (MachineBlockPlacement takes
  the hottest ready block): a block in the second group has a lower frequency in the original.

Next: case 1456's fail block (the line table puts its range test one tab deeper, inside something that left no
code) and the second group of out-of-line blocks (1416, 1415/1416, 1482, 1485, 1487). The draft's first comment has
the details.
