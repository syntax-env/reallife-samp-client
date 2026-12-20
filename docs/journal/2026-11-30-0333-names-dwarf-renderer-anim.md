# 2026-11-30: #2815, the DWARF's names in Renderer, Animation, FrontEnd and Audio

## Done

- Ran `tools/cuenums.py --brief` over every unit in `Code/Audio`, `FrontEnd`, `Renderer`, `Event`, `EventHandler`
  and `Animation`, and used the names it lists as only in the original where the unit writes the number:
  - `watercannon.cpp`: the original's 14 file-scope `TweakFloat`s (gun elevations, limits, rates, nozzle lengths,
    jet speeds, the push fractions), as `static TweakFloat` (with `DEGTORAD(...)` initialisers where the code had
    them); the swat van's model index stays a number.
  - `Coronas.h`/`.cpp`: `CCoronas::MAX_NUM_CORONAS` and `SPECIALCORONA_*` (replacing our `CORONA_ID_*`),
    `CORREFL_NONE`, `PLTYPE_*`, `LOOKING_BEHIND`, `AREA_MAIN_MAP`. `NUM_CORONAS` stays for the header's array.
  - `Shadows.cpp`: `STATUS_ABANDONED`, `AREA_MAIN_MAP`, `PLTYPE_POINTLIGHT`, and `bUseFogForShadows` (where it was
    used is ours, unconfirmed: the fog render state's two `FALSE`s).
  - `fluff.cpp` (`CORREFL_NONE`, `GAME_OBJECT`), `specialfx.cpp` (`BONETAG_NECK`), `HID.cpp` (`OSX360_AXIS_*`),
    `CloudSaves.cpp` (`SLOT_FILLED`), the two `WidgetRegion*Selection.cpp` (`FO_*`), `AEScriptAudioEntity.cpp`
    (`AE_SOUND_NOT_PLAYING`).
  - `AnimBlendAssociation.cpp`, `AnimBlendNode.cpp`, `AnimBlendUpdate.cpp`: the `ASSOC_*`/`SEQ_*` macros to the
    DWARF's `ABA_FLAG_*`/`ABS_FLAG_*` enums (the original's units use them; the macros stay for the other units).

## Learned

- Still only in the original, not found in the code: `MemInfo.h`'s memory IDs (AnimBlendHierarchy, AnimManager,
  streaming, CustomCarPlateMgr: probably a memory-ID push that compiles to nothing), `AssocGroupId` in Shadows,
  PostEffects, specialfx, weather and AudioEngine, `eBlocks`/`eSaveLoadError` in MobileMenuImpl, `CAR_*` in
  RpAnimBlendClump, the weapon enums in CutsceneMgr_overlay, RenderWare's raster/filter enums in PlayerSkin.

## Next

- Names of our own for the remaining literals in these directories.
