# 2026-11-06: intent read of ControllerConfig.cpp (#1591)

**Done**

- Read all of `src/Code/Core/ControllerConfig.cpp`. `tools/dwcmp.py -a --loclists --inlined --scopes --types` went
  from 50/58 functions clean to 58/58, on armv7 and arm64.
- The DWARF's locals: `ArrToEnter`, `ndx`, `ControllerTypes`, `Button`, function-scope `ControllerType` and
  `ControllerTypes`, `AsciiText` as `unsigned char`, initialisers at the declaration in `ResetSettingOrder` and
  `AffectPadFromMouse`.
- Names for raw values: `JOYBUTTON_*` labels in `UpdateJoyInConfigMenus_ButtonDown/Up`, `SEEK_SET`/`SEEK_CUR` and
  `sizeof` in `LoadSettings`, `MAX_WAYS_OF_CONTROL` and `NUM_OF_CONTROLLER_ACTIONS` in the loops and the header's
  array sizes.
- Comments on what the less plain functions do, and two more `// original bug:` marks: the left stick's
  both-directions flags that nothing sets, and `GetGxtStringOfCommandKeys`'s copy limit.

**Learned**

- `GetFirstKeyboardControllerText` is a loop over the two keyboard arrays, unrolled: both copies of the test are on
  line 3930 with the same columns, and the local `ControllerTypes` is the DWARF's. The draft's if/else chain gave the
  same bytes.
- `AffectPadFromMouse`'s `ProcessMouseDown` is `const=0` for the whole function and line 2149:7 is the bare
  `GetIsMouseButtonDown` call, so it's an `if` whose body left no code, not an assignment. The inner test in our
  source is a reading of the local's name: **unconfirmed**, the binary can't show that body.
- `x == true` on a bool local puts the test at the column of `x`, not of the `==`, so columns can't tell it from
  `if (x)`. Those stay as they were. `GetIsMouseButtonUp(...) == true` is backed by its `cmp r0, #1`.

**Decided**

- `MakeControllerActionsBlank`'s inner loop stays a `for`, though the columns (`<` at 57:19, the increment at 60:13)
  point to `while(ActionNum < ...)` with `ActionNum++;` in the body: the `for` reads better and nothing depends on it.
