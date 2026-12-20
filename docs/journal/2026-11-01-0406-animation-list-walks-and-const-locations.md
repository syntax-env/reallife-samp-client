# 2026-11-01: RpAnimBlendClump.cpp matches; DWARF fixes in AnimManager (#119)

**Done**
- `Code/Animation/RpAnimBlendClump.cpp` (#119) builds from `src/` (37/37, `make` identical): `GetMainAssociation`
  and `GetMainPartialAssociation` walk the list with `while ((pList = pList->pNext) != NULL)` from `&m_list`, the
  idiom the unit's other functions use; RpAnimBlendClumpInit's literal pool difference went away once the functions
  around it had the original's sizes. `GetMainPartialAssociation`'s condition is `!A || B <= HighestVal` with a
  `continue` (its columns put a `!` right before the macro: compare at 656:8, macro at 656:9; one column further
  right than `if (` at depth 2 gives, as yet unexplained).
- `wip/Code/Animation/AnimManager.cpp` (#119, still 42/44): `LoadAnimFile`'s first-node `SetCompressed` is an if/else
  of `SetCompressed(false)` / `SetCompressed(true)` on `(iType == TYPE_ROT) || (iType == TYPE_ROT_TRANS)`, and the
  two function-local enums the DWARF lists (`AnimKeyType` at 1026, the `CANIMBLEN_FLAG_*` at 1096) are declared and
  used. Same code; the DWARF of the inlined call now matches.

**Learned**
- The debug compiler's `-debug-only=ifcvt,tailduplication,block-placement` shows block placement leaves a 3-4
  instruction list latch alone, so a latch copy per path in the original means separate latches in its IR
  (`docs/symptoms/list-walk-advance-in-the-while-condition.md`).
- Which constant a switch-assigned local keeps in the DWARF depends on which empty case block SimplifyCFG removes
  first; an if/else of literal-argument setter calls keeps the first branch's parameter as a 1-bit constant piece
  (`docs/symptoms/constant-locations-tell-case-and-branch-order.md`).
- `LoadAnimFile`'s case-4 `cmp`/`bne` (a constant `dbg.value` at the end of the peeled iteration's last case): with
  the if/else, `-print-after-all` shows the `SetCompressed(true)` call's `dbg.value(i1 true)` living until the
  SimplifyCFG after CVP, which turns the diamond into a select and drops it; the loop peel that makes the first-node
  copy runs later. A `default:` or `case TYPE_UNKNOWN:` in the switch changes nothing.
- `LoadAnimFile`'s `size` and `animSize` are `DW_AT_const_value 0` in the original (initialised to 0 and unused), but
  initialising them on their declaration line moves `animSize` ahead of `animIndex` in the DWARF's order (the
  original lists it after `bLoadThisAnimCompressed`); left out.
- `BlendAnimation`: `bool8 blendOut = true; if (isFacial) blendOut = false;` and a facial test against `blendOut`
  (the original computes `!isFacial` in the loop) give 524-528 bytes like the earlier `blendOut` forms.

**Next**
- `AnimManager.cpp` (#119): `LoadAnimFile`'s register and spill differences and the case-4 `dbg.value`;
  `BlendAnimation`'s facial test.
