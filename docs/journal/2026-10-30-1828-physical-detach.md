# 2026-10-30: Physical detach routine reconstructed

Claimed released chunk #128 after checking its full upstream discussion and open PRs with gh. The branch starts
independently from upstream main (dbaddee) and continues the existing Physical.cpp draft.

Reconstructed DettachEntityFromEntity from the ARMv7 binary, DWARF locals and line table: the vehicle-pair
collision/no-collision handling with temporary line-count suppression, direction/height rotation, world remove/add
and static-state update, infinite-mass/object-mass restoration, inherited move speed, optional spin, and attachment
cleanup. All 616 bytes match. The draft gains one matching function (45/54 to 46/55); other missing routines and
near misses remain in the first comment. No header, fallback, build-tool or new FAKEMATCH change.

Testing the current entity's vehicle type before the saved parent pointer gives the original predicated type
tests and collision-block layout. A pointer-first source test was four bytes longer. The remaining mismatch was
register allocation: the parent-field address and spin flag occupied sb/sl rather than r8/sb. DWARF's inlined
CVector::operator*= call line is 5677, before CWorld::Remove at 5679, although the multiply instructions execute
after the mass checks. Scaling vecTemp at that original source location fixes the register assignment without
any workaround. This is the existing DW_AT_call_line/source-scheduling guidance in docs/decompiling.md.

Validation with NDK r15c: the whole-file relink is byte-identical; the target matches 616/616 bytes; Physical.h
compiles and passes all 40 DWARF layout assertions; changed-source formatting and git diff --check pass; the
draft-regression comparison retains every existing match. The Nix-specific verify-pr.sh sandbox was not run in
this Ubuntu environment. Libraries and generated build files remain untracked.

This contribution is Part of #128. Leave its PR open for the maintainer, then park the remaining unit with the
pending PR/branch and matching count without waiting for merge, per the updated contributor workflow.
