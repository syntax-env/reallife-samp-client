# 2026-10-20: Code/Renderer glass (#72, 4 of 4)

**Done**

- `Code/Renderer/glass.cpp` builds from source: 20 of its 22 functions match. The other two are in
  `config/nonmatching.csv`; both are the same size as the original.
  - `CFallingGlassPane::Update`: one `vmul` in the gravity step has its operands swapped.
  - `CGlass::GeneratePanesForWindow`: register allocation (two row pointers swap `r1`/`r2`, and two vector
    subtractions load `y` before `x`).
- 121 units now build from source, and #72 is complete.
- Headers:
  - `glass.h` (from the reference header, plus inline `IsObjectGlass` and `GlassObjectKeepsOwnModel`).
  - `CColTrianglePlane` in `ColTriangle.h`, and `CCollision::CalculateTrianglePlanes`/`TestSphereTriangle`.
  - `CSurfaceInfos_c::IsGlass`, `Fx_c::AddGlass`, and RenderWare's `RWRGBALONG` macro in `bacolor.h`.
  - `CCamera` declares `CGlass` a friend, because `CalcAlphaWithNormal` reads the protected `m_cameraMatrix`.
    **Unconfirmed**: the DWARF records no friends. A public accessor would work as well.

**Learned**

- A function can be inlined into its callers and still have a global out-of-line copy: `FindFreePane`,
  `CalcAlphaWithNormal` and `FindWindowSectorList`.
  - `defsites.py` reports these as "inline", but the piece's symbol table shows them as `T`.
  - They are ordinary functions in the `.cpp`. Declaring them `inline` drops their copies, `.text` shrinks, and
    funcdiff doesn't notice: it only checks the functions we emit.
- Watch for a load hoisted above an early return. `BreakGlassPhysically` loads the pool size before its timer check
  returns, so the source initialised `i` at its declaration (`Int32 i = ObjPool.GetSize();`).
- A condition tested second in the original can be the first in the source. `WindowRespondsToSoftCollision` reads
  as `if (pEntity->GetUsesCollision() && ImpulsMagnitude > 50.0f && ...)`.
  - The original tests the impulse first, then loads the entity flags as a word (`ldr` + `ands`), not a byte.
  - Written in the order the original tests, the flag became a byte load.
- When a temporary vector's stores land in an odd order, check the components. The pane triangles lie in the
  matrix's X–Z plane, so the temporary is `CVector(x, 0.0f, y)`: the zero sits between the two coordinates on the
  stack.
- The order of two global stores can show only in the literal pool. Swapping `RenderHiLightPolys`'s two counter
  resets matched in funcdiff (which ignores pool words) but changed `make`'s `.text`.

**Next**

- `Code/Control/roadblocks.cpp` (#97), or the next chunk.
