# 2026-11-06: #2023, the dead use of vPreviousTarget

**Done:** `CTaskComplexGoToCarDoorAndStandStill::ControlSubTask`: `vPreviousTarget` is a plain `= m_vTarget` copy again, not the three-float constructor. What keeps its address is a use of the local between lines 512 and 519, spelled as an empty `if`; that `if` is still FAKEMATCH, since its test can't be read. `p`'s two DWARF blocks (519-522, 571-573) are in the source now.

**Learned:**
- The columns do tell the spelling: `iNewTargetDoor`'s store is 485:21 and a store takes the name's column (ours confirms it), so `int` starts at column 17, and `const CVector vPreviousTarget = m_vTarget;` from there has `m_vTarget` at 49. The parenthesised form would have it at 47. This assumes lines 483 and 485 share an indent, and the file's indentation is uneven further down, so it's strong evidence, not proof. It corrects the note on the issue that the columns can't decide.
- The DWARF has a nested block at both `SetTarget` sites: `dwcmp --scopes` shows `p`'s block excluding line 512's instruction, and 519-522 sit at column 25 against 512's 21. Neither block has a test in either binary. Lines 513-518 and 568-570 are empty in the line table.
- Nothing else about the use can be read: with the `if` and with `(void)`, on `vNewTarget` or `m_vTarget`, with `iPreviousTargetDoor` or without, the bytes, line rows and normalised `llvm-dwarfdump -c` output are the same. With no use, armv7 still matches and arm64 misses (1264 bytes against 1276). In the IR, the alloca outlives SROA because `operator!=` isn't inlined yet.
- `if (cond);` followed by a block would explain the shape at both sites (a test that controls nothing, then an indented block). **Unconfirmed**, and no binary can show it.

**Next:** two more DWARF differences in this file, which change no code and were left alone: `IsVehicleInRange` has `vVehiclePos`, `vPedPos` and `FromSubtract` in the original against our `operator-`, and `vDiff:437` shares a block with `blocked` that starts at +0x74 in the original (ours is one block deeper).
