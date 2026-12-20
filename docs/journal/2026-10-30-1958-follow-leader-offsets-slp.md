# 2026-10-30: CFollowLeaderOffSets constructor and the SLP vectorizer's store chunks (#181)

Closer pass on #181 (TaskSeekEntity.cpp, the last unit of the chunk). No function changed; the draft stays at 67 of
72 and the chunk stays open. This entry records why the constructor is still open.

Learned:
- The DWARF's `offset` local (line 119, in a lexical block) is the constant 0.25f, so the offsets are probably
  written with it (1.25 = 1 + offset, 2.5 = 2 * (1 + offset)). Writing the 16 assignments as
  `m_offsets[i] = CVector2D(...)` (the DWARF has CVector2D::operator= inlined from 12 of the statements), with or
  without `offset`, in a block or not, and moving `m_fScale = 1.0f` around gives the same 240 bytes.
- LLVM 5's SLP vectorizer takes the stores to one object in a block in chunks of 16 (program order) and vectorises
  each chunk's runs of consecutive addresses four at a time from the run's start. A small simulation of that
  reproduces our output exactly (seven 16-byte stores), and shows that no order of 33 stores in x/y pairs gives the
  original's four (at +0x00, +0x44, +0x54, +0x6c); one order that does is in the draft's first comment. So the
  original probably has more stores than one x/y pair per statement, or splits some pairs. **Unconfirmed**; next step:
  look for source shapes that store some y components late (or add stores that a later pass removes) and check the
  result with the simulation before compiling.

Not attempted: CreateNextSubTask and ControlSubTask (both the original's size).
