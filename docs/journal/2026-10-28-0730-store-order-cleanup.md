# Store-order FAKEMATCHes: chained assignments

## Done

- Five cleanup issues (#530, #551, #562, #576, #587) had member stores that only matched in an order the line table
  contradicts. Three are one cause, now fixed without a workaround:
  - **#587** `C3dMarkers::Init` (`wip/Code/Renderer/specialfx.cpp`):
    `m_pRpClumpArray[5] = m_pRpClumpArray[6] = m_pRpClumpArray[0] = LoadMarker("diamond_3");`
  - **#562** `CMenuManager::Initialise` (`wip/Code/FrontEnd/Frontend.cpp`): `oldMousePosX = oldMousePosY = 0;`
  - **#551** `CPad::Clear` (`wip/Code/Core/Pad.cpp`): `bHasCheated = bDoorsLocked = false;` and
    `bDisableForbiddenTerr = bRegainControl = false;` (any of four chained pairings matched; the line table only fixes
    `bHasCheated` at 329 before `bDoorsLocked` at 330).
- **#530** (`CAEPedlessSpeechAudioEntity::Initialise`) and **#576** (`CCamera::Init`) aren't fixed; what was ruled out is
  in their FAKEMATCH comments.

## Learned

- A chained assignment written over several lines stores right to left: the inner assignment's store runs first and
  carries its own (later) line. So "line N+1 stored before line N, same value" in the line table means a chained
  assignment, not a workaround. Added to `docs/decompiling.md` §4.3 (the chained-assignment row).
- #530: none of the 2520 orders of its seven stores with `m_PedType` (line 3096) before `m_bFemale` (3098) matches, nor
  the five bools chained (all five, or the four merged into the word at 0x98) at any position. The original stores
  `m_bFemale` and the merged bool word before `m_PedType`, and materialises `m_PedType`'s 4 under line 3098.
- #576: the line-table order with any of the 24 orders of the four Z extras (one `vst1`, one line) vectorises
  `GroundOne..OneZExtra` at 0x224 instead of the four Z extras at 0x230; the values differ, so chaining can't apply.

## Next

- #530 and #576: something other than statement order decides them (SLP grouping for #576; scheduling of the merged
  bool store for #530).
