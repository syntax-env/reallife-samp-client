# 2026-11-05: CPhoneInfo::Update, the exhaustive switch (#233)

**Done:** removed the FAKEMATCH on `CPhoneInfo::Update`'s switch. The switch now lists every `ePhoneState`, with no dead case body. The bodies were rewritten from the line table's columns: `GetMatrix().zz`/`.xy`/`.yy` instead of `GetUp().z`/`GetForward()`, `NewVal` and `bIsRinging`, nested `ABS(PlayerX - ...)` tests with `vecDiff` assigned inside, `DistSqr` spelled out, `pAnim = NULL` first, `bPlayerOnFoot` before the position, `i` declared first. On both architectures every local and parameter now has the original's exact location ranges (armv7; on arm64 only the DIE order of a few `GetTranslate` `this`es in the inlined `GetPosition` differs, a `Placeable.h` matter).

**Learned:**

- The needed list isn't "starts with 8" (round 2's note): `8, 9, 6, 5, 4` misses. It's 8, then any of 4-6, then 9.
- `case A: case B: break;` has its own empty block and is removed a sweep after a lone `case C: break;` in the same SimplifyCFG pass, so "two rounds" needs no dead statement (`docs/symptoms/stacked-empty-labels-go-a-sweep-after-lone-ones.md`).
- Tabs count one column. `case` is at 4 tabs, bodies at 5: that gives `if(!bPickingUpPhone)` with no space at 295:9, and the statement at 297 (6 tabs, inside that `if`) closes before `if (...)` at 316 (5 tabs). So the wobble test isn't under the `if`, which is why a bool local fits.
- A pointer local assigned a constant another statement also materialises has a register location, not `=0` (`pAnim = NULL`: `r8`). Check `dwcmp --loclists` output even when it isn't flagged `loc!`: `r8/r0 [5]` against `r0 [4]` wasn't.

**Unconfirmed:** the grouping of labels 0-3 (16 splits match; enum order chosen). How `bIsRinging` is cleared when `bPickingUpPhone` is set (`else bIsRinging = false;`, or `else NewVal = 0;` with `if (NewVal & 1)`, build the same; `bIsRinging = false;` before the `if` and `NewVal = 0;` before it are ruled out by their `const` locations). `OldVal` and `bWasRinging` are unassigned here: adding `OldVal = CTimer::GetPreviousTimeInMilliseconds() / 1880;` and `bWasRinging = OldVal & 1;` builds the same, and lines 298-315 have room for it.

**Next:** `CPlaceable::GetMatrix`'s header body has rows of its own in this function: the original's `if` is at 116:5 (1 tab, `if(m_pMat == NULL)` fits) with the load on the same row, ours at `if (!m_pMat)`. Not changed here. `tools/emptycases.py` could try stacked groups.
