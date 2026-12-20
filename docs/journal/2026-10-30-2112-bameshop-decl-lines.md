# 2026-10-30: bameshop SortPolygonsInTriListMesh from its declaration order

**Done** (chunk #29): `wip/RWMBR/SDK/world/bameshop.cpp` 11 matching (was 10). `SortPolygonsInTriListMesh`
matched by reordering the three locals declared on line 335 (`maxVertex` before `i`). Three of the six orders match,
and neither the DWARF's listing nor its lines tell them apart. `TriStripJoin`'s declarations now follow the
DWARF's lines (`i, j` on 1734, before the strip pointers), with no change in code.

**Learned:** I checked every same-size or near-size function's declarations against the `DW_AT_decl_line`s from
`tools/locals.py`. The ones whose declarations already sit on separate lines in the original's order can't be
moved; only locals that share a line leave an order to try. `tools/permuter.py` over those declarations is cheap
(a handful of orders).

**Next:** as in the draft's first comment.
