# 2026-10-20: Code/FrontEnd WidgetHelpText (#52, 4 of 4)

**Done**

- `WidgetHelpText` (`CWidgetHelpText`, the queued help-message box, 39/39) builds from `src/`. That completes #52.
- New and extended headers:
  - `WidgetHelpText.h` is complete, with `QueuedMessage`'s inline constructors and `Clear`.
  - `hud_colour.h` is new (`CHudColours`, `HudColour`).
  - `messages.h` gains `GetGxtStringLength`, `GxtStringCopy` and `GxtStringCompare`; `text.h` gains `gGxtString`.
  - `Widget.h` gains `GetCachedEnabled`, `GetScreenRect` and `GetElapsedTime` inline.
  - `sprite2d.h` gains `DrawBarChart`, and `TouchInterface.h` gains the per-widget `IsReleased`.

**Learned**

- A double constant in the literal pool whose low word is zero (`0xbfccccccc0000000`) is a float literal promoted to
  double: `GetElapsedTime() * 0.225f`, not `* 0.225`.
- `RenderStat` computes the bar chart's X, then sets it back to `fX` in the mid-screen branch. The width-based X
  survives only in the other branch, and the `GetStringWidth` call stays before the branch.
- A tail call that's 4 bytes off in an otherwise matching function can be a branch distance to a later function in
  the unit that's the wrong size (`ProcessTopStyle` → `RenderTopStyle`, across `RenderStat`).

**Next**

- #52 is done. `WidgetButtonAttack` is still in `wip/` (#51). Then the next FrontEnd chunk.
