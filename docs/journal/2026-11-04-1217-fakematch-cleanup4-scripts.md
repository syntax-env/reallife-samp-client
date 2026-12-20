# FAKEMATCH cleanup round 4: script8, script12, Transmission

Issues #238, #1014, #1015: the round-3 comments named the next step. I tested the candidates on armv7 and arm64 first,
then went to the IR. `make` and `make ARCH=arm64` are identical, and `make fakematches` went from 66 to 64.

## Done

- **#238 `cTransmission::CalculateDriveAcceleration`'s clamp (closed):** I diffed IR edits on arm64 first. The arm64
  original's order is `fcmp hi`, `lt`, `or(lt, gt)`, `and(lt, !gt)`. The source that gives that IR is a clamp macro on
  the whole expression, `MAX(MIN(e, 1.0f), 0.1f)` written out with the upper bound inside. InstCombine folds the
  compare of a select into `lt & !gt`, and the selects into `select(lt | gt, ...)`. The clamp region is now
  byte-identical on arm64; the only difference left in that function is a load-scheduling one elsewhere that was
  there before. It matches the line table's single 308:17 for the clamp and its argument, and it clamps into
  `fTempCalc` as round 1's location lists said (`fVal`'s list now has 1 entry, like the original's). Of 32
  MIN/MAX spellings, six match armv7; `Maths.h`'s `MIN`/`MAX` don't
  (`docs/symptoms/clamp-macro-on-expression-gives-bool-and-or.md`).
- **#1014 script12 case 2499 (closed):** the floats are declared as the line table has them,
  `float fX1 = *(float *)&ScriptParams[0];`, and each swap is a one-line `std::swap(fX1, fX2);`. The references
  keep the allocas until the inliner, so the pre-inline InstCombine first turns each parameter load (used only by a
  store then) into an integer copy. Both builds match: on arm64 the `ldp w` loads and the min/max order of the
  `csel`s are right. The DWARF's local order and `fX1`'s location list now match too. Any inline swap that takes
  references gives the same code and leaves no inlined-call entry, so the name can't be recovered
  (`docs/symptoms/swap-through-reference-inline-gives-integer-copies.md`).
- **#1015 script8 case 1456 (released):** the columns show that the `0.01` adjustments (column 17) and the range test
  (31) are one block deeper than the swaps (column 8), in a block that leaves no code and that the draft doesn't
  have. BlockFrequencyInfo scales from the function's least frequent block, so a probability anywhere in the
  function can decide this tie. arm64 shows case 1437's `j < 311` if/else the other way round. `if (j >= 311)` fixes
  that on arm64 and leaves armv7 unchanged (it's in the PR). It doesn't flip the tie.

## Learned

- On arm64, a clamp that the original keeps as `cset`s plus `and`/`orr` points to InstCombine's select folds
  (`select(C0, select(C1, a, b), b)` becomes `and`, and its `or` twin). A compare of a select, from a macro that
  evaluates its argument more than once, makes the `and`.
- Parameters copied as integers (`ldm`/`ldp w`) into float locals point to locals whose address escapes until the
  inliner (a by-reference inline call).
- **The shared `lib/armeabi-v7a/libGTASA.so` in the main checkout was overwritten** at about 12:08 and again at
  12:12 UTC. It is now 62577492 bytes, sha256 `e3de28eb...`, and its strtab is reordered. The APK's copy is 62578488
  bytes, `798751ae...`. Anything that ran `make` against it after that time saw a spurious mismatch, in
  `.shstrtab`/`.symtab`/`.strtab` only. My worktree now uses a `lib/` copied from the APK.

## Next

- #1015: find the code-free opener of the depth-4 block, then case 1466's arm64 tail layout.
