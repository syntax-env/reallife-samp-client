# 2026-11-05: menu orientation case names (#384)

**Done**

- Resumed the separately parked menu orientation pass after completing the earlier PR delivery repair. The two
  switches in `CMenuSystem::DisplayStandardMenu` now use existing `FO_RIGHT` and `FO_CENTRE` names in four case
  labels. No headers, declarations or types change; the menu type switches remain outside this scope.
- Both originals' DWARF confirms `FO_CENTRE` 0 and `FO_RIGHT` 2: armv7 DIEs `0x0026ee7e` / `0x0026ee8a`, arm64
  DIEs `0x0027923e` / `0x0027924a`.
- Windows NDK r15c whole-unit checks match 29/29 functions on both ABIs: 8,652/8,652 bytes armv7 and
  8,788/8,788 bytes arm64. Independently compiled before/after objects have byte-identical allocated sections
  (four armv7, five arm64) and identical resolved relocation targets, offsets, types and addends (342 armv7,
  298 arm64). clang-format 21.1.8 and `git diff --check` pass.

**Earlier naming contributions**

- #297's PR #2085 and #299's PR #2086 completed all three trusted CI jobs successfully, including complete
  byte-identical library comparisons on both ABIs (runs `41985383714` and `41985463103`). Both were marked ready
  for maintainer review. Their WIP baseline artifacts were unavailable, so CI warned and skipped that comparison;
  neither contribution changed headers or other draft inputs.
- The initial fork submissions stopped at the checkout action's `pull_request_target` guard before any tests ran.
  Resubmitting the exact same commits through the user's authorized upstream collaborator branches fixed the
  delivery route. No workflows, checkout guards or security settings changed.

**Integration pending**

- This menu pass is based on clean upstream `c5f253ba`. Full source/piece library comparisons will run in trusted
  CI on its native collaborator branch; the PR remains draft until both complete library checks pass.

**Next**

- #384's `MENU_TYPE_*` work remains outside this pass; those names are not yet declared in the source header.
