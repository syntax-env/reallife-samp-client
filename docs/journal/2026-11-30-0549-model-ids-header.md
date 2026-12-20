# 2026-11-30: tools/model-ids.py and ModelIds.h (#2817, step 1)

## Done

- Ported the PC repository's `tools/model-ids.py`: it writes `src/Code/Core/ModelIds.h`, a `#define MODEL_<NAME> <id>`
  for each of the game's 14832 models (IDs 0 to 18630), sorted by ID and grouped by IDE file and section, from the
  two OBBs read as zips (nothing extracted), or from an extracted tree (`--game`). `--check` compares with the
  committed header. Name rules as the PC tool's (lowest ID keeps a shared name, last definition of an ID wins).
- No literals replaced yet (step 2 of #2817). `make` and `make ARCH=arm64` stay identical with the header added; a
  trial include in `AECollisionAudioEntity.cpp` with `MODEL_MOLOTOV`/`MODEL_SATCHEL` in three comparisons kept both
  builds identical, and `tools/cuenums.py --brief` showed no change on either architecture (the object's DWARF only
  differed in line numbers, from the extra `#include` line). Reverted.
- `docs/workflow.md#naming`: model IDs use `ModelIds.h`.

## Learned

- **The patch OBB doesn't override the main one.** `CFileMgr::Initialise` adds the main OBB to the zip storage
  before the patch, and `ZIPFile::FindFromStorage` returns the first archive that has the file, so on a shared file
  the main OBB would win. They share none: `default.dat`, `gta.dat`, `default.ide`, `vehicles.ide`, `peds.ide` and
  `txdcut.ide` are only in the patch, the map IDEs only in the main OBB. `OS_FileOpen` tries the APK's assets
  before the zips; the APK has no `.ide` and neither level file. The tool searches main, then patch.
- Android's loader reads lines a little differently from the PC tool's rules: `LoadObjectTypes` only skips a line
  *starting* with `#` (the PC tool cuts at any `#`), starts a section on any line whose first four characters name
  one (the PC tool needs a single-field line), ends it on any line starting with `end`; `LoadLevel` stops at
  `EXIT`, and objs/tobj/hier/anim lines too short to scan add no model. The tool follows Android's rules; on this
  data they give the same result as the PC's (no mid-line `#`, no odd headers, no short lines).
- **The IDs are the PC's**: the same 14832 models, IDs, names and notes as gtasa-pc-matching's
  `src/Game/Core/ModelIds.h`, only `#define`s instead of its enum. `gta.dat` also names `DATA\TXDCUT.IDE`, which
  only has a `txdp` section, so it gives no IDs and isn't in the source list (the tools list only files with models).

## Next

- #2817 step 2: replace the literal model IDs in `src/` with the names, a directory at a time.
