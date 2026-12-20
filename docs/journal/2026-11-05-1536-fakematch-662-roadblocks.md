# 2026-11-05: FAKEMATCH #662 gone: CreateRoadBlockBetween2Points's arms test the count

**Done:** removed the FAKEMATCH on the car-counting loop of `CRoadBlocks::CreateRoadBlockBetween2Points`. Each success
arm now ends `if (NumCars == 5) break;`, each failure branch is `else { break; }`, and the invented stop test after the
arms is gone. Also split `Gap = (Width - ...) / (...)` into the two statements the original has (926:15, 927:7; it adds
the `D0` entry of `Gap`'s location list). `make` and `make ARCH=arm64` are identical, and `Gap`, `Num` and `NumCars`'s
raw location lists and the loop's line-0 rows agree with the original's.

**Learned:**

- The plain `else break;` loop already had the right lists for `Gap` and the right line-0 rows in iterations 1-4; only
  the last iteration differed. That pointed at a fold that happens right after the unroll, not at a blocker before it.
- `FoldPHIArgBinOpIntoPHI`'s one-use check is what holds: the arm's `break` adds the `fsub` to the exit phi. GVN's
  `processFoldableCondBr` turns the dead edge's phi input into `undef` before the first InstCombine after the unroll.
  A third input of the merge phi can't work: there GVN leaves `undef` in the merge phi, and the fold refuses.
- Jump threading's clones keep stale `dbg.value`s (metadata isn't remapped). That is why the original has a `Gap` entry
  after the second arm's `vsub` only, and why it showed the fold came before that jump threading.
- `docs/symptoms/an-exit-test-in-the-arm-gives-the-subtraction-a-second-use.md`; the row in `docs/decompiling.md` §4.5
  is corrected.

**Unconfirmed:** the test's spelling. `NumCars == 5` and `NumCars >= 5` give the same object, the test leaves no row,
and a `for` bound other than the array's 5 wasn't tried. Line 670/683 for the test and three lines of `else { break; }`
fit the original's numbering but aren't proved by it.

**Left alone, not this FAKEMATCH:** `tools/dwcmp.py` still reports `bStartFire` (original `=0 =1`, ours `const=1`) on
both builds, and on arm64 an inlined `CMatrix::SetTranslateOnly@945: this` (original `w1`, ours none). Line 662's `& 1`
is at column 63, six characters later than `aCarsFacingPlayer[Num] = CGeneral::GetRandomNumber() & 1;`, and line 659's
`||` is at column 42, so that line's first operand is 34 characters long; neither was worked out (`(... & 1) != 0` and
`?:` keep the row on the `&`, so they don't explain it).
