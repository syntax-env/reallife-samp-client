# 2026-10-21: Code/FrontEnd SteeringSelection and TouchLayoutSelection (#55, 9 of 9)

**Done**

- `WidgetRegionSteeringSelection` builds from `src/`, and `WidgetRegionTouchLayoutSelection` moves there from
  `wip/`: #55 is complete. `make` is identical. This is also the first pull request checked by the new `verify.yml`.
- `CRect::IsInside(const CVector2D &)` is now `if (v.x >= left && v.x <= right && v.y >= bottom && v.y <= top)
  return true; return false;`. All the units that use it still match.

**Learned**

- The shape of an inline decides how its users' else-if chains fold. With `IsInside` as one `&&` expression, clang
  folded the last two choices of `OnInitialTouch` into a select (both selection widgets), and `Update` shared one
  block where the original duplicates a test. The if/return form gives the original's code in all of them.
- The first attempt (`if (outside) return false;`, chosen because the DWARF columns of `Rect.h`'s line seemed to
  fit it) matched both widgets but broke `CWidget::CoordsAreInsideWidget`. My local build missed that: an
  earlier test had deleted the `.d` dependency files, so `Widget.o` wasn't rebuilt when `Rect.h` changed. The new
  `verify / match` check caught it on its first real run, building from scratch. Trying each candidate body
  against every user of `IsInside` settled it; the column reading was wrong.
- Clang orders the operands of float adds and multiplies by when their values were computed. Swapping them in the
  source does nothing; moving where a value is computed does. `DrawButtons` reads one rect's centre into `fCenterX`
  before the call that follows, as the DWARF's inlined `GetCenter` call lines (242, 251, 268) show.

**Next**

- The FrontEnd chunks after #55. The `wip/` FrontEnd units (`WidgetButtonAttack`, `WidgetPlayerInfo`,
  `WidgetRegionDriveHybrid`) don't change with the new `IsInside`.
