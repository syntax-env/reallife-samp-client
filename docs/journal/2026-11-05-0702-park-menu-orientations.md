# 2026-11-05: parked menu orientation names (#384)

**Parked before compilation**

- Four orientation case labels in `CMenuSystem::DisplayStandardMenu` use the existing `FO_RIGHT` and `FO_CENTRE`
  names. No headers or declarations change. This is an isolated branch based on upstream `1d50cacb`.
- Original DWARF confirms `FO_CENTRE` 0 and `FO_RIGHT` 2 on both ABIs (armv7 DIEs `0x0026ee7e` / `0x0026ee8a`;
  arm64 DIEs `0x0027923e` / `0x0027924a`). Formatting and `git diff --check` pass.
- No compiler or library integration checks have run for this parked branch. It is not ready for a PR.
- The user redirected work to investigate CI failures on the earlier naming PRs. Their logs show
  `actions/checkout@v4` refusing fork pull request checkout from `pull_request_target` before any format or match
  commands run. This new naming task is released while that existing-PR repair takes priority.

**Resume**

- Compile the whole MenuSystem unit before and after on both ABIs with Windows NDK r15c, compare against both
  originals and compare allocated sections/resolved relocations; then run both complete library comparisons.
- The menu type cases remain literal because their `MENU_TYPE_*` enum is not yet declared in the source header.
