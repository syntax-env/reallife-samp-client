# 2026-11-04: arm64 for savegame_overlay.cpp

**Done (#1876, batch B2):** `savegame_overlay.cpp`'s owned functions differing on arm64 went from 19 to 1
(`CTheScripts::Save`). armv7 stays identical, the arm64 build too. The unit still doesn't link alone on arm64 (that
one function).

- Fix 4 of the arm64 triage (`CVehicleSaveStructure::m_Matrix` as `CMatrixSerialize` on arm64) landed with #1702
  in the same form; with it `CVehicle::Save/Load` and `CVehicleSaveStructure::Construct/Extract` match.
- **The arm64 build saves through serialize structs** where armv7 saves the object itself. The arm64 DWARF shows
  each as a local of a `...Serialize` type and an inlined copy helper, on lines armv7's line table doesn't use:
  - `CRadar::Save/Load`: a local `sRadarTraceSerialize` through `CopyToRadarTraceSerialize` /
    `CopyFromRadarTraceSerialize`. Both helpers were already in our source, since armv7 keeps them out of line.
  - `CPickups::Save`: a local `CPickupSerialize` (new in `Arch64Serialize.h`, from its line 1080): the value, the
    object pointer cut to 32 bits, and a 24-byte copy of the rest. `CPickups::Load` reads 32 bytes into the pickup
    and moves the tail up by 4.
  - `CTheScripts::Save/Load`: a `CRunningScriptSerialize` (new, line 1356) through `CopyToSerializedScript` /
    `CopyFromSerializedScript`. These are arm64-only functions, lines 2478-2486. They copy only the name and
    everything from `StackDepth` on, and their columns show `CopyFrom`'s body indented with spaces.
  - `CPedSaveStructure::Construct`: the weapons are copied one by one (an `int i` loop, lines 640-641), since
    `CWeapon` is 32 bytes on arm64 and `CWeaponSaveStructure` 28; armv7 uses one memcpy (line 645). Once
    `Construct` matched, `CPed::Save` and `CPlayerPed::Save` stopped inlining it and matched too.
- **Fixes the DWARF supported on both builds** (armv7 unchanged):
  - `SavePedPool` calls `GetModelIndex` (2074) before `GetPedType` (2075).
  - `LoadObjectPool` stores `objectsLoaded[objectsLoadedSize]` with the increment as a separate statement: the
    store's `=` column, and the two increments merged into line 0.
  - `CTheScripts::Load`'s `PCStack` restore is an `if (StackPointer == 0) ... else` (rows 3126 and 3129).
  - `CTaskComplexUseSequence::CreateTask` (TaskBasic.h, B1's header) uses locals `p1`/`p2` and the inline
    `SetProgress`, as the DWARF has them.
- `CAudioEngine::Load` copies its `tMissionSlotSettings` with a memcpy, marked FAKEMATCH (#1955).

**Learned:** the many `Task*::Serialize` "differences" in this unit's funcdiff are COMDAT copies the original kept
from other units, where `AddDataFence` and `ClassSerializeError` aren't inlinable. They don't count. List owned
functions by the unit's `text_ranges` in `config/units-arm64.csv`. A full `src/` copy under the long scratch path
doesn't compile with `clang.exe` under wine (the include paths get too long); `GTASA_CLANG=linux` works for such
experiments.

**Next:** `CTheScripts::Save`. Two `mov wN, wzr` swap in the invisibility loop's else block. Declaring `EntType`
before `EntityIndex` fixes arm64 and breaks armv7, and swapping the else's assignments doesn't help: work it from
the IR (§5). The rest of B2's units (Vehicles, Weapons) weren't started this session.
