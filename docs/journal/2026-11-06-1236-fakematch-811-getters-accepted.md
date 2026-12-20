# FAKEMATCH #811: ProcessControlInputs's rear-steer getters accepted

## Done

- Took option (a) of the decision comment on #811: `CAutomobile::ProcessControlInputs`'s rear-steer statement keeps
  `GetIsHandbrakeOn()` and `GetSteerAngle()`, now without the FAKEMATCH tag (the last in `Automobile.cpp`, so the
  file's header sentence about FAKEMATCH shapes went too). Comments only: bytes and DWARF unchanged, both builds
  identical.

## Learned

- Nothing new: the case is the one on the issue. Only both getters give armv7's `it mi; vmovmi` (the three other
  direct/getter combinations give `it pl`), both are real methods inlined elsewhere in the binary, and no row or
  location contradicts them (journal `2026-11-06-0250-fakematch-811-rear-steer.md` has the mechanism).

## Decided

- An inlined getter that leaves no DWARF at its site is accepted when it's the only read that gives the bytes and the
  method exists in the binary. The maintainer can reverse this by leaving the PR unmerged (option (b) on the issue).

## Next

- Nothing left on #811.
