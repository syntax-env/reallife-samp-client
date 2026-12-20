# 2026-11-02: FAKEMATCH cleanup, round 2, batch R1 (maths, events, phones, transmission, water creatures)

## Done

Three FAKEMATCH markers gone, one replaced by a shape that follows the line table (`make` identical throughout;
`make fakematches` 118 to 115):

- **#206** `Matrix.cpp`: `RotateX`, `RotateY` and `RotateZ` in the DWARF's form (`float ca`, `float sa`,
  `float tmp[8]`, two statements per line in the original, then the stores); `dwcmp` is clean for all three. RotateY's
  second statements are `tmp[1] = -sa * xx + ca * zx;`: their operators sit one column further right than RotateX's,
  and the unary minus gives Reassociate the original's `xx * sa`. No header changed.
- **#215** `Events.cpp`: `InformRespectedFriends` as the DWARF's blocks (`informFriends`, `nRespectedNext`, `vDiff`,
  `pCopy`, `const int N = 16`), nested `if`s instead of `continue`s and `i++` at the end of the body (line 777, the
  `while`'s `&&` at column 12). Matched on the first try; `dwcmp` clean.
- **#239** `WaterCreatures.cpp`: the speed-burst reset in line order (speed update, then `if (...) m_speedBurstMult =
  0;`) with `MAX` instead of `CMaths::Max`; the function's other `Min`/`Max`/`Abs` are the macros too (dwcmp's
  `calls-extra` pointed at all three).
- **#233** `phones.cpp` (still a FAKEMATCH, closer to the evidence): `CPhoneInfo::Update`'s case bodies are in the
  line table's order now (4-6, 8, 9; dwcmp's `calls-moved` gone). With that order the only difference was the literal
  pool (the hoisted GOT loads); permuting the `switch` in unoptimised IR showed every case list that starts with 8
  matches. Two removed cases give that: `case VACANT: break;` between 4-6 and 8, and a first case whose body empties
  only after SROA (`bIsRinging = false;`). Values and that body are guesses.

Not solved: **#238** (`cTransmission::CalculateDriveAcceleration`'s clamp). Released with notes.

## Learned

- `docs/symptoms/unary-minus-in-the-columns-sets-reassociate-order.md`: count operator columns against a matching
  sibling; one extra character is a sign.
- `docs/symptoms/case-list-from-a-case-emptied-after-sroa.md`: the empty-label mechanism can only put the current
  last case into a slot; a case emptied by a later pass gives a second round. The list a switch needs can be found
  directly by permuting its cases in `-Xclang -disable-llvm-passes` IR and compiling the `.ll` with `tools/cc.sh --c`.
- `docs/symptoms/inline-call-stops-store-forwarding-icmp-narrowed.md`: an inline helper's call is still a call at
  the first EarlyCSE, so loads after it aren't forwarded; InstCombine then narrows a compare of two `zext`'d `uint16`
  loads to i16 (operands swapped). A macro keeps the store forwarded.
- #238: the first SimplifyCFG merges `x < 0.1f || x > 1.0f` into one `or` branch, so the then-block has one
  predecessor and the jump-threading explanation in the issue can't apply; the then-block itself must compute
  `x < 0.1 ? (x > 1 ? 1 : 0.1) : 1`. `x = (x < 0.1f && !(x > 1.0f)) ? 0.1f : 1.0f` under the `if` also matches, which
  is no more natural than the current form. Line 308 has one column for every instruction (the `1 - fVal * inertia`
  and the clamp), so it is one macro invocation.

## Next

- #233: look for what the dead code was (the DWARF lists `bIsRinging`, `bWasRinging`, `OldVal` without a location and
  `NewVal` in `r0` at 297 and 416, the `/ 1880` lines); the 4-6 and 9 bodies probably compute `NewVal` and test
  `NewVal & 1`.
- #238: an expression macro on line 308 that yields the four selects.

**Corrected (2026-11-05):** `CPhoneInfo::Update`'s case list needs no case emptied after SROA, and "starts with 8" is too loose: see `2026-11-05-1543-phones-update-exhaustive-switch.md`.
