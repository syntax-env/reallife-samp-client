# 2026-10-20: Code/FrontEnd WidgetInfoFrame, WidgetHorseResults (#52, 2 of 4)

**Done**

- `WidgetInfoFrame` (27/27) and `WidgetHorseResults` (23/23) build from `src/`.
- `Widget.h` gains `SDataCell`'s inline constructors. `font.h` gains `GxtCharStrcat`/`GxtCharStrcpy`, `hud.h` gains
  `CHud::bDrawingVitalStats`, and `sprite2d.h` gains the four-colour `DrawRect`.

**Learned**

- `CWidgetHorseResults::Draw` switches on `ndx - 1` (cases 0 to 4), not on `ndx` (cases 1 to 5).
  - Both give the same jump table, but LSR then keeps the loop counter as `ndx - 1`: `mov r6, #-1` … `adds r6, #1;
    cmp r6, #6; blt`.
  - The other loop needed `ndx < nDataCells`, after an early return when `nDataCells != 7`.
  - A loop counter counting down where the original counts up from -1 points at the counter's other uses.
- A row height chosen per row and added after drawing (`fTop += ...`) has to be an `if`/`else`. The same condition as
  a ternary is merged with the identical test at the top of the loop.
- `RectColoredSquare` matched only when assigned with the four-float constructor,
  `CRect(l + p, b + p, l + p + size, t - p)`. Member assignments kept the operands of one `vadd` the other way round,
  in every order.

**Next**

- `WidgetList` and `WidgetHelpText` (#52).
