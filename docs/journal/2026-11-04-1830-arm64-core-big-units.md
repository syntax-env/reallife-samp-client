# 2026-11-04: arm64, the big Code/Core units (wave 4)

**Done:** source fixes from the arm64 line table in Placeable, Matrix, Renderer, Pad, World and FileLoader_overlay
(#1855, #1857, #1852, #1861, #1862 and Matrix.o), each checked on both builds (armv7 stays at every function
matching, `make` identical). `Placeable.o`, `Matrix.o` and `Renderer.o` link from source on arm64 now.

- `Placeable.cpp`: `TransformPoint(s)` read `t.m_translate` directly (columns `+ t.m_translate.x` at 47/64), so the
  three functions are `CSimpleTransform`'s friends (clang's DWARF has no friend records). `IsWithinArea` (both)
  declares `posn` before the swaps (DWARF line 429) and tests `if ((posn.x >= x1) && (posn.x <= x2) && ...) return
  true; return false;` (columns 14/21/32 per line). `AllocateMatrix` returns early when there's a matrix: the
  allocation's statements are at depth 1 (columns 20/9/10).
- `Matrix.cpp`: `SetRotate[XYZ]Only` and `SetRotate(fff)` call `Cos` before `Sin` (DWARF locals `ca`/`sa`,
  `cax`/`sax`..., `saz_x_sax`, `caz_x_sax`). `SetRotate`'s two negations of `cax` (`docs/symptoms/
  arm64-shared-fneg-stays-a-separate-fneg.md`). `operator+` adds element by element (lines 913-924).
  `CMatrixSerialize::operator=` is a `memmove` (all loads before the stores; this function is space-indented, so its
  call is at 42:5 and the store at 44:14). `Reorthogonalise` and `ForceUpVector` work through the DWARF's locals
  (`TempUp`, `TempRight`, `TempForward`, `Length`, `RLength`; `CMaths::Sqrt` and a division, not `RecipSqrt`) and
  store the matrix last; `ForceUpVector`'s rows are `-NewUp.y * zy + NewUp.z * yy` and the like (the columns: the
  original aligns the rows without a minus sign one column right). `Invert` clears `tx`, `ty`, `tz` in three
  statements on one line (813:12/48).
- `Renderer.cpp`: `GetLodRenderListBase`/`GetLodDontRenderListBase` are `&PC_Scratch[24]`/`[8192]` (`int[16384]`): 96
  and 32768 bytes on both builds, where `(EntityInfo *)PC_Scratch + 12` doubled on arm64. `emu_ArraysGetID` takes a
  `u_native` (`_Z15emu_ArraysGetIDy` on arm64; Renderer.cpp declared it `unsigned int`, a call to another symbol
  that only `make` would catch).
- `Pad.cpp`: `CControllerState::CheckForInput` is one `if` over lines 206-211 then `return true; return false;`
  (ours returned the `||` chain, which keeps one `ret` per operand). `CPad::IsFlyingRCVehicle` has a block with
  `nVehicleType` (DWARF line 2009). `StartShake_Distance` has one local, `Distance` (line 842), the sum over three
  lines and the test on its own line.
- `World.cpp`: `SprayPaintWorld` tests `nOldAlpha != 255 && nAlpha == 255` (columns 18/25/36);
  `TestSphereAgainstSectorList` sets `OurColSphere.m_vecCentre = CVector(0.0f, 0.0f, 0.0f)` (one store of 8 bytes and
  one of 4, column 27).
- `FileLoader_overlay.cpp`: `CreateCarColourTexture` uses RenderWare's `RwImageSetPixels`/`RwImageSetStride` macros
  (both stores at column 2, pixels first); `LoadCdDirectory` tests `info.size > ms_streamingBufferSize`.

**Checked and left:** `CPlaceable::GetUp()` as an if/return over Placeable.h:191-192 (the line table supports it)
changes nothing in `CCam::GetCoreDataForDWCineyCamMode` on either build: the y/z registers of the copied vector stay
swapped (z in `s0` in the original). Neither `*(CVector *)&m_pMat->xz`, three floats, an `else`, nor a local fixed
it; the header keeps the `?:`. `CQuadTreeNode::FindSector(const CVector2D &)`: the DWARF has `ChildIndex = -1`
(const) and an unused `bTop`, the returns are at depth 3 (lines 330/341) and the function ends at the else branch
(348); writing it that way doesn't change the scheduling of the two centre computations (centreX's fadd/fmul come
before the position's loads in the original), so it wasn't kept. `CPad::Clear`: a chained assignment
`bDisablePlayer... = ... = false` against separate statements made no difference (the stores at 0x120/0x123 stay
swapped). `CFileLoader::LoadCollisionFileFirstTime`: the original spills `level` to the stack (its address is taken,
`ColModel.h:209` reloads it) and reads the tag as one 64-bit load.

**Left (not linking on arm64):** Camera (26 functions), Collision (14), Physical (12), player (12), Entity (4),
QuadTree (4), Init_overlay (6), Pad (`UpdatePads`, `AimWeaponUpDown`, `Clear`), World (`ProcessLineOfSight`),
FileLoader_overlay (`LoadCollisionFileFirstTime`), ControllerConfig (3; its layout waits on `DWORD`, the triage's fix 3).
