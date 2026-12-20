# CamControl: remove the AlwaysTrue FAKEMATCH at original line 9983

Closes #1360. Removed `AlwaysTrue()` and its call without adding another helper, volatile access, assembly patch,
or local variable. All 218 functions in Camera.o still match, and the relinked ARMv7 library is byte-identical.

The source now uses `PretendPlayerInAGarage == false` in the outer weapon-mode condition and restores the inner
`if (!m_bPlayerIsInGarage || !PretendPlayerInAGarage)` around the aiming block that declares DistToUseRePedStatus
(original line 10020). This inner condition is redundant under the outer equality and eventually disappears.
The interaction between the two conditions is essential: changing either one alone retains the mismatch.

## Why the original conditions merge after EarlyCSE

Before the first module InstCombine, the outer equality and inner negation use the same i1 trunc of the i8 flag.
The first EarlyCSE shares that trunc but cannot derive its value from the outer promoted integer equality.
InstCombine then produces two identical comparisons:

```llvm
land.lhs.true1652:
  %tobool1653 = icmp eq i8 %PretendPlayerInAGarage.2, 0
  %cmp1655 = icmp eq i8 %PretendPlayerInAGarage.2, 0
  br i1 %cmp1655, label %if.then1656, label %if.end1853

; later, in the inner garage condition:
lor.lhs.false1724:
  br i1 %tobool1653, label %if.then1726, label %if.end1850
```

There is no CSE pass between that InstCombine and module-level SimplifyCFG. The second comparison controls the
outer flag branch; the first feeds a different block. `FoldBranchToCommonDest` therefore cannot speculate the
flag block: the preceding comparison's user is outside the block (`User->getParent() != BB`).

After inlining, the second EarlyCSE shares both comparisons with an earlier garage test and removes the
redundant inner condition. The following SimplifyCFG merges the branches as an OR of exit conditions:
`or(mode_zero, not flag_test)`. Reassociate puts the flag first, but the later InstCombine puts the comparison
before the NOT (`getComplexity`: comparison 5, NOT 4). This gives the original mode-first instruction order.

Without the inner guard, module SimplifyCFG folds the tests early into an AND. Reassociate puts the earlier
flag comparison first; both operands are comparisons, so later InstCombine retains that order. The function
has the correct 13356-byte size but differs at +0x1b6a. An invented inline call was unnecessary: the missing
use of the flag already accounts for the delayed fold.

## Source and debug checks

- The original DWARF records the flag as native bool and the weapon mode as signed Int16; no type change is needed.
- Parenthesized conditions account for original columns 27 and 51 without requiring another lexical scope.
- Comparing DWARF types, scopes, frames, local location lists and inlined location lists reports the same
  pre-existing differences as the matching baseline: five folded statics, a moved operator* call and an inlined
  `this` location. No new discrepancy was introduced.
- Alternative predicate spellings, zone-flag assignments, first-person branch nesting and bitwise boolean
  operators did not produce the final solution. Distributed guards produced matching code but were discarded
  in favor of the ordinary outer condition and the inner garage condition.

## Validation

Compiled the complete Camera.cpp with `tools/cc.sh` using the original Windows NDK r15c compiler under Wine,
and separately with the assertions-enabled r15c compiler for pass traces.

- `tools/funcdiff.py`: **218/218 functions, 148160/148160 bytes match**.
- `tools/graft.py` plus the generated `link.sh`, with only Camera.o replaced in an isolated copy of the original
  split objects: `cmp` confirms the **whole ARMv7 libGTASA.so is byte-identical**, including relocations, data,
  symbols and debug information.
- Original and rebuilt SHA-256:
  `798751ae5cc0f3b7a65f63b70e23879bc1d4c6c28af914f539fcb47ee553adb7`.
- `tools/format.sh --check src/Code/Core/Camera.cpp` and `git diff --check` pass.

Only Camera.cpp and the investigation/symptom documentation changed; no headers or other translation units
were modified.
