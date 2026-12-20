# 2026-10-30: ControllerConfig from source (#123)

## Done

- `Code/Core/ControllerConfig.cpp` moved from `wip/` to `src/`: 57 of 58 functions match. The 58th,
  `CControllerConfigManager::AffectPadFromKeyBoard`, is the original's size and is taken from the original
  (`config/nonmatching.csv`). This closes chunk #123. `make` is identical.
- One FAKEMATCH: `GetActionType`'s case-group order (cleanup issue #678). The other fixes follow the DWARF or the
  line table, or change only an order the binary doesn't record:
  - `LoadSettings`: the draft returned the wrong value. The original returns `true` when the file is missing,
    invalid or older than version 8, and `false` only when an action number doesn't match. The body now sits in
    `if (FileIsValid) { ... if (SettingsVersionNumber >= 8) { ... } }` with one `return true;` at the end.
  - `UpdateJoyInConfigMenus_ButtonDown`/`_ButtonUp`: the two small switches (face buttons by vendor) list their cases
    `4, 3, 2, 1`, like the function's first switch (16 down to 5). Only the `else` switch's order is constrained:
    `case 1` has to come last.
  - `SetControllerKeyAssociatedWithAction`: now `UInt32 SetOrder = GetNumOfSettingsForAction(Action) + 1;`, which
    is the DWARF's type and the value the DWARF's locations cover. It fixed `InitDefaultControlConfiguration` (7808
    bytes against 7836). That also fixed `ClearSettingsAssociatedWithAction`, whose only difference was a tail-branch
    distance.
  - `GetActionType`: case groups reordered to COMMON_CONTROLS, THIRD_PERSON, IN_CAR_THIRD_PERSON, IN_CAR,
    FIRST_THIRD_PERSON. This fixed `DeleteMatchingActionInitiators`' literal pool order. IN_CAR_THIRD_PERSON's place
    is **unconfirmed**: any of its 5 positions matches, and nothing in the binary tells them apart.
  - `AffectPadFromKeyBoard`: the locals now match the DWARF: `KeyFromArrayZero`/`One` are initialised to 0, and
    `ProcessKeyDown` starts `false` and is set `true` under `if (!Map) { if (!IsActive()) ... }`.

## Learned

- Symptoms filed: `return-block-after-a-later-switchs-first-case.md`, `inlined-helper-local-holds-the-final-value.md`,
  `pool-order-from-an-inlined-switch-helper.md`, `early-exits-return-another-value.md`.
- `AffectPadFromKeyBoard`'s last difference is the operand order of one `orrs` (the inlined `MobileMenu::IsActive`
  folded to `(n | pendingScreen) != 0`). Swapping the `or` in the IR (`or i1 %p, %n`) and compiling it with
  `-Xclang -disable-llvm-passes` matches. In ours, JumpThreading unfolds the caller's negation of IsActive's phi,
  then SimplifyCFG's FoldBranchToCommonDest builds the `or` with `n` first.
  - No source shape tried gives `or(p, n)`: about 40 forms of the caller (if/else, nesting, `&&`/`||` in either
    order, ternaries, negations, the initial value) and 12 forms of IsActive (`> 0`, early returns, `|`, `?:`).
  - An IsActive that tests `pendingScreen` first fixes this copy but swaps the two branchy copies inlined from
    `AffectControllerStateOn_ButtonUp`.
  - IsActive's line-table columns (line 175, `||` at column 30, `pendingScreen` at 33) suggest
    `\t\treturn screenStack.n() > 0 || pendingScreen...;` on its own line in the original header.
- Permuting cases by script was quick: the 576 orders of the two 4-case switches and the 120 orders of
  `GetActionType`'s groups compile in about 10 s on 32 cores.

## Next

- `AffectPadFromKeyBoard` (`config/nonmatching.csv`). One idea left untried is a different `CPad::GetMapPadOneToPadTwo`
  inline shape in `Pad.h`. Any change to `Pad.h` or `MobileMenu.h` has to keep their other users matching.
