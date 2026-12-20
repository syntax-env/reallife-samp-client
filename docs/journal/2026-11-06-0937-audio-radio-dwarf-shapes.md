# Audio closing pass: the radio's DWARF locals and what they gave away (#1503, #1505, #1507)

**Done**:
- #1503 (#2365): CAESound's environment bits (`SOUND_*`, our names) moved to AESoundManager.h, and every flag argument in AEPedAudioEntity and AEFrontendAudioEntity uses them.
- #1505: AERadioTrackManager.cpp's dwcmp is down to two `order:` hints and one inlined-loclists hint.
- #1507: AEVehicleAudioEntity's flags are named, and ProcessPlayerVehicleEngine's calls-missing/calls-extra are gone.

No byte changed on either build.

**Learned** (each one matched the bytes and cleared a dwcmp line):
- **Two leading locals that no branch needs can come from SimplifyCFG's hoisting.** ChooseTracksForStation called `ResolveProbability(0.5f)` twice before branching, so the draft kept the results in `bIdent` and `bIdentFirst`. The original has no such locals. Its line table puts the second call at a line inside the `then` block (2328), and an identical `if(ResolveProbability(0.5f))` starts the `else` block (2341, no call left there). SimplifyCFG hoists identical leading calls out of both successors. The source is `else if (RP) { if (RP) ...; } else { if (RP) ...; }`.
- **An inlined function inside its own inlined copy means a call to itself.** In ProcessPlayerVehicleEngine, GetVolForPlayerEngineSound (SoundType 5) contains an inlined GetVolForPlayerEngineSound (SoundType 2) at line 4730. The engine-off case is `return GetVolForPlayerEngineSound(vp, AE_SOUND_CAR_ID);`. Inlined and tail-merged, it compiles to the shared-case code the draft had.
- **The column of an assignment inside a condition.** For `if((pSettings->TrackIDs[*pTrackIndex] = ChooseIdentIndex(Station)) == -1)`, the line table has the `=` at column 42 and the call at 44. That put the draft's `TrackID` temporary back into the test.
- **An inlined parameter with no location, where ours is `const=N`, means the original passed the variable.** The calls inside `if (Station == RS_MP3)` and `if (Station == RS_POLICE_BAND)` pass `Station`, not the literal: GVN doesn't rewrite the dbg.value. Only some call sites did this. Test each one alone, as some changes cost bytes.
- **A function-start `DW_OP_constu` range on a float local means it was initialised at its declaration.** Examples: UpdateRadioVolumes' `fRadioVolume = -4.0f` and ChooseDJBanterIndex's `DJBanterIndex = -1`. One local (`fRadioVolume`) living in two registers across the ambience and bass adjustments means one variable where the draft had two.
- **An unused local that shares an earlier read's register** (StartRadio's `CurrentTimeMs`) was a variable the condition read: `CurrentTimeMs = CTimer::GetTimeInMilliseconds(); if (... && CurrentTimeMs <= ...)`.

**Left (hints):**
- the `order:` hints in UpdateRadioVolumes and ChooseDJBanterIndexFromList;
- CheckForTrackConcatenation's police-band `QueueUpTracksForStation` copy (passing `m_ActiveSettings.StationID` costs bytes);
- `fBassVolume`'s empty location range;
- AEVehicleAudioEntity's `order:` / `inlined-loclists` hints and ProcessMovingParts' `calls-moved Abs`.
