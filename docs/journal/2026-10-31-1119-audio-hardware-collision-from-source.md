# 2026-10-31: AEAudioHardwarePC and AECollisionAudioEntity from source (chunk #34 closed)

**Done:** the last two units of chunk #34 build from `src/`: `AECollisionAudioEntity.cpp` (19/19; ReportCollision was
the one left) and `AEAudioHardwarePC.cpp` (58/58; RescaleChannelVolumes, GetBeatInfo and, with them,
ResumeAllSounds' tail call). Their HEADER-TEMP declarations went to the headers: `AEMP3BankLoader.h` (now on main)
replaces the stand-in class, `CAEAudioChannel::SetFlags` and `CAESmoothFadeThread::SetSmoothFadeLimit` have in-class
bodies, the OpenAL constants and prototypes are in `AL/al.h` and `AL/alc.h`, and the `SurfaceInfos_c` asm labels
became member calls (`SurfaceTable.h` already declared them).

**Learned:**

- **ReportCollision's registers came from the inlined `GetCollisionSoundStatus`.** The DWARF declares its
  `SoundStatus` on line 1069 and `CollisionIndex` on 1070; the draft had them the other way round, which swapped the
  phi order of the inlined search loop and with it the caller's SurfaceB register (r2 against r3) across the whole
  function. Found by permuting phis in the `-S -emit-llvm` output (`docs/symptoms/inlined-callee-declaration-order-sets-caller-registers.md`).
- The rest of ReportCollision's shape is from the line table and the DWARF: `pOtherEntity &&
  pOtherEntity->GetIsTypeBuilding() && pvNormal && ...` (the `&&` columns 30 and 67 fit `(pOtherEntity != NULL)` and
  `pOtherEntity->GetIsTypeBuilding()`; with the building test second, Reassociate no longer puts the hoisted pvNormal
  test first, and the two null tests come out in the original's order); the model tests are a flat `else if(` chain
  (156:11, 179:11, 207:11, GVN makes the switch); `(i == 0) && (GetFrictionEffect(SurfaceB) != 1)` (123:17/36,
  128:22/41/59); no `SoundStatus` local in ReportCollision (the two `GetCollisionSoundStatus` calls, in the
  `bForceLooping` branch's `if(` and the `switch(`, are hoisted into one, so the DWARF lists one inlined copy at 225).
- **RescaleChannelVolumes wants if/else statements, not ternaries.** The original's selects of 16383/the compressed
  factor and of the stream/non-stream fader have the other polarity than `x *= (flags & 2) ? a : b;` gives; `if
  (flags & 2) x *= a; else x *= b;` (1146:6, 1152:6 with the `& 0x10` at 1152:49, 1165:6 are `\t\tif(` lines) gives
  the original's. Same in the second loop: `if (flags & 4) x = MIN(x, 0.0f); else { if (flags & 1) x -=
  fLoudestFrontend; else x -= fLoudest; }` (1073:6, MIN at 1075:45, the subtraction on line 0). Then the compressed
  factor's clamp is `if (f > 16383.0f) f = 16383.0f;` (1140:5 and the constant at the `>`, 1140:38): with
  `CMaths::Min` instcombine pulls the min into the loop's select, the original hoists it (`vmin` before the loop). The
  second loudness ducking is `MAX(...)` (1064:23, one column); the first is `CMaths::Max` (inlined at 1047).
  128 variants were scored with a script (`docs/symptoms/flag-select-polarity-from-if-else-statements.md`).
- **GetBeatInfo's unrolled backward copies want a guard, not a loop condition.** `for (BeatIndex2 = 1; BeatIndex2 <=
  10; BeatIndex2++) if ((BeatIndex - BeatIndex2) >= 0) {...}` (1393:8/19 and 1428:9/20: `\t\t\tif( (BeatIndex -`)
  pairs each `cmp` with the original's `blt`/`beq` alternation; `&& BeatIndex - BeatIndex2 >= 0` in the `for` shifts
  it by one iteration (`docs/symptoms/unrolled-loop-guard-instead-of-loop-condition.md`).
- **`AudioSetHRTF` and `PauseOpenSLES` have C linkage** (`T AudioSetHRTF` in `.dynsym`): the draft declared them
  as C++ and still counted 58/58 with funcdiff, which ignores call targets; only the relink showed the extra mangled
  symbols (`docs/symptoms/c-linkage-only-the-relink-catches.md`).

**Next:** chunk #37's AERadioTrackManager (`wip/`), same session.
