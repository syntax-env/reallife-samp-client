# 2026-11-02: idiff checks branch targets (`-b`)

## Done

- `tools/idiff.py` has `-b` (`--branches`), with or without `-m`: after the usual output, it lists every pair of
  aligned branches (`b`, `bxx`, `cbz`/`cbnz`, and each case of an aligned `tbb`/`tbh`, its table read as
  `tools/switchcases.py` does) whose targets don't correspond: our target, mapped to the original through the
  alignment, isn't the original's. Each comes with the branch's source line on both sides, both targets' lines, and
  what each target is aligned with on the other side (so where the original's target is in ours). A summary line
  says how many of the aligned branches go elsewhere (`0 of N` on a match). It replaces a throwaway script the
  Physical pass 9 used (#128).
- Without `-b` the output is byte-for-byte main's (checked on `ProcessCollisionSectorList`,
  `CHIDJoystick::InternalReplaces` (a `tbb`), with no options, `-m`, `-m -l`, `--all`, `-n`, `-m --all -C 0`).
- Checked on the Physical draft from before pass 9 (`dd5cb32`, the same as `main`'s `wip/Code/Core/Physical.cpp`):
  `-n -m -b` lists 8 of 193 aligned branches, among them the `beq` at `if (nDone)` going to the inlined
  `GetIsTypeObject` (`Entity.h`) of the ObjectDamage test, where the original's goes back to the node loop
  (`Physical.cpp:4254`): the slip pass 9 fixed. On pass 9's draft (`69b5c3e`) that one is gone (6 left). Matching
  functions (`CPhysical::ApplySpeed`, `InternalReplaces`) report `0 of N`.

## Learned

- A target on an instruction only one side has is snapped to the first aligned instruction after it on its own side
  before comparing, so an extra spill at a block's start doesn't flag every branch into it. The flip side: a branch
  into a stretch the listing already shows as different can be listed as well (the two `bne`/`beq` to line 0 at the
  start of `ProcessCollisionSectorList` land on shared tails that differ).
- Our side's lines are the draft's own (the object before `tools/graft.py`), so they're our file's line numbers,
  not the original's.

## Next

- Use `-n -m -b` on same-size near misses before hunting for shapes (`docs/symptoms/near-miss-is-a-wrong-branch-target.md`).
