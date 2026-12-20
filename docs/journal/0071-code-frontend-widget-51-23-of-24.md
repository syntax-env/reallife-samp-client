# 2026-10-20: Code/FrontEnd Widget (#51, 23 of 24)

**Done**

- `Widget` (`CWidget`, the base of every touch widget, 59/59) builds from `src/`.
- New hand-written headers: `HoldEffect.h` (with `SetScreenCoords` and `SetProgress` inline) and `WidgetHelpText.h`,
  both from their reference headers.
- `Widget.h` gains `GetInitialTouchWidget` inline. `sprite2d.h` gains `SetTexture` and `DrawCircleAtNearClip`.
- One FAKEMATCH, with cleanup issue #275: `CoordsAreInsideWidget` passes copies of `vecCoords` to `CRect::IsInside`,
  so both coordinates load before the branch.
- Left in #51: `WidgetButtonAttack` (in `wip/`). The original compiles its weapon switch, one statement per case, to
  a `tbb` jump table, and ours still becomes a lookup table of string pointers.

**Learned**

- A `CRect` built with the four-float constructor from another rect's fields
  (`CRect(r.left, r.bottom, r.right, r.top)`) is copied with NEON. The temporary is raised to 16-byte alignment and
  the stack is realigned (`bfc`), as in `CWidget::Visualize`. That's a real source shape for the realignment
  `decompiling.md` reproduced with `aligned(16)` in `FrustumSphereCB`.
- A pointer comparison's operand order shows in `cmp`: `pWidget == m_pInitialTouchWidget[i]` gives `cmp r0, r2`, the
  reverse `cmp r2, r0` (`GetPinchDistance`).
- `CWidget::SetTexture` and `ClearTapHistory` are used by the constructor before their definitions, so they're emitted
  right after it, as the original's symbol order shows. Nothing special is needed in the source.
- A literal pool vector can be misread by its first lane: check the `adr`'s target alignment before taking constants
  from it (`Visualize`'s `{2, -2, -2, 2}`).

**Next**

- #51 is done but for `WidgetButtonAttack`. Then the next chunk.
