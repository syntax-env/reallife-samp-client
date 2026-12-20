# 2026-11-29: DWARF: TaskSecondary and TaskBasic as the original's

**Done:** `TaskSecondary.cpp`/`.h` and `TaskBasic.cpp`/`.h` declare more of the original's locals and blocks.
`dwcmp --types --scopes --loclists`: TaskSecondary 25 -> 8, TaskBasic 24 -> 19. No byte changed on either build.

- TaskSecondary: the anim block index is a `blockIndex` local wherever the original has one: in a block in
  `CTaskSimpleHoldEntity`'s constructors, in the `if` in its destructor, and in `CTaskComplexGoPickUpEntity`'s
  destructor. The constructors' block has no condition around it, so the source opens it with bare braces. Also:
  local names (`pDuckTask`, `p`, `requestId` as `int32`), `ControlDuckMove`'s early return with
  `maxAccel`/`diff`, and the `GetIsTypePed` chain in `CTaskComplexGoPickUpEntity::Serialize`.
- TaskBasic: the `Serialize` bodies of `CTaskSimpleDead`, `CTaskComplexBeInGroup` and `CTaskSimpleTriggerLookAt`
  return early on a wrong type (TriggerLookAt's `slot = -1` first, then an `if`). `CTaskSequences::Save`/`Load`
  declare `i` in the `for`, and `ComputeFireDamage`'s locals are in the `if`'s block.

**Left:** location lists, `CTaskComplexGoPickUpEntity::CreateNextSubTask` (its inlined `CTaskSimpleHoldEntity`
constructor and `pNextSubTask` restructuring), `CreateFirstSubTask`'s block, and `CTaskSimpleFacial::ProcessPed`'s
`pTalkAnim`. The `CTaskSimpleHitFrom*`/`CTaskSimpleHitByGunFrom*` `Serialize` copies in TaskBasic's list are COMDAT
copies whose original inlines `AddDataFence` and `ClassSerializeError`: they are not this unit's code.
