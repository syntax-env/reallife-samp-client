# 2026-11-01: DrawControllerBound's NewLineSize switch from the DWARF (#57)

**Done**
- `wip/Code/FrontEnd/Frontend_PC.cpp` (#57, still 19/20): `DrawControllerBound`'s `NewLineSize` switch has `default`
  before `case 1`, which gives the DWARF's `DW_AT_const_value 13`. Ours was 0. Same code.

**Learned**
- With `case 1` first, SimplifyCFG removes `case 1`'s empty block (its 13 becomes the switch edge's phi value) and
  drops its `dbg.value`; `default`'s block then can't go, so its constant 0 is the variable's only location. With
  `default` first it is the other way round. The original's case 0 comes first (its `if` is at line 1022), so the
  order is case 0, default, case 1 (`docs/symptoms/constant-locations-tell-case-and-branch-order.md`, in #119's
  pull request).
- The use-list order behind the last 4 bytes is unchanged by this.

**Next**
- `DrawControllerBound`'s use-list order (the draft's first comment).
