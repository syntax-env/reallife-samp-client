# Code/Animation: AnimManager in wip (#119)

## Done

- `wip/Code/Animation/AnimManager.cpp`: 41 of 43 functions match. Still missing:
  - `LoadAnimFile(RwStream *, ...)` (3.4 KB, both IFP formats) isn't written.
  - `BlendAnimation(RpClump *, AssocGroupId, AnimationId, float)` is 12 bytes short.
  - `BlendAnimation(RpClump *, CAnimBlendHierarchy *, int32, float)` is the same size but its registers differ.
  - The file's first comment has the details.
- Headers:
  - `AnimManager.h`: completed from the reference (`CIFF*` key structs, the inline `CAnimBlock` constructor and
    `SetName`).
  - `AnimBlendHierarchy.h` gets the inline setters, `IsUncompressed` and `Get/SetLinkPtr`.
  - `AnimBlendAssocGroup.h` gets the inline accessors.
  - `AnimBlendAssociation.h` gets `SetFlags`, `GetAnimGrp`, the static association's `IsFlagSet`/`SetFlag`, and
    descriptive names for flags 0x4, 0x20 and 0x8000.

## Learned

- `CAnimBlendHierarchy::IsUncompressed()` is `!m_bIsCompressed`. `UncompressAnimation` only matched with the
  cached link in a local.
- Both `BlendAnimation`s store 1 into `numAnims` (the original never increments it).
- Three new symptoms or extensions:
  - `docs/symptoms/search-loop-returns-constant-after.md`.
  - `docs/symptoms/strlen-memcpy-for-string-copy.md`.
  - The `&&` order symptom now covers branches too.

## Next

- `LoadAnimFile(RwStream *)`, then the two `BlendAnimation`s, to bring the unit to `src/`.
