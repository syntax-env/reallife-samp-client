# 2026-11-02: logic fixes from dwcmp --inlined (CPedGroups::Process's sentinel, the model infos' GetFlag)

**Done**

- `CPedGroups::Process` (`src/Code/Peds/PedGroup.cpp`): the `iDecisionMakerType` sentinel was a guess (-2). The DWARF
  gives 20: `iDecisionMakerType`'s location list has `DW_OP_consts +20` over the threaded path, and the inlined
  `CPedGroupIntelligence::SetGroupDecisionMakerType`'s `iDecisionMaker` is `const 20` (`dwcmp.py --inlined
  --loclists`, from PR #1295; `tools/locals.py`). 20 is `MAX_NUM_DECISION_MAKER_TYPES`, from an anonymous enum
  nested in `CDecisionMakerTypes` (`PedIntelligence.h:1107` in the original), which also names the 9
  (`DECISION_MAKER_GROUP_RANDOM_PASSIVE`); a second one (`:1135`) has `DEFAULT_DECISION_MAKER = -1` and
  `PLAYER_DECISION_MAKER = -2`. Both enums are now in `src/Code/Peds/PedIntelligence.h`, and the function uses the
  names for all three values (the -1 as `DEFAULT_DECISION_MAKER` is by value and domain, unconfirmed: the DWARF
  doesn't record which enumerator a constant came from).
- `CVehicleModelInfo::GetFlag` and `CPedModelInfo::GetFlag` take a bit index, not a mask. Each has one inlined copy
  in the binary (`CStreaming::PossiblyStreamCarOutAfterCreation`, streaming.cpp:6453, and
  `ProcessCommands2200To2299`, script12.cpp:515); both record the parameter (`int32 flag`, `uint32 type`) as
  `const 0`, and both test bit 0 (`lsls r0, r0, #0x1f`). Ours were `(m_flags & flag) != 0` called with 1. The bodies
  are now `(m_flags & (1 << flag)) != 0` and the two callers pass 0. `dwcmp.py --inlined` showed `original const=0,
  ours const=1` for both before, nothing after.
- `make` stays identical; `tools/dwarf2h.py --check-src src` passes (558/558).

**Learned**

- A constant the compiler folds or threads away (a sentinel compared and never stored, a helper's argument that
  becomes an immediate) leaves no trace in the bytes but stays in the DWARF as a location-list constant or an
  inlined parameter's `DW_AT_const_value`. `dwcmp.py --inlined` finds them; a mask passed where the original passes
  a bit index (or the reverse) shows up the same way.

**Next**

- Run `dwcmp.py --inlined` over the other units in `src/` for the same class of logic error, once PR #1295 merges.
