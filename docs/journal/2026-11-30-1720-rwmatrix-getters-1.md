# 2026-11-30: RenderWare row getters, part 1 (Animation, Audio, Core, Effects, Interiors, Maths)

**Done:** Follow-up to #2034: `RwMatrix` row accesses switched to `RwMatrixGetRight`/`Up`/`At`/`Pos` in 12
units, following the maintainer's rule: converted where the columns show the getter, left plain where they show the
plain spelling, converted by default where they show nothing. Both builds identical, `cuenums --brief` gains nothing,
`tools/format.sh --check` clean.

**Method.** Candidates came from the compiler, not a grep: `RwMatrixTag`'s four rows renamed in a scratch copy of
`bamatrix.h` and every unit compiled with `-fsyntax-only`, so each "no member named" error is one `RwMatrix` row access
(`CMatrix` never shows up). Game code had 442 such accesses on 373 lines (fxManager.cpp left to #2893, RenderWare's
own `src/RWMBR/` left alone: no getter evidence there). As the bytes are identical, each instruction's row in our
object pairs with the original's at the same offset; for every access the script compared the column shift of the
first row after the access with the shift before it (or the statement's tab indentation). A getter moves later
columns by +12 (`m->right.x` → `RwMatrixGetRight(m)->x`, and `*RwMatrixGetRight(m)` for a whole row), +10 for
`&m->right`, +14 for an `RwMatrix` value (`RwMatrixGetRight(&m)->x`). Two more tells: a row at the row's member token
(plain) against a row at the expression's start (the macro's tokens share one column), and whether the original's
column leaves room for the getter's text at all.

**Learned:**
- `CCam::ProcessDWBustedCam1`'s `lookAt = boneMat->pos;` has its load's row at 7059:14, the right-hand side's
  start: `*RwMatrixGetPos(boneMat)` (macro at one tab past the `=`), not the `pos` token.
- `CMatrix::CopyToRwMatrix`'s four struct copies fit neither spelling: their `=` sits 15 columns right of the plain
  text and 3 right of the getter's at one tab. Converted, unconfirmed.
- `CRenderer::RenderEverythingBarRoads`' `pMatrix2->pos.x -= zShiftAmt * pMatrix2->at.x;` rows fit
  `pMatrix2->pos.x -= pMatrix2->at.x * zShiftAmt;` (the `at.x` load at 34, the `*` at 36), plain. Same bytes; not changed here.
- `FxSystem_c::AddOffsetPos`'s `RwV3dAdd(&m_offsetMat.pos, pos, &m_offsetMat.pos)` looks like three statements on lines
  685-687 in the original (`m_offsetMat.pos.x += pos->x;` and so on: `+=` at 20, `x` at 28): fits only the plain spelling (unconfirmed as a shape; for
  the intent pass).

**Next:** parts 2 and 3 (the other units); the shapes above for their units' intent issues.
