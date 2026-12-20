# FAKEMATCH cleanup, round 2, batch R2: Widget, clouds, roadsigns, fxLoad

Four older `cleanup` issues (#275, #362, #372, #454). Three FAKEMATCHes removed, one left with its mechanism.

## Done

- **#362, `CCustomRoadsignMgr::CreateRoadsignAtomicA`:** the three-line offsets are plain cases again
  (`case 0: trans.y = LineHeight * 0.5f; break;` and so on), and the `.LTransY3` array is gone. Sweep 11 (#1287)
  initialised `trans` at its declaration and made `TRANS_Y` a `const float`; since then the natural cases give the
  original's lookup table (the issue's earlier tries came before that). A `default: break;` in the inner switch still
  gives 1080 bytes. Why case 3 becomes a table and cases 4 and 2 don't is **unconfirmed**; a guess: case 3's three
  arms are all `fmul`s, so SimplifyCFG can sink them into one multiply of a phi of constants, while `* 1.0f` and
  `* -1.0f` fold away in the others (check with `-print-after-all`).
- **#454, `CClouds::Render`'s extra star:** `-0.0f` is the original's. The DWARF gives the inlined
  `CVector(float, float, float)` at line 517 the constant `0x80000000` for `y`, where the loop's (line 485) has `0x0`.
  The comment now says so; how the original spelled it can't be told.
- **#275, `CWidget::CoordsAreInsideWidget`:** the temporary copy of `vecCoords` is backed by the DWARF: the
  original's inlined `CRect::IsInside` copies have no entry for their parameter `v`, which a direct reference gives a
  register (`r1`). With the copy, the function now matches in a DWARF-consistent shape: no `bInside` (the DWARF has no
  result local), a `return` in each branch, `vecClickDistance` built from its components (no inlined `operator-`), and
  `CRect::IsInside` (shared header `src/Code/Maths/Rect.h`) as an outside test,
  `if (v.x < left || v.x > right || v.y < bottom || v.y > top) return false; return true;`. The original's rect.h:136
  columns fit that exactly (bound loads at 11/25/40/56, the `||` at 16/31/47, the last branch at the condition's
  start, 5: `\tif(v.x < left || ...`); the earlier reading (`left > v.x || ...`) had the operands the wrong way
  round. Every other `IsInside` user still matches. `CVector2D(vecCoords)` gives the same code and DWARF as
  `CVector2D(vecCoords.x, vecCoords.y)`.

## Not solved

- **#372, `FxManager_c::LoadFxProject`:** mechanism found, shape not. Indexed, the `'P'` store's address is
  `(add FI, (add len, -4))` until the DAG combiner reassociates it; `isAlias` can't compare it with the `'C'` store's
  before that, so `findBetterNeighborChains` leaves `'C'` chained on `'P'` and they never merge. The pointer form
  starts reassociated. IR surgery: moving the `[len]` gep first or splitting the block doesn't help; a first address
  `gep(gep(txd, len), -4)` does. Since the original's base `add` has the `'x'` line (65:2), the `(add FI, len)` node
  came from that statement's gep, which a straight-line source can't put before line 61. Details in
  `docs/symptoms/indexed-byte-stores-not-merged-from-an-unreassociated-address.md`.

## Learned

- An inlined `const T &` parameter with no concrete DIE (`[abstract only]` in `tools/locals.py`) means the caller passed
  a temporary that SROA removed (`docs/symptoms/inlined-reference-parameter-without-a-location-is-a-temporary.md`).
- An inlined call's constant float arguments are in the DWARF as `DW_OP_constu <bits>`: the sign of a zero can be read
  there (`docs/symptoms/inlined-parameter-constant-shows-a-literals-sign.md`).
- For quick backend experiments on edited IR without re-running the optimiser: `tools/cc.sh --c f.ll f.o -Xclang
  -disable-llvm-optzns` (codegen still at -O2).

## Next

- #372: look for a source whose first store's IR address is a gep of a gep while the inner one carries the `[len]`
  statement's line; or check whether the original's `-O2` pipeline differs in a pass that rewrites geps.
