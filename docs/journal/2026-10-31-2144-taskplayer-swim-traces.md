# 2026-10-31: TaskPlayer's swim functions match from the debug traces; PlayerPed shapes from the DWARF

**Done:** chunks #177 and #160 (pass with the assertions-enabled compiler's traces).

- `wip/Code/Task/TaskPlayer.cpp`: 36 to 38 of 39 compiled functions.
  - `CTaskSimpleSwim::ProcessControlInput` matches. The dive-angle clamp (line 2054) was never the clamp's shape: the
    `-print-after-all` trace shows the first InstCombine folding `fcmp (phi K, x), lo` into the phi, which
    `FoldOpIntoPhi` only does when `isPotentiallyReachable` proves the phi's input block unreachable from the compare,
    and that search gives up after 32 blocks. Ours had 31 blocks after the clamp; the original has one more. The
    DWARF gave it: `fReturnRate`'s location list is const 0.95 over the whole tail, so it is declared `= 0.95f` and
    set by an if/else (`!= JUMP && != DIVE` gets 0.92, else 0.95; the columns, `&&` at 29 and at 35 in line 2223,
    also say `!=` without spaces and UNDERWATER tested before CRAWL). The function then differed only in its literal
    pool's order: an empty `case SWIM_JUMP: break;` before DIVE (lines 1959-1963 are empty in the line table) makes
    SimplifyCFG's `removeCase` move the IDLE/BREAST/CRAWL group to the front of the case list, which changes
    instruction selection's block order and the pool's numbering. Which state the empty case names is unconfirmed.
  - `ProcessEffects` matches: a **logic fix**. The splash sound (`AddAudioEvent(74, ...)`) is inside
    `if (fxSysPtr) { ... }` with `PlayAndKill` (the `cbz` skips both calls; line 2905 is one tab deeper). The
    "merged tail in the other block" was this.
- `wip/Code/Peds/PlayerPed.cpp`: no count change (100 of 106). Shapes from the DWARF with no byte change:
  `CanIKReachThisTarget`'s flat distance as `CMaths::Sqrt((a-b)*(a-b) + (c-d)*(c-d))` (the columns fit that
  expression exactly; no CVector2D or operator- in the DWARF), `GetWeaponType()` where the DWARF has it, and
  `ClearWeaponTarget` through `GetPedType()`. The first comment has new leads for SetRealMoveAnim (`tools/dwcmp.py`)
  and HandleTapToTarget (which constants MachineLICM hoists).

**Learned:**

- A near-miss in a compare that "every spelling gives the same way" can be a pass's search limit: count the blocks
  after the code (`docs/symptoms/clamp-compare-folded-when-few-blocks-follow.md`). The same clamp shape matched early
  in the function and not near its end.
- Literal pool order follows instruction selection's reverse post-order, which a removed switch case changes
  (`docs/symptoms/removed-switch-case-reorders-the-literal-pool.md`).
- Check what a `cbz` skips before calling it if-conversion
  (`docs/symptoms/call-outside-a-null-test-it-belongs-in.md`).

**Next:** `ProcessPlayerWeapon` (the last TaskPlayer function; `nAttackCombo`'s location list, const 0, 0xc, 0xb, 2,
is the lead); PlayerPed's SetRealMoveAnim from dwcmp's list, ProcessWeaponSwitch's structure, HandleTapToTarget's
hoisting (`-debug-only=machinelicm`).
