# 2026-10-18: Flags checked on C++, RenderWare and the OS wrapper

**Done**

- Checked the flags on four kinds of code, each a sample in `experiments/flags/`:
  - `Matrix.cpp`: `CMatrix` and `CVector` members (constructors, destructor, inline helpers, RW interop, `sinf`/`cosf`
    calls): 20/22.
  - `TaskSimpleNone.cpp`: `CTaskSimpleNone` and its bases (vtables, inline virtuals, class `operator new`/`delete`,
    deleting destructor): 9/9.
  - `RwSmall.cpp`: RenderWare `RwBBox*`, `RwMatrixUpdate`, `RwFrameGetRoot`/`RwFrameDirty`: 6/6.
  - `OSWrapper.cpp`: OS wrapper mutexes, semaphores, `OS_FileWrite`/`OS_FileGetState`: 10/10.
- Added `-fno-math-errno` to `tools/cc.sh` (for all code; zlib and libjpeg are unchanged, 75/75 and 185/189).

**Learned**

- **`-fno-math-errno` is a missing flag.** `CVector::Normalise` has a bare `vsqrt.f32` with no fallback call to
  `sqrtf`, and `CMatrix::SetRotateZ` only schedules its stores between `sinf` and `cosf` without errno.
  `-ffast-math` and `-funsafe-math-optimizations` still don't match.
- **RenderWare uses `-ffinite-math-only`**, like the game: `RwBBoxAddPoint` and `RwBBoxContainsPoint` match only
  with it. So RenderWare was built with the game's flags, not the libraries'.
- The OS wrapper matches with the same flags, but none of its matched functions use floats, so `-ffinite-math-only`
  is unconfirmed there.
- **RenderWare is compiled as C++** (mangled names such as `_Z14RwBBoxAddPointP6RwBBoxPK5RwV3d`).
- **Correction:** this NDK's clang defaults to `gnu++98` (`__cplusplus` is `199711L`), not `gnu++14`. `nullptr`
  doesn't compile without `-std=c++11`. No sample's code changes between `c++98` and `gnu++14`.
- **The game is C++11 or later**, found right after: libc++'s `std::nullptr_t` is `decltype(nullptr)` in every C++
  compile unit, which only happens in C++11 mode. `tools/cc.sh` now passes `-std=gnu++11` (C++11 vs 14 and `gnu`
  vs strict are unconfirmed). The C++ library is libc++.
- C++ codegen matches without extra flags: vtable stores, deleting destructors (an abstract class's `D0` is a `trap`),
  tail calls to class `operator delete`, and NEON `vld1`/`vst1` for 64-byte copies.
- Source-shape notes: `CMatrix::CopyOnlyMatrix` is a `memcpy` of 64 bytes, but the inlined copy in `CMatrix(const
  CMatrix &)` and `operator=` schedules its loads differently (unresolved). `RwBBoxContainsPoint` only matched with
  the box on the left of each comparison. `CTaskSimple`'s virtual is `IsSimpleTask`, not re3's `IsSimple`.

**Decided**

- `-fno-math-errno` joins the baseline flags for all code until a library shows otherwise.
- RenderWare gets the game flags (`tools/cc.sh` without `--lib`).

**Next**

- Confirm `-fno-math-errno` on a library that calls libm (OpenAL Soft or mpg123), and `-ffinite-math-only` on an OS
  wrapper function with float comparisons.
- Check a virtual *call* site (only vtable setup has been checked so far).
- Generate headers from DWARF.
