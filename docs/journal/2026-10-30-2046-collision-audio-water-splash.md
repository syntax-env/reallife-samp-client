# 2026-10-30: AECollisionAudioEntity 18/19 in wip (#34 closer pass)

**Done**
- `wip/Code/Audio/AECollisionAudioEntity.cpp`: `ReportWaterSplash(CPhysical *, float, Bool8)` matches, so 18 of 19
  functions match (was 17). Four changes, each backed by the DWARF or the line table:
  - The first `return` test is `pPhysical->m_vecMoveSpeed.z > -0.1f && fForcedVolumeOffsetdB == -100.0f &&
    !bForceSplash`. The line table puts the `z` member at column 32, so the z test comes first. Among the orders with
    z first, only this one matches; the other two orders keep `-100.0f` in a register for the whole function (an
    extra `d11` saved).
  - The speed-to-volume line is one macro, `MAX(CMaths::Log10(MIN(speed, 0.6f) / 0.6f) * 20.0f, -18.0f)`: every
    instruction of it is at line 532, column 19. `CMaths::Max` gave `vmax`; the macro gives the original's `vcmpe`
    and `vmovgt`.
  - In the ped and default arms, `fEventVolume += ...` goes after the other three assignments. The line table has the
    volume adds on the arms' last lines (507, 521), and that order lets SimplifyCFG sink the two arms into one tail
    instead of turning the vehicle and default arms into selects.
  - `SetAudioEvent(OsshCategory)` comes before `SetClientVariable(OoshTimeMs)` (inlined `call_line`s 550 and 551),
    although the original's code stores the client variable first.
- `ReportCollision` now has the original's size (980 bytes). The `m_nActiveCollisionSounds != 300` test is written
  first, which gives the original's test order: sound bank, then `fRelVelSqr`, then the count. The line table puts
  both tests at the `if`'s column, so it doesn't decide their order. Left: the two null tests (`pOtherEntity`,
  `pvNormal`) come out the other way round, and with them one register.
- `AEAudioHardwarePC` (55/58) is unchanged.
- Two symptom files: `docs/symptoms/inlined-setter-stores-in-reverse-order.md` and
  `docs/symptoms/statement-two-arms-share-goes-last.md`.

**Learned**
- The DWARF has no `pVehicle` local in `ReportCollision`. The draft's `CVehicle *pVehicle = (CVehicle *)pEntity;` is
  probably a cast in place in the original. Its condition is on lines 119-120: `pOtherEntity`'s test at column 30,
  `pvNormal`'s at 67, the dot product's at 120:67, and the BMX test, evaluated last, at the condition's start, 119:7.
- This file writes `if(` without a space in places (conditions start at tabs+4: 87:5, 92:5, 492:5 and 524:5 are depth-1
  `if`s), so the "tabs+5" rule for condition columns is off by one here.

**Next**
- `ReportCollision`: the null-test order. Write the condition without `pVehicle`, matching the 119/120 columns.
  Once it matches, or if it goes in `config/nonmatching.csv` as one same-size function, the unit can move to `src/`
  (its asm-label `SurfaceInfos_c` declarations go into `Core/SurfaceTable.h` first).
- `AEAudioHardwarePC`: `RescaleChannelVolumes` (888 against 892), `GetBeatInfo` (same size), `ResumeAllSounds`
  (follows `RescaleChannelVolumes`).
