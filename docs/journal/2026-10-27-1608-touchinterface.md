# TouchInterface (#49)

## Done

- `wip/Code/FrontEnd/TouchInterface.cpp`: 54 of the 56 functions drafted so far match (13,736 bytes), with the unit's
  data (`m_pszWidgetPositionNames`, `m_nMaxTouches`, the cached touch vectors) and its static initializer. The draft's
  first comment lists what's left: `CreateAll` (5.7 KB) and `Clear` (1.7 KB) aren't drafted, `LoadFromFile` is 60
  bytes short (block layout) and `GetWidgetValue2` is the original's size (register allocation).
- Matching from the first full draft: `DrawHelpIcon` (3,752 bytes, a 124-entry `strcasecmp` chain),
  `LoadTouchControls` (2,628 bytes, ~100 inlined `strcpy`s of texture names), `RepositionAdjustableWidgets` (a local
  table of 49 widget/position pairs), `SetupSteeringMode`, `SetupLayoutObjects`, `DrawAll`, `Update`, the touch
  queries and the widget value/flag setters.
- Headers: `FrontEnd/Widget.h` (inline `GetFlags`, `SetFlags`, `GetHIDMapping`, `GetTouchIndex`,
  `SetExtraPaddingScale`; `CTouchInterface` is a friend, since the queries read `m_nFlags`/`m_nFrameCount` directly),
  `FrontEnd/WidgetButton.h` (inline `GetButtonFlags`/`SetButtonFlags`), `FrontEnd/TouchInterface.h` (the rest of the
  class; the position overload of `GetWidgetPosition` returns `void`), `OSWrapper/OS_BASE/OS/OSPointer.h`
  (`OS_PointerGetNumber`; that this header declares it is unconfirmed). Every other unit still builds identical and
  every other draft keeps its matches (the Game total rose by exactly this draft's bytes).

## Learned

- A string literal used by only one function goes into that function's constant island (clang's constant
  promotion); the original loads it from `.rodata` when another function of the unit uses it too. `IsDoubleTapped`
  only matched once `LoadTouchControls` (which also uses `"hud_circle"`) was drafted. Expect such near misses to fix
  themselves as the rest of a unit is written.
- The first element of an array initialised with one constructed element (`CVector2D m[4] = {CVector2D(0, 0)}`)
  is set by the static initializer; the original zeroes `m_vecCachedPos[0]` and `m_vecCachedDelta[0]` that way.
- `LoadFromFile` adjusts edge widgets by a constant 0: `x + 0.0f` is kept (it isn't an identity for -0) while
  `x - 0.0f` folds away, which is why one branch has a `vadd` and the other only a store.
- `DrawHelpIcon`'s steering fallback is `WIDGET_PED_MOVE`, not the analog steering widget.
- Long generated functions were recovered with throwaway scripts (in the session scratchpad, not `tools/`): an
  annotator for the original's code (GOT slots, PLT targets, constant-island strings, `$d`/`$t` mapping symbols), an
  extractor turning `new X(...)` sequences into pseudo-source, and a small emulator for inlined `strcpy` stores.

## Next

- Draft `CreateAll` (the extractor output gives every construction; the device-form choices and flag edits need
  hand work) and `Clear`; then `LoadFromFile`'s layout and `GetWidgetValue2`.
