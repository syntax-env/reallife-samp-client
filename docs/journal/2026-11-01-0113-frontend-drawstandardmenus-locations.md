# Frontend: DrawStandardMenus' locals follow the DWARF; register allocation still open (chunk #56)

## Done

- `wip/Code/FrontEnd/Frontend.cpp` (still 44/45; `CMenuManager::DrawStandardMenus` 8980 of 9016 bytes, idiff 0.81,
  no byte change): the locals' location lists now agree with the original's wherever they are constants.
  - `OptionHighlighted` is `const 1` from the function's start and `const 0` from just after the
    `m_EditingControlOptions` load: the source sets it `true` before the first `CFont` call and line 997 is
    `if (m_EditingControlOptions) OptionHighlighted = false;` (SimplifyCFG speculates the `const 0` dbg.value into
    the load's block). The sliders test `OptionLoop == CurrentOption && OptionHighlighted` (the draft had the flag
    inverted: false by default, `!OptionHighlighted` in the tests; same code, the names now mean what they say).
  - `Y` is `const 0` from the function's start too (set next to `OptionHighlighted`, after it: the DWARF lists
    `OptionHighlighted` before `Y`), not before the loop.
  - `starting_count` has no location at all: `Int32 starting_count;` then `if (...m_aEntries[0].m_nAction == 1)
    starting_count = 1; else starting_count = 0;` (a `= 0` initialiser leaves `const 0`/`const 1` ranges; the if/else
    becomes a `zext` that dies once `starting_count == 1` folds back to the compare, taking its dbg.value with it).
    The line table agrees: line 1012 (the declaration) has no code, line 1013 has the condition's columns 6 and 42
    (the `]` of `[0]`).
  - `IsCloudSlot` (`const 0` in the DWARF) is assigned `tempOptionLoop == 6 || tempOptionLoop == 7` after
    `tempOptionLoop`: the original's `orr r10, r9, #1` has line 1100, a line with no branch, while the `cmp r10, #7`
    that follows has line 1102 (the `if` that spells the test out). The colour test at 1169 is
    `else if (IsCloudSlot && OptionLoop != CurrentOption)` (its columns 13/25/42 fit that text exactly). The
    assignment's dbg.value dies the same way as `starting_count`'s.
  - `xbound` and `y_pos` start at `const 0` at the switch (`Int32 xbound = 0; int8 y_pos = 0;`), and `y_pos` is 95
    for the music slider and 125 for the others: `y_pos = 95;` per case, `StretchY(y_pos)` and `StretchY(y_pos + 25)`
    for the slider's and the hover box's Y.

## Learned

- An instruction whose line is a statement with no branch of its own, followed by a compare on the next `if` line,
  is a condition CSE'd from an assignment to a local whose location vanished
  (`docs/symptoms/cse-condition-line-from-an-assignment.md`).
- What is left is register allocation, and the traces show it starts before the allocator (corrected 2026-11-01-1450: it was source, see that entry; the `0xff` reasoning below is wrong):
  - `cc-debug.sh -mllvm -debug-only=regalloc`: `this` is dequeued first (hinted to `r0`, the largest range) and takes
    `r4`; `OptionLoop` has no hint, so it waits for all the hinted ranges and can't evict `this`
    (4.84e-3 against 7.94e-3). In the original `this` is in `r8`, `OptionLoop` in `r4` but spilled around the
    save-slot block (`strd sl, r4, [sp, #0x168]` before the `m_Unknown9` range test), and `ArrowPosition` in `r4` in
    the arrow code; ours keeps `ArrowPosition` on the stack.
  - `-debug-only=machine-licm`: ours hoists the CRGBA alpha `t2MOVi 255` of the header's `SetDropColor` and CSEs every
    later one into it (one vreg live through the loop, `r6`). The original has no `0xff` in the preheader and each
    `movs r0, #0xff` carries its own line (1027, 1036, 1041, 1045, 1052, ...), which a rematerialised copy of one
    hoisted instruction would not: the original never hoisted them. MachineLICM always hoists a rematerialisable
    instruction unless it is cheap and feeds a loop PHI (`HasLoopPHIUse`), or its block isn't visited (a dominator
    with 25 or more successors). Unexplained so far.
  - The FP constants are hoisted in the same order except `70.0` (`Y += 70.0f`): ours hoists it right after the
    header's, the original last. MachineLICM walks the dominator tree in DFS order, and ours reaches the latch first
    because InstCombine turned `m_nAction != 1` into `== 1` with the latch as the first successor. Inverting that
    branch in the IR moves `0.0625` to the original's place but then `70.0` isn't hoisted at all (register pressure).
  - IR surgery sweep over all 95 single-use `icmp` branches (invert the predicate, swap the successors, compile with
    `-disable-llvm-passes`): only the `InOptionsMenu` test (line 1039) moves `this` to `r8` (ratio 0.834), and a
    greedy search over further inversions plateaus there. Its source text is the original's (columns 21/35/38/7), so
    this is a side effect, not the fix; `InOptionsMenu == true` does the same but tests `cmp #1` where the original
    has `cbz`.

## Next

- Find why the original's alpha `0xff` constants weren't hoisted (a loop PHI use, or a block MachineLICM doesn't
  visit): compare the MIR around the first `SetDropColor(CRGBA(0, 0, 0, 255))` (`-print-before=machinelicm` is rejected
  by the option parser; `-debug-only=machine-licm` works). Matching that should
  change the pressure the allocator sees.
