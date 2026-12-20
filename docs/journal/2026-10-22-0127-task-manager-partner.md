# Code/Task TaskManager and TaskPartner from source

## Done

- `src/Code/Task/TaskManager.cpp`: all 22 functions match.
- `src/Code/Task/TaskPartner.cpp`: 102 of 103 functions match; `CTaskComplexBeInCouple::ControlSubTask` (same size)
  is in `config/nonmatching.csv`. With TaskManager this finishes chunk #178.
- Headers: `TaskPartner.h` (every class, with the inline `Clone`/`GetTaskType`/`Serialize` bodies), a partial
  `TaskGangs.h`, the `CTaskComplexSeekEntity` template's inline constructor, destructor and setters and
  `CEntitySeekPosCalculatorXYOffset`'s inline members in `TaskSeekEntity.h`, `CTaskSimpleGoTo::SetTarget` and
  `CTaskComplexWanderStandard`'s constructor inline in `TaskGoTo.h`, `CAnimBlendAssociation::GetSpeed`.
- `tools/split.py`: a string section at an odd address is mergeable even after zeros (they're another section's,
  not padding), so `savegame_overlay.o`'s strings merge again and TaskPartner's `"Chat"` merges into them.
- Two FAKEMATCH cleanup issues: #432 (`CAnimBlock::m_loaded` read as `uint8`), #433 (`(uint8)m_state`).

## Learned

- Writing a long function from `tools/locals.py`'s list as it stands (named constants, `bool`s, a position local)
  matched `CTaskComplexWalkAlongsidePed::ControlSubTask` after many local reorderings had failed
  (`docs/symptoms/long-function-follow-dwarf-locals.md`).
- `cmp r0, #0; beq` where ours has `cbz` came from a debug value between the compare and the branch: the original's
  inline started after a test of its own (`docs/symptoms/debug-value-blocks-cbz.md`).
- LLVM lays functions out by first reference, so `TaskManager.cpp`'s order (helpers right after their first users)
  came from the source order alone.
- The seek-entity template's instantiation is kept in an earlier object, so its inline members in our header only
  give discarded COMDAT copies; its destructor must be inline too, or ours references a `D1` the original never had.
- `CTaskSimpleChat`'s constructor is defined in `TaskPartner.cpp` like `CTaskSimpleLookAbout`'s in
  `taskallocator.cpp`: in `TaskAnims.h` it reorders `TaskAnims.cpp`'s weak copies.

## Next

- Other unclaimed chunks: #181, #171, #158, #156.
