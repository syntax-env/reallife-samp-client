# An exit test in the arm gives the subtraction a second use

Family: 4.5

**Symptom:** a fully unrolled loop whose two arms each subtract from one variable. The subtractions of every iteration
but the last have line 0, and only the last has their own lines (668:9 / 681:9); one `vsub` in the last iteration
instead of two is 4 bytes too long. A stop test after the arms can give the bytes, but the location lists and line-0
rows stay wrong: a dbg entry on each arm's `vsub` (the original only has the second arm's, because jump threading's
clones keep the stale `dbg.value`), and `NumCars`'s list ends `=1` where the original goes on to `=0`.

**Try:** the loop's own exit test inside each success arm, not only at the top: `Gap -= W; NumCars++; if (NumCars == 5)
break;`, with `else break;` for the failure (`CRoadBlocks::CreateRoadBlockBetween2Points`, #662: both builds, all
location lists). The arm's `break` puts the `fsub` in the exit phi too, a second use that makes
`FoldPHIArgBinOpIntoPHI` refuse before the unroll. After it the test is a constant: GVN's `processFoldableCondBr`
replaces the dead edge's phi input with `undef`, so the very next InstCombine merges iterations 1-4 (no location) before
jump threading splits them again; in the last iteration the merge edge is the dead one, and the arms go straight to the
exit with their lines. A third phi input can't do this: GVN leaves `undef` in the merge phi itself and the fold refuses
until jump threading has split the arms, so a condition on the failure path (`if (NumCars == Num) break;`) matches the
bytes only. The line numbers had room for it: the five lines each arm has beyond `if`, `{`, `Gap -= W;`, `NumCars++;` and `}` fit
the test and `else { break; }` (unconfirmed: the test leaves no row). When a fold has to happen just after an unroll, look for a use
or edge that only the unroll makes dead. `tools/dwcmp.py` passes every one of these forms: diff the raw ranges of
`llvm-dwarfdump -c`.
