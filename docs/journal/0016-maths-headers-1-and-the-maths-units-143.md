# 2026-10-20: Maths headers (#1) and the maths units (#143)

**Done**

- **#1, PR #201:** hand-written maths headers (`Maths.h`, `Vector.h`, `Vector2D.h`, `Rect.h`, `matrix.h`,
  `Quaternion.h`) and the RenderWare types they need; all pass the new `dwarf2h.py --check-src`. New tools:
  `defsites.py` (where each function was defined: inline in a header, or out of line) and `inline_users.py` (the
  smallest functions that inlined each inline, to test its shape). See [headers.md](headers.md#hand-written-headers).
- **#143 (stacked on #1):** `Maths.cpp`, `Rect.cpp`, `Vector.cpp` and `EulerAng.cpp` match and build into the
  identical library. `Quaternion.cpp` matches 8/9 functions (not `Set(float, float, float)`), `Matrix.cpp` 40/48
  (not `RotateX/Y/Z`, `SetRotate(float, float, float)`, `Rotate`, `Reorthogonalise`, `ForceUpVector`,
  `DecompressIntoFullMatrix`); both wait in `wip/Code/Maths/`.
- Header fixes found through them: `CMatrix()` inline, `InitSlerp` inline (and its `!= 0` test), `<stddef.h>` in
  `matrix.h`, `RwMatrixUpdate`/`RwMatrixDestroy` declared in `bamatrix.h`.

**Learned**

- See [headers.md](headers.md#hand-written-headers): `DW_AT_inline` isn't the `inline` keyword; float operation
  order follows the source; commutative operand order doesn't; `memmove` vs `memcpy`; Shoemake's Euler code.
- Brute force over statement orders and operand orders (thousands of compiles, minutes each) didn't crack
  `CQuaternion::Set(float, float, float)` or `CMatrix::RotateY`: the difference is in some other structure. The
  Rotate functions are the re3 shape up to the order of four multiplies' operands.

**Next**

- The open functions in `wip/` (a different approach: compare the LLVM IR shapes that give each schedule).
- The other header chunks (#2 RenderWare types, #3 entities, ...).
