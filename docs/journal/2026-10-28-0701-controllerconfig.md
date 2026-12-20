# 2026-10-28: Code/Core ControllerConfig (#123)

## Done

- `wip/Code/Core/ControllerConfig.cpp`: all 58 functions drafted and 51 match (18,888 of 29,204 bytes). The draft's
  first comment lists what's left. It stays in `wip/` (seven functions don't match, and one isn't the same size), so
  there are no `config/nonmatching.csv` entries. No FAKEMATCHes.
- `src/Code/Core/controllerconfig.h` rebuilt from the DWARF reference: the enums (`e_ControllerAction`,
  `eControllerType`, `eContSetOrder`, `eJOY_BUTTONS`, `eMouseButtons`, `eACTION_TYPE`, ...), the full
  `CControllerConfigManager` with its inline constructor, and `CControllerConfig`.
- `InitDefaultControlConfiguration`, `InitDefaultControlConfigJoyPad` and `InitialiseControllerActionNameArray` were
  drafted from a small Thumb emulator over the original's listing, which recorded each inlined
  `SetControllerKeyAssociatedWithAction` call's arguments in order.

## Learned

- **Function order follows first reference** (already in `docs/decompiling.md`), and it showed here:
  `ClearSettingsAssociatedWithAction` and `GetIsKeyBlank` sit right after their first users, not at their lines.
- **A table used by one function goes into its constant island** (`adr`), and into `.rodata` once other functions
  inline it: `ClearSettingsAssociatedWithAction` only got the original's size once the `DeleteMatching*` functions
  that inline it were drafted (see `docs/symptoms/string-promotion-needs-the-other-users.md`).
- **Small differences that depend on layout** (a tail branch's distance, the `nop` padding) went away once the rest
  of the unit was drafted. Draft everything before chasing them.
- **`||` operand order:** `DeleteMatching3rdPersonControls` and `DeleteMatching1rst3rdPersonControls` matched with
  `(Action != X && m_ControlMethod == 1) || m_ControlMethod == 0`. With the `== 0` test first, ours branched where the
  original if-converts (§4.2's operand-order row).
- New symptoms: `docs/symptoms/int16-compare-chain-loads-unsigned.md` (the camera mode test) and
  `docs/symptoms/two-case-switch-compares-by-value.md` (the keyboard text's `' '`/`'*'` tests).
- `GetIsMouseButtonJustUp` maps `MIDDLE_MS_BUTTON` to `m_bRightButton` and `RIGHT_MS_BUTTON` to `m_bMiddleButton`.
  `GetIsMouseButtonDown`/`Up` map them the other way. That's what the original does.
- `CCam::Mode` has no enum in the DWARF; the first-person modes (7, 8, 16, 34, 46, 51) are literals.

## Next

- The rest of ControllerConfig: the list in the draft's first comment. `InitDefaultControlConfiguration` (28 bytes
  short) is the biggest; matching it should also fix `ClearSettingsAssociatedWithAction`'s tail branch.
