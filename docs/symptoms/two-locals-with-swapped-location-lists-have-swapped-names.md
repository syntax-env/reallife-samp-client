# Two locals whose location lists are exactly swapped have each other's names

Family: 4.11

**Symptom:** the bytes match, and `tools/dwcmp.py --loclists` flags two locals of the same type whose shapes are each
other's: the original's `A` has what ours gives `B`, and the other way round. Both are used in similar places (two
extents of a box, two loops' counters, two directions), so either name reads plausibly at each use.

**Try:** swap the names, not the code. The `Locate*Command`s' size locals were the other way round: the original's
`TargetHeight`/`HeightFromTarget` is the y extent (read in the 2D commands too) and `TargetDepth`/`DepthFromTarget`
the z extent (`CRunningScript::LocateCharCommand`, `script5.cpp`). `CCamera::Process` used `TestTempRight` where the
original has `Right` and the other way round. In the RenderWare MBR units a draft had used each counter's name for
the other's loops. Then check the declaration order (`locals-are-listed-in-the-order-of-their-first-value.md`), which
the swap can change.

Sources: `docs/journal/2026-11-29-2341-dwarf-control-scripts-entryexits-shopping.md`,
`2026-11-29-2220-dwarf-camera-hid-radar-physical-pools.md`, `2026-11-29-2256-dwarf-rwmbr-i-2.md`.
