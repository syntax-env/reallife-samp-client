# 2026-10-30: React-to-attack first subtask reconstructed

Claimed released chunk #165 after checking the full upstream discussion and open PRs with gh. The branch starts
independently from upstream main (dbaddee) and continues its existing TaskAttack.cpp draft.

Reconstructed CTaskComplexReactToAttack::CreateFirstSubTask from the ARMv7 binary, DWARF locals and line table.
It clears the new-target flag, checks player aiming/stick/d-pad input for suppressing a reaction, handles chest-hit
knockback for the specified weapons, and chooses fall/get-up or ordinary hit reactions. All 392 bytes match.

CreateNextSubTask now expresses finished-child cases through CreateSubTask(TASK_FINISHED), which folds to NULL.
Its former empty switch omitted that helper reference, placing CreateSubTask after CreateFirstSubTask instead of
before it and changing the new function's internal tail-call displacement. With the finished-child references,
CreateNextSubTask remains 28/28 matching bytes, CreateSubTask remains 264/264, and the helper order matches the
original. This is the existing vanished-call/function-placement symptom in docs/decompiling.md; no barrier,
artificial alignment or new FAKEMATCH is needed.

The rest of TaskAttack.cpp remains in wip/; its first comment lists the remaining missing and non-matching
functions. No headers, original-function fallbacks, globals or build tools change. Validation uses NDK r15c:
the full relink stays byte-identical, the changed source is formatted, TaskAttack.h passes DWARF layout checks,
including 257 assertions, and the draft-regression comparison retains every existing match. TaskAttack gains
one matching function (349 to 350); the full draft set gains one (7,205 to 7,206), with zero losses or regressions.
The Nix-specific verify-pr.sh sandbox was
not run in this Ubuntu environment. Libraries and generated build files remain untracked.

This contribution is Part of #165. Leave its PR open for the maintainer, and park the remaining draft with the
PR link and current matching count without waiting for merge, per the updated contributor workflow.
