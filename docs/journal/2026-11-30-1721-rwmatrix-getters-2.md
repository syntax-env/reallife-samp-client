# 2026-11-30: RenderWare row getters, part 2 (ModelInfo, Objects, Peds, Pipes, Ragdoll, Renderer, RwStuff/handy)

**Done:** Follow-up to #2034, part 2 of 3: `RwMatrix` row accesses through `RwMatrixGetRight`/`Up`/`At`/`Pos`
in 12 units, by the same rule as part 1 (converted where the columns show the getter or nothing, plain where they
show the plain spelling). Both builds identical, `cuenums --brief` gains nothing, format clean.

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
- The original mixes spellings within one block: `BreakObject_c::Update` has `RwV3d objPos = *RwMatrixGetPos(...)`
  (rows at 1253:21 and :22, the `*` and the macro) two lines above a plain `m_groups[j].m_mat.pos = objPos;` (`=`
  at 1255:28). Neighbours aren't evidence either way.
- A row on a member token is the plain spelling's tell: `SkinSetBonePositions`' `&matrices[i].pos` keeps a row at
  the `pos` token (681:47), so it stays plain; `CPed::GetHeadAndFootPositions`' `vecPedHead = pMatHead->pos;` too.
- `CPed::PreRenderAfterTest`'s `CVector pos(pMatrix->pos);` has its row 2 columns right of
  `CVector pos(*RwMatrixGetPos(...))` at its depth, which `CVector pos = *RwMatrixGetPos(pMatrix);` fits; left as a
  constructor call (same code), unconfirmed.
- `CShadowCamera::SetLight`'s three struct copies fit neither spelling exactly (right 3, up/at 4 columns past the
  getter's `=` at one tab, against 15-16 for the plain one): converted, unconfirmed.

**Next:** part 3 (lights, Task, Vehicles).
