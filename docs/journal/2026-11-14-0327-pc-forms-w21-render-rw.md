# PC forms, wave 21: shadow camera, wander path, heli sniper, UV anim, MatFX

## Done

Checked five of the maintainer's "worth checking against Android's binary" issues from the PC 1.0 match against
Android's binary, and adopted PC's form in all five: both builds stay byte-identical (`make`, `make ARCH=arm64`), and
the DWARF and line table get closer to the original's.

- #2454 `CShadowCamera::SetCenter`: a `RwV3d *camPos = &camMatrix->pos;` local, declared right after `camMatrix`
  (the original's 201-203, no blank line), used for the copy and `RwV3dIncrementScaled`. `dwcmp`'s `missing:camPos`
  is gone; the copy's row is at the `=` of `*camPos = *center;` as in the original (205:13).
- #2456 `CPedGeometryAnalyser::IsWanderPathClear`: `CVector startPos(vStart.x, vStart.y, fHeight)` and
  `CVector endPos(...)`, the call taking `CVector(startPos)`, `CVector(endPos)`. The row sequence (1551, 1554, 1553,
  1573:36, 1573:54, 1573:6, 1573:5) is now the original's row for row; `dwcmp`'s extra `CVector::CVector` inlined
  calls and `endPos`'s location (`r10+0` against the original's none) are gone.
- #2457 `CHeli::TestSniperCollision`: `-0.05f + CGeneral::GetRandomTrueFalse() * 0.1f`. The add's row now comes
  before the call's in column order, as in the original (1656:37 add, :39 call, :69 mul).
- #2460 `RpUVAnimKeyFrameStreamGetSize`: `RwInt32 size; size = sizeof(RwInt32); size += call; size += frames;
  return size;`. `dwcmp`'s `missing:size` is gone and the rows (call line's `:86`, `:13`, the second line's load,
  `+=` on the first line, `+=` on the second, return) are the original's.
- #2471 `MatFXMaterialStreamRead`: `bumpMapData` taken at the top of the bump map case. Android's DWARF gives it no
  location and its line table has no row for it (the address folds into the stores), so Android can't tell the
  order; same bytes on both builds, so the PC SDK object decides.

## Learned

- The original's `RpUVAnimKeyFrameStreamGetSize` loads `numFrames` at 263:67, where `size += animation->numFrames *
  (...)` would put it at :24: the second `+=`'s operand is spelt some other way (**unconfirmed**; the frame size may
  come first or be a single `sizeof`). Same bytes either way.
- The original writes `GetRandomTrueFalse()*0.1f` with no spaces (the multiply's row is at :69, right after the
  call's `()`).

## Decided

Nothing new: the brief's rule (same bytes and DWARF no worse: PC's form) covered all five.

## Next

Nothing left from these issues.
