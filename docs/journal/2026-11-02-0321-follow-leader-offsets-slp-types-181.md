# 2026-11-02: TaskSeekEntity.cpp builds from src/: the SLP vectorizer's store chains split by type (#181)

**Done:** `CFollowLeaderOffSets::CFollowLeaderOffSets` (and `_GLOBAL__sub_I_TaskSeekEntity.cpp`, which inlines it)
match, and `TaskSeekEntity.cpp` moved to `src/` (`make` identical). Two same-size functions are in
`config/nonmatching.csv` (taken from the piece): `CTaskComplexFollowPedFootsteps::CreateNextSubTask` and
`::ControlSubTask`. The unit also defines `CTaskComplexFollowLeaderInFormation::ms_fMaxDistanceToLeader` (-1.0f,
first in the original's `.rodata`): without it the link lost a dynamic symbol.

**Learned:**
- The 2026-10-30 model of the SLP vectorizer (chunks of 16 stores to one object in program order, runs vectorised
  four at a time from their start) was right, but `isConsecutiveAccess` also requires the same pointer type, so
  stores of different types break the chains. A probe with the stores in index order and four of them written
  through `*(int *)&` (o3.y, o5.y, m0.x, m5.x) gave the original's 192 bytes exactly, so the original's IR had mixed
  `float`/`i32` stores.
- Where they come from: `CVector2D::operator=` is optimised before it is inlined, and InstCombine has turned its
  `x = v.x` copy into an `i32` load/store. A component that is a constant once the temporary is promoted becomes an
  `i32` store; one computed from a member load (`-m_fScale`, `m_fScale + offset`) is still an instruction when
  InstCombine sees `store (bitcast float %x)`, which it turns into a float store, and GVN only later folds `%x`.
  `Set()` and direct member stores are always float.
- So the original writes the formation in terms of `m_fScale` (assigned first, line 118, which is why it comes
  first): every non-zero coordinate `±m_fScale` or `±(m_fScale + offset)` (twice that for the third moving row),
  the zeros as literals. Small variations (whether the first few entries use `m_fScale`, `-(s + offset)` or
  `-s - offset`) give the same bytes: the first loads of `m_fScale` are forwarded by EarlyCSE anyway. Writing the
  literal -1/1 in the third moving row breaks it. The DWARF's `offset` (constant 0.25) and 12 `operator=` sites
  agree with this shape.
- `CreateNextSubTask`: SimplifyCFG hoists the vtable load and sinks the SEEK_ENTITY case's two tail calls into one
  with a select; the original keeps the branch to the shared STAND_STILL call. Swapping the returns, an `else`, a
  local for the result: no change.

**Next:** the two `nonmatching.csv` rows (the object's first: `tools/nonmatching.py --create` after the merge).
Symptom file: `docs/symptoms/slp-store-chains-split-by-type.md`.
