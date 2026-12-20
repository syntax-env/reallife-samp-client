# 2026-10-19: skeleton.cpp, Code/Bugstar, OctTree.cpp (#164, #121, #148)

**Done**

- `Code/skeleton/skeleton.cpp` (34 functions, RenderWare's sample skeleton with the preset views), the three
  `Code/Bugstar` units (`BugstarInterface.cpp`, `BugstarPC.cpp`, the code-less `BugstarPS2.cpp`) and
  `Code/Clothes/OctTree.cpp` (24 functions) build from source; the library is identical with 69 units from source.
  Stacked on #226.
- `tools/cc.sh` adds libc++'s include paths for C++ (`docs/toolchain.md`): `skeleton.cpp` calls `acos(float)`,
  which needs libc++'s `<math.h>` overloads. No unit changed, libjpeg stays at 186/189. `dwarf2h.py`'s layout check
  now includes `<math.h>` before its `#define class struct`, which broke libc++'s templates.
- New partial headers: `skeleton/skeleton.h` (all its types), `skeleton/platform.h` (the `ps*` layer; the name is
  RenderWare's convention, **unconfirmed** here), `RwStuff/setup.h`, `RwStuff/MemoryMgr.h`,
  `OSWrapper/OS_BASE/OS/OSSystem.h`, `Bugstar/BugstarPC.h`, `Clothes/OctTree.h`; RenderWare macros
  (`RwCameraGetFrame`, `RwMatrixGetAt`/`Pos`, `RwV3dDotProduct`/`Scale`/`Sub`, `rwPI`, `rwsprintf`, `rwstrcat`,
  `rwsscanf`, `rwObjectGetParent`) and the `RwEngine*` declarations.

**Learned**

- `funcdiff.py` can't see a literal pool's entries swapped between two globals (they're relocated bytes): `make`
  caught it twice (`RsDestroyPresetViews`, `COctTree::ReduceTree`), both fixed by swapping two stores.
- `COctTree` lives in a `CPool<COctTree, COctTree>` through class `operator new`/`delete`; the pool's inline
  `GetSlot` check survives where the result is passed to a call and folds away where it's dereferenced.
- Playbook rows for the rest: `memcpy` into a `char` buffer, `new char[int]`'s length check, copy-loop counters,
  `if (x < 0)` first, an empty `if` branch, reading a matrix's position before the calls, one exit for a shared
  result, RenderWare's `RsSetDebug`.

**Next**

- More small chunks (`RWMBR/SDK/plugin` 3/3, `Code/Weapons` 3/3, `RWMBR/SDK/world` 2/5, ...); `TimeCycle.cpp`,
  `Game.cpp`, `Main.cpp`; FAKEMATCH cleanups #217 and #219.
