# 2026-10-31: Ropes.cpp's CRope::Update, two DWARF shapes (#134)

**Done:** `tools/dwcmp.py` on `wip/Code/Core/Ropes.cpp` found two places where the draft's inlined calls differ from the
original's DWARF: line 545 clamps with the `MAX` macro (545:23 is one column for the add and the `vmax`, and the
original has no inlined `CMaths::Max` there), and line 702 multiplies `RelHookWeight * SpeedChange`
(`operator*(float, const CVector &)`). Both are in the draft now. Neither changes the bytes (still 19/20,
`CRope::Update` 5432 against 5468, idiff 0.798).

**Learned:** the draft's calls and global loads come in the original's order apart from where the vehicle pickup
block goes, and its float constants are the original's (multiset of `vldr` literals and `vmov` immediates). So no
logic slip shows from the calls or the constants. What's left is register allocation and block placement: the
original keeps `bPickUpRCTiger`/`bPickUpPeds` in two stack slots written with one `strd` and hoists `0xfffff5fa`
into `ip` before the switch's jump table. Ours keeps one flag in `ip`.

**Next:** the IR around the pickup switch: why the original's flags are spilled together. Its first comment has the
details.
