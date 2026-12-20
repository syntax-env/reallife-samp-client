# AEPedSpeechAudioEntity to src/; Stats' ConstructStatLine still out

## Done

- **#36:** `Code/Audio/AEPedSpeechAudioEntity.cpp` builds from `src/`. `RequestPedConversation` matches (through
  FAKEMATCH #891), and `DisablePedSpeech`/`DisablePedSpeechForScriptSpeech` follow; `AddSayEvent` (same size) is in
  `config/nonmatching.csv`. The chunk has other Audio units left, so `Part of #36`.
- **#133:** no change; `ConstructStatLine` analysed (below), nothing landed.

## Learned

- **A `ret` with a mid-function line** (890:34 in `RequestPedConversation`, where several `return`s would give the
  closing brace) comes from SimplifyCFG folding a conditional branch with a return on both sides into a new `ret` at
  the branch's location. That early `ret` is the first return block, the others merge into it, and the reservation's
  failure branches go to it (`docs/symptoms/ret-with-a-mid-function-line-is-a-folded-dead-condition.md`). Moving our
  return block before the inlined reservation code in the IR matched exactly. The DWARF's location-less `CVector
  RelativePosition` matters: declared and unused, its lifetime cleanup stops the fold; a dead store to it on one side
  of the dead condition brings it back. The condition itself can't be recovered (all dead code).
- **`AddSayEvent`'s early return block** is a block-placement tie: the GameState test's edge into the shared
  `return -1` block loses to the 357/UnderWaterness edge, whose frequency (0.25 × 0.75 × 2/3 of the GameState block's)
  equals `hasBetterLayoutPredecessor`'s threshold exactly. A `!prof` nudge on the 45 test places it as the original
  does, but the rest of the function then differs (the pain/interrupt test evaluates `IsGlobalContextPain` before the
  358 compare, and registers differ). The line table supports two plain `if`s with `&&` for the 45 and 357 tests
  (`226:49`, `231:26`/`231:61` are the `&&` columns) and no `CurrentContext` local (the DWARF has none): both adopted,
  code unchanged. Writing `0.5` as a double keeps the UnderWaterness test apart but turns the 45/357 tests into a
  switch (wrong order, one line for both), so no.
- **`ConstructStatLine` (#133):** `Index` lives in a spill slot (`DW_OP_breg13 SP+80` in its location list; the same
  slot holds the return value), not an address-taken variable: a register allocation choice. The original keeps -99 in
  r8 from the entry (`movw r8, #0xff9d` before the category switch) and `co` in r9; with `Index` spilled, each
  `Index += 2` predecessor stores its own register, so they can't be tail-merged, which is the "tail duplication".
  Declaring `Index` uninitialised and assigning it before the loop or before `co` changed nothing.

## Next

- #891: find what the original's dead block tested; AddSayEvent's placement tie (some upstream probability differs).
- #133: the regalloc difference needs a source change that lowers `Index`'s spill weight or raises -99's.
