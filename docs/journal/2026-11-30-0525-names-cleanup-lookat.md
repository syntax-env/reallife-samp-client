# 2026-11-30: #2815 cleanup: the look-at arguments in IKChain.h

**Done** (the cross-directory part of #2815):

- `Ragdoll/IKChain.h`, the header that declares `IKChainManager_c::LookAt`, now has `IK_LOOK_AT_FOREVER`
  (9999999, defined in both TaskAttack.cpp and TaskPlayer.cpp; TaskGangs.cpp's two stares passed it bare) and the
  speed, blend time and priority most look-ats pass, `IK_LOOK_AT_SPEED` (0.25f), `IK_LOOK_AT_BLEND_TIME` (500)
  and `IK_LOOK_AT_PRIORITY` (3).
- Events.h's `EVENT_LOOKAT_SPEED`/`BLEND_TIME`/`PRIORITY` (the same triple, #2831) are gone: Events.cpp's and
  EventHandler.cpp's 33 calls use IKChain.h's names, as do the 33 calls in Camera, PedGroup, PedIntelligence,
  Vehicle and ten Task units that passed `0.25f, 500, 3`.
- Left as numbers: the calls with another triple (TaskAttack's `0.25f, 250, 3`, TaskBasic's `0.25f, 750, 3`,
  TaskCar's `0.5f, 350, 3`, TaskGangs' `0.15f, 500, 3`, the scripts' and conversations' priorities 6 and 8).

**Learned:** EventHandler.o's one "only in ours" in `tools/cuenums.py` predates this (a `const float fRangeSqr`
the original has without a constant value, `ComputeDeadPedResponse`); macros can't add or remove DWARF.

**Checks:** `make` and `make ARCH=arm64` identical; `tools/cuenums.py --brief` over the changed objects shows no
new "only in ours"; `tools/format.sh --check` clean.
