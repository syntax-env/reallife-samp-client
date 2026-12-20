# 2026-11-05: arm64, Widget, WidgetButton and WidgetButtonEnterCar link (#1778)

**Done:** the three units link from source on arm64 and their rows are gone from `config/nonmatching-arm64.csv`.
`make` and `make ARCH=arm64` are identical. No FAKEMATCH, no header change.

- `CWidget::ManageAlpha`: `m_fElapsedTime * m_fFadeRate`; `CWidgetButton::Pulsate`: `m_fPulssateTime + m_fElapsedTime`.
  Both were one difference in the order of the loads, which a `double` and a `float` hide from the arithmetic
  (`docs/symptoms/arm64-operand-swapped-by-instcombine-still-orders-the-loads.md`).
- `SetEnterCarVehicleType`: `m_RectDot = CRect(x - s, y - s, x + s, y + s);`, from the four evenly spaced columns of
  line 108 (`docs/symptoms/arm64-fields-computed-out-of-order-are-constructor-arguments.md`).
- DWARF, no byte changed: `atan2f`/`cosf`/`sinf` in `SetEnterCarVehicleType`, `fabsf` in `CWidget::Update`, the
  ternary for `fPhaseScale` (its declaration line has both tests' columns), and the DWARF's names `fScale`, `ndxTouch`,
  `vecVehicle` (a local in the constructor).

**Learned:** all three took one read of `lines.py --cols`: the columns of a load are the source's operand order, even
where the operation that uses them says the opposite.

**Unconfirmed:** columns that don't fit the text, with no effect on code: `Pulsate`'s first argument is 2 columns
further than `fmodf(` allows, the first argument of `CRect(` in 108 too, and `Pulsate`'s line 90 has its true value at
:161, further than ours.
`tools/dwcmp.py` isn't clean for `Widget.cpp`, the same on both architectures: `send` is `const` in `SetScissor`,
`GetPinchDistance`'s `pWidget` and `i` have other locations, `CWidget::Update`'s `CMaths::Max` is on another line, and
`IsTouched` has one `GetInitialTouchWidget` more than the original.

**Next:** nothing left for these three units. #1778's other units are outside this work.
