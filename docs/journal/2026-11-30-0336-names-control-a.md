# 2026-11-30: #2815, the constants in eleven Control units and CCamera::Init

**Done**

- The original's names where `tools/cuenums.py` listed them as only in the original: `CSetPiece`'s `SP_*` enum
  (setpieces.h:34) replaces our `SETPIECE_*` defines, `DEFAULT_SECS_TO_START_BEEPING` (onsctime.cpp's own enum),
  `CPedPathNode::BLST_FREE`, `CShinyText::HANDMAN`, `CCamera::TRANS_JUMP_CUT`, `CPlayerInfo::PLAYERSTATE_PLAYING`,
  `CONTEXT_GLOBAL_CAR_JUMP`, `ABA_FLAG_ISBLENDAUTOREMOVE`, the float stats' names (`RESPECT`, `FAT`,
  `TOTAL_SHOPPING_BUDGET`...), `CPickup::PICKUP_ONCE_TIMEOUT_SLOW`, `CDecisionMakerTypes::DEFAULT_DECISION_MAKER`,
  `DRIVEBY_AI_ALL_DIRN`, `CTaskComplexKillPedOnFoot`'s ducking and competence values, `BONETAG_HEAD` and `AE_RADIO`.
  `Init_overlay.cpp`'s `CCamera::Init` gets the original's file-scope `MIN_REAL_GROUND_DIST` (1.85f) and
  `INIT_TARGET_ZM_CLOSE_IN` (2.08378f): `m_fTargetCloseInDist`'s `0.233780026f` is their difference.
- `#define`s, names ours, for the timers, distances and tuning values in darkel, stuntjump, phones, curves, pedpath
  and setpieces.

**Learned**

- gangwars, onsctime, pedpath, phones, setpieces, stuntjump and trafficlights now have no enum only in the
  original. What's left in Control and Core is mostly an enum pulled in by a header's inline code we don't have
  (`RwTextureAddressMode` in the script units, the `*_MEM_ID` enum) and `case`-label-only uses we can't place.
- conversations' `m_Topic` values are the original's `AE_CONV_*` enum (GlobalSpeechContexts.h:6), which our Audio
  header doesn't have yet.

**Next**

- The rest of Control and Core, biggest first (`Camera.cpp`, `carctrl.cpp`, `Physical.cpp`, `pickups.cpp`...).
