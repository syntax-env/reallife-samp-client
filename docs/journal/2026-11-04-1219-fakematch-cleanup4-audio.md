# 2026-11-04: FAKEMATCH cleanup round 4, audio (#442, #530)

## Done

- **#442 `CAEScriptAudioEntity()`: solved.** The constructor's stores in the order `time, mesh gate, volume,
  one-shot flag, frequency, crane, m_bInACrane, envelope` match armv7 and arm64 (`_GLOBAL__sub_I_AudioEngine.cpp`),
  and keep the line table's order of the five stores it shows (65:61 time, 65:88 mesh gate, 66:38 one-shot flag,
  67:35 frequency, 67:50 crane). The round-3 claim that all 40320 IR orders miss armv7 was wrong: 14 of the 336 orders
  that keep those five in order match armv7 (IR surgery on `tools/irfunc.py`'s cut, 2 s per 72 orders), 8 of them
  arm64 too (sources compiled for both). All have `m_bInACrane` after the crane; with the two flags together nothing
  matches. Where the volume, envelope and `m_bInACrane` sit is undecidable from either binary.
- **#530 pedless `Initialise`: not solved.** See the issue's `Released.` comment: the DAG needs the bools as two
  chained stores, word then byte; a memset (any alignment, volatile), an `i40` store, five byte stores, and every
  order of the two memsets and the three tail stores miss armv7.

## Learned

- The DAG scheduler emits a run of unchained stores in the reverse of its final TokenFactor; ARM's pre-RA load/store
  optimizer then moves runs of consecutive stores to their last member and pairs two into an `strd` only when they're
  close (`docs/symptoms/store-split-across-lines-and-prera-strd-pairing.md`).
- A memset's lowered stores hang off one chain behind a TokenFactor, so `findBetterNeighborChains` (which walks
  single store-to-store chains) stops there; two IR stores chain and get rechained with the stores after them.
- arm64 objects need relocated words masked before comparing with the original (`adrp`, `add :lo12:`, `b`/`bl`).

## Next

- #530: find what gives armv7 two chained stores (word, then byte, both at 3089:19 or the byte without a location)
  where arm64 has a memset. MemCpyOpt's only target-dependent choice is for 3-store ranges (largest legal integer 4
  against 8 bytes).
