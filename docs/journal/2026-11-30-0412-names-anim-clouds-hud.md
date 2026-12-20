# 2026-11-30: #2815, pool and name sizes in Animation, clouds, coronas and the HUD

## Done

- Names of our own (`// name ours, not the original's (unconfirmed)`), `#define`s expanding to the literal as
  written:
  - `AnimManager.h`: `MAX_ANIM_BLOCKS` (180), `MAX_ANIM_ASSOC_DEFINITIONS` (145), `ANIM_NAME_LENGTH` (24, the
    IFP names `CAnimManager::LoadAnimFile` reads and the definitions' required animation names), used in
    `AnimManager.cpp`.
  - `CutsceneMgr_overlay.cpp`: `CUTSCENE_DIR_SECTOR_SIZE` (2048). The cutscene object model range (300 to 319)
    stays numbers: model IDs aren't named in this sweep.
  - `clouds.cpp`: `NUM_LOW_CLOUDS`, `NUM_FLUFFY_CLOUDS`, the position tables' sizes and the loops over them.
  - `Coronas.h`: `NUM_CORONA_TEXTURES` (10, one per `CORONATYPE_*` before `CORONATYPE_NONE`).
  - `hud.h`: `HUD_MESSAGE_LENGTH` (400), `HUD_BIG_MESSAGE_LENGTH` (128).
