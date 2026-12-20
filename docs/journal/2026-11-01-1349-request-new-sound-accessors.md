# #40 closes: RequestNewSound reads the sound IDs through accessors

## Done
- `CAESoundManager::RequestNewSound` matches and `AESoundManager.cpp` builds from `src/` (52/52), the last unit of
  chunk #40. The 2026-11-01-0353 entry had the shape (found branch ending in `break;`, then `if (i < 300) return
  &m_VirtuallyPlayingSoundList[i]; return NULL;`, which gives the original's two `ret`s with the found one on the
  `if`, 1535:6) but 200 bytes from a pointer induction variable. The missing piece was in the found branch:
  `RequestVirtualChannelSoundInfo(i, m_VirtuallyPlayingSoundList[i].GetSoundID(), ...GetBankSlotID())`.

## Learned
- The pointer IV came from the loop index's `sext` staying in the loop header until LoopRotate (which makes it an
  `i32` phi; LSR then builds a pointer from it). InstCombine sinks an instruction only while it has one use. With
  the post-loop `return &list[i]` sharing that `sext` (EarlyCSE), the module-level InstCombine can't sink it; after
  the module-level SimplifyCFG builds the found `ret` and the function-level EarlyCSE merges the post-loop GEP with
  the body's, the function-level InstCombine could, except that the module-level one had already folded
  `list[i].m_SoundID`'s GEP onto the `sext` (a second use). Through `GetSoundID()` that GEP is created only by
  inlining and folded after the sink. IR surgery first: the post-loop index as `trunc(sext i16 to i64)` (which
  EarlyCSE doesn't merge with the header's `sext`) gave the right loop but lost the two-`ret` layout (two
  instructions in the `then` block are too many for SpeculativelyExecuteBB), which ruled out the module-level sink.
- The accessors are consistent with everything the original shows: `tools/dwcmp.py` finds no difference (their loads
  merge with others, so no inlined-subroutine DIE is left, in ours or the original) and the line table has the same
  rows; `Service` and the sibling functions use `GetSoundID`/`GetBankSlotID` on the same list. Symptom file:
  `docs/symptoms/member-gep-merged-onto-loop-index-blocks-its-sink.md`.

## Next
- Nothing left in chunk #40.
