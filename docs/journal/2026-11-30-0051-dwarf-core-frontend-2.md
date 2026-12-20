# 2026-11-30: DWARF pass over ten more Core and FrontEnd units

**Done.** I fixed locals, scopes, location lists and inlined calls against the original's DWARF in `Wanted`,
`General`, `cutscenecamera`, `Main`, `MobileMenuMap`, `Telemetry`, `AdjustableHUD`, `WidgetSlider`,
`WidgetListShop` and `loadingscreen`. The bytes are unchanged on both architectures.

**Learned.**
- When a block holds a function's locals and nothing else, look for an early return or an inverted `if`.
  - `CWidgetSlider::Draw` starts with `if (!m_Color.alpha) return;`. The columns of `!` and `alpha` show it.
  - `CWanted::SetPursuitCop` wraps its body in `if (CanCopJoinPursuit(pCopPed) == true) { ... }`.
  - `CLoadingScreen::RenderSplash` tests the inverted condition, so its whole-picture block comes first (line 394,
    before the crop block at 399).
- `CAdjustableHUD`'s scale comparisons use `fabsf` (no inline entry, same bytes). `ABS` changes the bytes there,
  because its argument holds `SCALE_*` macros that call `IsWideAspect()`, and the macro evaluates them twice.
- In `Telemetry`, the HEADER-TEMP copy of `ReadNoEndian` had become unnecessary, because `fileMgr.h` now has
  `CFileMgr::ReadNoEndian`. Using it gives the original's inline entries and their `err` local.
- In `Menu_MapUpdate`, the variable that does the work is `zDirection`; the original's `zoomPower` is a folded
  static (it's listed with the statics and has no location). Its value isn't in the binary, so it's declared with
  none.
- After a dedent, `clang-format` rejoins argument lists that the original kept one argument per line, and the rows
  get worse (`CWidgetSlider::Draw`'s `RectNotch`). A `// clang-format off` around that one statement keeps the
  original's lines.

**Left.**
- `VehicleModelInfo`:
  - `SetEditableMaterialsCB`'s `index = -1` at the declaration fixes the location list but moves a row to line 0,
    so it was left out.
  - `UseReducedMaterialListCB`'s `index` block and the `i` loop of `AddUniqueMaterialToList` have no code in the
    original, and I don't know what they were.
- `Main`:
  - `NewTileRendererCB`'s `shadowZ` is `=FLT_EPSILON d0` in the original. The epsilon is added on line 2006, in the
    `n` expression, so neither an initialiser nor a `+=` gives it.
  - `RenderScene` has an extra `MobileSettings::Get`.
- `cutscenecamera`: `NotAtEnd` is `=1 =0` in the original and `const=1` in ours. Putting the assignments in the
  other order doesn't help.
- `loadingscreen`: `LoadSplashes`'s `i` has a third `=0 =1` range in the original.
- `AdjustableHUD::Update`: the original assigns `m_RectScreen` without the `CRect` constructor, and its
  `GetCenter()` shape differs.
