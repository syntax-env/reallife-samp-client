# 2026-11-06: intent read of PedIntelligence.cpp (#1627)

**Done**

- Read all of `src/Code/Peds/PedIntelligence.cpp`. `tools/dwcmp.py -a --loclists --inlined --scopes --types` went from
  129 to 181 clean functions on armv7, 173 to 225 on arm64 (512 to 232 lines of output, 552 to 285), with no new
  kind of difference.
- Shapes the DWARF gives: early return in `ScanForEntitiesInRange` and `Add`; nested tests in `ScanForSexyPedEvents`,
  the `else` chain in `CanJoinLARiot`, `if (bIsPermitted)` in `IsScanPermitted`, `bNoTask` in `ProcessAfterProcCol`,
  an if/else of two `m_timer.Set` in `ScanAcquaintanceTypes`, one exit in `GetTaskFighting`, `GetTaskUseGun` and
  `GetTaskThrow`, the tail of `TestPedStuck` in an `if`.
- Locals: function-scope `i`/`j`/`k`, initial values (`fRadius`, `fLightLevel`), `decisionMaker`/`index`, `p`,
  `nBitFieldRespect`/`pedflag`, `bReturnValue`, `decision`, `const` and `int32` as the DWARF spells them, argument
  order of `DotProduct` and `CMaths::Max`, `FromSubtract`.
- Names: `EVENT_SCRIPT_COMMAND`, `EVENT_NONE`, `DEFAULT_DECISION_MAKER`, `DECISION_MAKER_PED_GROUPMEMBER`,
  `DECISION_MAKER_PED_INDOORS`, `BONETAG_R_HAND`, `PEDMOVE_RUN`, `MAX_NUM_DECISION_MAKER_TYPES`, the gang and
  follow-node ranges. Comments on the less plain functions, two `// original bug:` marks.

**Learned**

- Compare `dwcmp`'s output from objects of the same compiler: `GTASA_CLANG=linux` objects showed location-list
  differences against a `clang.exe` baseline (`fIntersectionLength`, `CDecisionSimple::SetDefault`'s `i`) that
  aren't there with `clang.exe`.
- `ProcessAfterProcCol`'s `&&` at 4767:22 gave `if (!bDidPositioning && !bNoTask)`; JumpThreading turns it into the
  nested shape the draft had, with the same bytes.

**Left**

- `y`'s `=+0` in `ScanForEntitiesInRange` and `ScanForNearbyEntities`, `vol`'s `=40` in `ScanForCollisionEvents`,
  `up_planedist`/`down_planedist`/`fPlaneDist` having no location in the original, `pClosePed`, `pDamageObj`: not
  found.
- `ScanForVehicleThreatEvents`' `vPedPos` and `i`, and `CEffectUserList`'s `b`, are declared only to match the
  DWARF: **unconfirmed** what they did (no code and no location to show it).
- The two FAKEMATCH sites (#1126, #1127) weren't touched, `TestPedStuck`'s `nPlaceOnGround` `=2` neither.
- `AddDecisionMaker`'s 15 stays a number: `DECISION_MAKER_MISSION5` has that value, but nothing shows it was meant.
