# 2026-10-29: Continue the unfinished Physical.cpp draft

## Done

- Continued the existing, uncommitted `wip/Code/Core/Physical.cpp` and preserved the supporting changes
  already in the checkout. Initial comparison: 42/53 emitted functions match, including inherited inline copies.
- Reconstructed `ApplySpringDampeningOld` from the original disassembly, DWARF locals and source lines:
  all 368 bytes match. Its spring-force parameter is unused in the original.
- Matched `AddToMovingList` by assigning the newly allocated node before linking it, and
  `DettachAutoAttachedEntity` by following the original line order for clearing the no-collision pointer,
  attachment parent, quaternion and offset. No new FAKEMATCH workarounds.
- Final comparison: 45/54 emitted functions match (8610/12428 bytes). The file's opening comment lists
  undrafted functions and near misses. The draft remains in `wip/`.
- `make -j4` confirms `build/libGTASA.so: identical to the original`.
- `make -j4 report`, the draft's format check, source-header checks and `git diff --check` pass.

## Learned

- `AddToMovingList` does not assign the result of the list's `Add(this)` helper: the original line 426
  stores the node member before the inlined node `Add` instructions from `PtrList.h`.
- `DettachAutoAttachedEntity` clears the no-collision pointer at line 5734, the parent at 5735,
  the quaternion at 5736 and the attachment position offset at 5737.

## Next

- Draft the missing collision, friction and attachment routines listed in the source comment.
- Resolve the constructor's store scheduling and the existing near misses using the original binary;
  keep the unit in `wip/` until it can be linked and verified as a whole.
- No commit, push or external issue changes were made.
