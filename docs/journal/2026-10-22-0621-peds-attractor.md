# 2026-10-25: Peds chunk #156: PedComments and PedDebug from source, PedAttractor and PedDebugVisualiser to wip

**Done**
- `Code/Peds/PedComments.cpp` (8 speech wrappers) and `Code/Peds/PedDebug.cpp` (no code) from source.
- `Code/Peds/PedAttractor.cpp` written in full, 81 of 83 matching, and `Code/Peds/PedDebugVisualiser.cpp`, 15 of 16;
  both wait in `wip/Code/Peds/` with what's left in their first comment.
- Headers: `PedAttractor.h` (inline destructors, `GetType`s, subclass constructors, friends), a new
  `PedDebugVisualiser.h`, the attractor tasks in `TaskBasic.h`, and `SArray.h` (inline default constructor,
  `Realloc` storing `numAlloced` before `dataPtr`, `Remove`'s operand order). `make` stays identical.

**Learned**
- `SArray`'s inline helpers decide loop shapes in their users (`docs/symptoms/loop-compare-follows-inlined-subtraction.md`).
- `RegisterPedWithAttractor` calls `RegisterPed` through an undefined `this` in the original (a source bug that only an
  uninitialised pointer reproduces; marked FAKEMATCH in the wip file).
- Splitting a unit among forks needs one owner for the shared header; the others put the inline bodies they need as
  out-of-class `inline` definitions in their own files, which the merge moves into the header.

**Next**
- The leftovers in `wip/Code/Peds/` and `wip/Code/Task/`; the next unclaimed chunks.
