# #41 closes (AddAudioEvent's right-hand thunder frequency); #40's RequestNewSound traced

## Done
- `CAEWeatherAudioEntity::AddAudioEvent` matches and `AEWeatherAudioEntity.cpp` builds from `src/`, the last unit of
  chunk #41. The draft's "register allocation only" difference was a logic slip: the line table has one multiply for
  the second and fourth `Initialise` frequency (655:55, 669:68) and two for the first and third (649:55 and 650:55,
  663:68 and 664:55), so the right-hand sounds play at `gfThunderFrequencyVariations[i] * 0.4f`, without the left
  ones' `* 0.8909f` (two semitones down).
- `CAESoundManager::RequestNewSound` (#40): traced with the debug compiler, not matched (see Learned).

## Learned
- AddAudioEvent's regalloc trace (`-debug-only=regalloc`): the `1` for SetAudioEvent and the `-100.0f` volume were
  local ranges of equal size and weight, and the lower vreg number (`-100.0f`, defined first) took `r8`. The extra
  multiplies changed those ranges; once they were gone the allocation followed. Symptom file:
  `docs/symptoms/register-near-miss-from-a-missing-operation.md`.
- The original's AddAudioEvent statements are at depth 1 (`Initialise` at column 13 after one tab), so its checks are
  early returns, not nested ifs; that form compiles to the same code here (the draft keeps its nested ifs).
- RequestNewSound's `1535:6` is a depth-1 `if (` after the loop: the sibling functions (`AreSoundsPlayingInBankSlot`
  1607:6, `AreSoundsOfThisEventPlayingForThisEntity` 1658:6) end the same way, with ~20 lines before the brace. A
  draft with the found branch ending in `break;` and `if (i < 300) return &m_VirtuallyPlayingSoundList[i]; return
  NULL;` after the loop gives the original's two-return layout exactly: the found `mov r0, r8` on the post-loop `if`
  (the module-level SimplifyCFG threads the loop's own compare, and `SimplifyCondBranchToTwoReturns` builds a
  `select` + `ret` with the branch's DebugLoc, since `Builder.SetInsertPoint(BI)` copies it), the not-found
  `movs r0, #0` on the closing brace, the epilogue tail-merged at line 0. But it's 200 bytes: the post-loop
  `&m_VirtuallyPlayingSoundList[i]` reuses the loop condition's `sext` (EarlyCSE), so the module-level InstCombine
  can't sink that `sext` into the loop body (it needs a single use), LoopRotate turns it into an `i32` phi and LSR
  makes a pointer induction variable. Indexing the post-loop return with `(UInt16)i` keeps the loop identical (only
  the return differs), which confirms it. 45 loop-condition/post-loop-condition/if-else combinations, `do`/`while`
  forms and cleanup scopes (unused locals in the for body or the if) don't help.

## Next
- RequestNewSound: a post-loop form whose return doesn't index with the loop's `sext(i)` before the first
  InstCombine (the original's loop has `sxth` at 1509:12, the loop condition's `i`, inside the body, so it did sink).
