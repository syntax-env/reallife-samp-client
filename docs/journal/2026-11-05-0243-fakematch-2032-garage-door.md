# 2026-11-05: FAKEMATCH #2032: the garage door z store, one source for both architectures

**Done:** `DOOR_Z_FAKEMATCH` in `CCamera::CamControl` is gone: `CenterOfDoorTwo.z = 0.0f` is on the last path of both
garage cameras on both architectures, with no `#if`, and the second camera's door 2 path reads the door's position
(`pDoor2->GetPosition();`). `Process_1rstPersonPedOnPC`'s `Source = Source + 0.4f * Front;` stays a FAKEMATCH.

**Learned:**

- Only the second camera (9697-9733) ever had the problem: its `pDoor1`/`pDoor2` are scoped to the `if`, so the three
  door paths have their own join (the `lifetime.end`s), the SimplifyCFG sink's shape. The first camera's join has
  other predecessors and never sinks, so its z store could sit on the last path on armv7 from the start.
- The mechanism: an empty door 2 block lets the pre-inlining SimplifyCFG sink the z stores of the other two paths (armv7
  and arm64 alike). A non-empty block stops it, and once inlining has emptied the block:
  armv7 has already split the vectors (no alloca left after the first post-inlining SROA, dump 16) and the phi never
  exists; arm64 still has both allocas and two `select`s of their addresses after that SROA (the `DoorFront =` arms,
  sunk because `operator-` returns in registers), and the post-inlining SimplifyCFG (dump 25) makes the phi of the
  original. The selects as the reason SROA stops on arm64 is an inference: they're the difference in the dumps, not
  tested alone.
- Evidence for what's in the gap: `CVector tmp;` or `CVector tmp(0, 0, 0);` there give both byte matches, but arm64's
  `dwcmp --inlined` still differs at `GetPosition@9732: this`. Any read of `pDoor2->GetPosition()` (a bare call, a
  `CVector` local, a reference, one float) clears that line too. `float tmp;` doesn't stop the sink (SROA removes it first).
- Which form the read took is **unconfirmed**: those four give the same code and the same `dwcmp`, and the rest of the
  22 lines may be a comment. The bare call adds no local the DWARF lacks (a local there wouldn't show either: its
  scope has no code). Adding the same read to the first camera (9256-9285) changes nothing, so nothing says it's there;
  it stays out.
- `Process_1rstPersonPedOnPC`: the IR differs from the `+=` spelling only in the stores' positions. Editing `+=`'s
  optimised IR, moving all three stores after the third `fadd` gives the original; moving only x's or only y's doesn't,
  and neither does any of the 36 orders of the three `*`s and the three `+=` statements with stores in place. Both
  binaries' stores have `operator+=`'s rows (vector.h 131-133), so a temporary assigned back doesn't fit. No pass that
  would hold those stores back was found.

**Decided:** the bare `pDoor2->GetPosition();` isn't marked FAKEMATCH: nothing contradicts it and the DWARF supports a
read there, but it stands for an unknown statement; its comment says so.

**Next:** #2032's second item, if anything shows how `operator+=`'s stores can come after all three adds on armv7.
