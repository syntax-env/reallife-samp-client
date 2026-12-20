# PC forms, wave 23: CPedType::IsFemaleType (#2546-#2550)

## Done

The five issues' items tried in Android's source and decided on Android's binary (`make` and `make ARCH=arm64`
identical; `dwcmp -a --types --inlined --scopes`, `lines.py --cols` and `cuenums.py` before and after, armv7 and
arm64). `CPedType::IsFemaleType(const int32 PedTypeIndex)` was already in `src/Code/Peds/PedType.h` with the
original's declaration (PedType.h:183, `const int32`, parameter `PedTypeIndex`), so no header changed.

- **#2546 `CAEPedSpeechAudioEntity::SetUpConversation`**: adopted the six `if (CPedType::IsFemaleType(...))` /
  `else` stores. Ours now has the original's rows: the select at the condition's first column, the ped's load 23
  columns on (`CPedType::IsFemaleType(`), at both depths.
- **#2547 `CIdleCam::GetLookAtPositionOnTarget`**: adopted `if (CPedType::IsFemaleType(pPed->GetPedType()))`. One
  row at the condition's first column, as the original's 3179:7.
- **#2548 `CTaskComplexSunbathe::CreateNextSubTask`**: adopted `if (CPedType::IsFemaleType(pPed->m_nPedType))`:
  the member load 29 columns after the compare's row, as the original's 2750:34 and :5.
- **#2549 `CAEPedSpeechAudioEntity::GetSexFromModel`**: adopted the `switch` (CIVFEMALE, PROSTITUTE: true;
  default: false) one depth in, inside an `else` after the PED_TYPE_SPECIAL return. The compares' row is at the
  `switch` keyword and the two stores share a line-0 row, as the original's 1901:3 and 0:3.
- **#2550 `CPedToPlayerConversations::Update`**: adopted the helper at all three tests (load 23 columns after the
  compare row, as the original's 1150:10/:33 and the others).

## Learned

- **The arm64 DWARF keeps the inlines that armv7's loses.** On armv7, `IsFemaleType` became selects on the
  caller's lines and its inlined-subroutine entries went away, so `dwcmp` was OK with both forms. The arm64
  original still lists `CPedType::IsFemaleType` inlined calls (SetUpConversation's six at 1034-1120,
  GetLookAtPositionOnTarget's at 3179, which shows in its inlining callers `ProcessSlerp`, `IsTargetValid` and
  `ProcessFOVZoom` too). `dwcmp` on arm64 reported them as `calls-missing` with Android's `||` and reports OK with
  the helper. When an armv7 inline leaves no trace, `dwcmp lib/arm64-v8a/libGTASA.so build/arm64/cc/<obj>` can
  still show the call.

## Decided

- Nothing new: PC's forms adopted where both builds stay identical and the DWARF gets no worse.

## Next

- No written-out `PEDTYPE_PROSTITUTE || PEDTYPE_CIVFEMALE` tests are left in `src/` (the remaining mentions are
  `case` labels and loop bounds). Other header inlines that armv7 folded away may still show as `calls-missing` in
  an arm64 `dwcmp -a` of their units.
