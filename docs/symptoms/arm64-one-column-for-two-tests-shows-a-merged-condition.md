# One column for two tests shows a condition SimplifyCFG merged

Family: 4.2

**Symptom:** on arm64 a block is placed elsewhere than ours (`CAutomobile::ProcessAI`: the strong-grip `else` of
the centre-of-mass test after the in-air code, where ours puts it right after the `then` block), every instruction
otherwise the same. In the original, two tests of one `if` (`cbz x22` for `pPad` and the `ldrb`/`cbnz` of
`nNoOfContactWheels`) share one row (`6339:30`) where ours has a column for each operand.

**Try:** the operand order that lets SimplifyCFG merge the two tests into one `or`/`and` (`FoldBranchToCommonDest`):
the test with the load first, the cheap one (a pointer or a value already in a register) second
(`nNoOfContactWheels == 0 && pPad && ...`). The merged `br` gets the `&&`'s location, codegen splits it back into two
branches in the cheap-first order, so the code looks the same; but the merged branch has no heuristic probability
(50%) where `pPad != NULL` alone had the pointer heuristic's 62.5%, and the block frequencies change the placement.
Found from the IR: merging the two branches by hand into `or i1` moved the block; a `!prof` sweep on the earlier
condition showed the original needs a lower frequency for the `else` block.
