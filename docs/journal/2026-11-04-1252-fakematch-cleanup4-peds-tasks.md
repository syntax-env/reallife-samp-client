# 2026-11-04: FAKEMATCH cleanup round 4, peds and tasks

Batch: #1422 (PedGroup.cpp), #1127 (PedIntelligence.cpp), #1008 (TaskBasic.cpp), #1285 (TaskCarUtils.cpp); #1319
(Ped.cpp) not reached. arm64 oracle first, then `-print-after-all`. One FAKEMATCH closed (comment only, `make`
identical on armv7 and arm64).

## Done

- **#1008** `CTaskComplexSunbathe::CreateFirstSubTask`: closed as the original's shape. Line 2849's three columns
  are exactly `if (!bShouldLoadSunbatheAnims && !m_pBeachAnimBlock->m_loaded)` at four tabs: the branch at 9 (the
  condition's start), `m_pBeachAnimBlock` at 39 = 9 + len("!bShouldLoadSunbatheAnims && "), `m_loaded` at 58. So
  the "guessed" first `return NULL` is the original's statement (mis-indented). The block after it needs its own
  `return NULL` path too: falling through (`if (bShould) return PAUSE;` only), `if (!beach && bShould) return PAUSE;`
  and a bare `if (!beach) return PAUSE;` all give 360/448 bytes (armv7/arm64); `if (!bShould) return NULL; return
  PAUSE;` matches as the current form does.

## Learned

- **#1422**: the FAKEMATCH's account holds in the IR. After the second SimplifyCFG the natural switch and the
  FAKEMATCH differ only in the fire tests' predicate (`ne` hoisted in the first SimplifyCFG, before InstCombine
  could flip it, against `eq`) and use-list order. An `if`/`else` on `X == 15 || X == 16` (or `>= && <=`, casts,
  `15u`) has no dead code, matches arm64 788/788 and is one `uxtb` off on armv7: the `||` keeps the first
  SimplifyCFG from hoisting (the then-block has two predecessors), but InstCombine narrows the compares to i8
  before the chain is merged. The original's rows (`ldrb` at the field's start = the zext's location; `subs`, `cmp`,
  `bhi` all at 1932:71, an operator to the right of the field) say: a chain merged on i32. `X - 15u == 0 ||
  X - 15u == 1` matches both architectures (InstCombine leaves a multi-use `add` alone) but puts the `subs` at its
  `-`; inline functions returning the constants don't help (InstCombine puts the call operand first, so after
  inlining the compares are `icmp eq 15, %conv`, which SimplifyCFG won't merge). Symptom:
  `docs/symptoms/range-test-rows-tell-switch-from-or-chain.md`.
- **#1127**: in LLVM 5 `DILocation::getMergedLocation` returns the location only when both are identical, else
  none; BranchFolder's tail merge and SimplifyCFG's sinking/hoisting use it, and GVN's load PRE gives its new loads
  no location. So the original's line-0 `movs r0, #1` and line-0 test `ldrh` are instructions merged from two
  different locations (or created by GVN PRE), not plain statements. The `= 1` block (0x4ba044) has the frame
  test as its only predecessor and the two tail-duplicated `= 2` blocks branch into its `strh`.
- **#1285**: the chain with `else v2DToBackRight = CVector2D(999.0f, 999.0f);` (1012/1312), with
  `bFreeDoor = bFreeDoor;` in the else (1012/1296) and the whole chain `== true` (996/1328) don't match.

## Next

- #1422: what keeps `X == C1 || X == C2` from being narrowed before the second SimplifyCFG (constants that fold
  only after the first InstCombine, a compared value that isn't visibly a `zext` then).
- #1127: which two `m_nStuck` stores / loads the original merged (two source statements at different lines).
- #1319 untouched this round.
