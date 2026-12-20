# 2026-10-20: Code/Interiors (#142, 2 of 3) and a CI disk fix

**Done**

- `Code/Interiors/InteriorOffice.cpp` (7 functions) and `InteriorInit_overlay.cpp` (7: `InteriorManager_c::Init`,
  the furniture loader and its tables) build from source; the library is identical with 104 units from source.
- `InteriorShop.cpp` is in `wip/` with 9 of 10 functions matching: `Shop_FurnishAisles` is left (what was tried is at
  the top of the file). #142 stays open for it.
- Headers: `Interiors/Interior.h`, `FurnitureManager.h`, `InteriorManager.h`, `InteriorGroup.h` (from the reference,
  with `g_furnitureMan` and its stores, `g_interiorMan`), `CFileLoader::LoadLine(u_native)`.
- CI (PR #250): the build on main after #249 ran out of disk while Nix copied the unpacked NDK into the store. A
  first step now deletes the runner's preinstalled SDKs (.NET, Android, GHC, CodeQL...): 14 GB free before, 40 GB
  after, about 3 minutes.

**Learned**

- Six symptom rows (`docs/decompiling.md`): undefined arguments from dead argument elimination, an out-of-line copy
  funcdiff can't see missing, a callee inlined because its IR is smaller (two calls sunk into one), `(x | 1) == 3`,
  early-out block placement, stack slots shared by size.
- `locals.py` doesn't list every local: `Office_FurnishCenter`'s `right`, `top`, `offX`, `offY` only show in
  `llvm-dwarfdump --name=... --show-children`, which also gives the lexical blocks.
- Text order follows first reference (`docs/decompiling.md` §3): `FurnishOffice` calls `Office_FurnishEdges` and
  `Office_FurnishCenter`, so they come right after it although defined later.

**Next**

- `Shop_FurnishAisles`; then the next unclaimed chunks, smallest first (#77 Renderer, #190, #31).
