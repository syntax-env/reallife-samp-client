# 2026-11-04: FAKEMATCH cleanup round 3, audio (#530, #533, #891, #442, #731)

## Done

- **#533 `CAEPedSpeechAudioEntity::GetCurrentCJMood`: solved.** The gang test is now three voice/type pairs,
  `(voice == 26 && type == 3) || (voice == 32 && type == 3) || (voice == 37 && type == 3)`, which matches armv7
  and arm64. Of 18 natural forms (pairs, `(voices) && type`, `type && (voices)`, every voice order), only the pairs
  with 26 first match, on both builds. The first pair's `&&` column is the first compare's column (1292:66 in the
  original), and the other compares are on line 0, so the order of the second and third pairs can't be told apart.
  The 13 columns before that `&&` suggest a named voice constant; the DWARF has no enumerator for it.
- **#530 pedless `Initialise`: not solved, but the source order is settled.** The line table's order (`Int16 i` at
  the top, the five bools, `m_PedType = 4`, `m_bFemale = false`, `b_Initialised = true`) matches arm64 exactly, and
  the FAKEMATCH order doesn't. On armv7, that form's IR gives the original once the 5-byte bool `memset` is replaced
  by `store i32 0` then `store i8 0` at the memset's location. All 2520 orders of the tail instructions with the
  memset miss, and so does memset alignment 8 or 16. On arm64 the memset or byte-then-word stores match, but
  word-then-byte doesn't. What makes the armv7 IR (or DAG) see two stores is open.
- **#442 `CAEScriptAudioEntity()`: not solved, arm64 narrows it.** In the IR of the natural candidate, all 40320 orders of the eight stores miss armv7 (use-list directives left as emitted). Of the 144 orders that keep the DWARF's line
  grouping, the 24 with the time first on line 65 and the crane before the envelope phase on line 67 match arm64's
  `_GLOBAL__sub_I_AudioEngine.cpp`. The FAKEMATCH order misses arm64 by 4 bytes. All 24 give one armv7 output, the
  crane store out of place (as the 2026-10-31 pass found).
- **#731 `DummySlot` local: not solved.** arm64 shows the same wrong load order in `ProcessPlayerVehicleEngine` with
  the natural form, so the difference is in the IR. Swapping the two loads in the IR is the whole difference.
- **#891 `RequestPedConversation`: not solved, undecidable as far as arm64 goes.** The FAKEMATCH form matches arm64, and the plain
  forms miss on both builds: the original had a dead block (lines 889-905) whose branch became the shared `ret`.
  Nothing in either binary says what it held.

## Learned

- arm64 is a cheap oracle for store order: its store merging differs from armv7's, so it rejects orders armv7
  can't (`docs/symptoms/arm64-confirms-natural-store-order.md`). Repeated `&&` pairs on one field turn into one
  compare chain whose first compare keeps the first pair's column
  (`docs/symptoms/repeated-and-pairs-compare-chain-first-pair.md`).
- Argument loads folded into extending loads take the call's row, so a local feeding a call argument leaves no
  line-table trace, only its DWARF variable. At -O2 clang lists every function-scope local in the DWARF. A local
  in a `{}` block disappears when no instruction keeps the block's scope.
- `funcdiff.py` on arm64 objects crashes (`KeyError: '.rel.plt'`) only when the object's static initializer is named
  after another file. Compile scratch copies under the unit's own file name.

## Next

- #530: find what gives armv7 two stores where arm64 has the memset (both builds start from the same source).
- #442: an IR search wider than the constructor's eight stores (the other constructors' stores in the same run).
