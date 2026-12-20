# A memset's word and byte stores in the wrong order: one odd-width store

Family: 4.3

**Symptom:** a run of five (or three, six, seven) zeroed bytes is stored as a word and a byte that share one line-table
location, but ours schedules them apart: on armv7 the byte first and the word after every other store of the
block, while the original has word, byte together (arm64: byte, word together, which our memset does give). No order
of the statements and no form of the memset (alignment, length type, address) changes it.

**Try:** the original's IR had one `store i40 0` (an odd-width integer store), not MemCpyOpt's memset. A memset is
split into its stores while the DAG is built, and the byte's address `(p + 4)` defeats `DAGCombiner::isAlias`, so the
other stores of the block get chained after the byte; an `i40` store is one node until legalization splits it (word
first on armv7, byte first on arm64). Test it in the IR (replace the memset with `store i40 0`, codegen only, both
targets) before guessing at source. In this LLVM only SROA makes such a store: a memcpy of 5 bytes out of a promotable
8-byte temporary gives it (`CAEPedlessSpeechAudioEntity::Initialise`, FAKEMATCH #530; journal
`2026-11-05-0243-arm64-audio-w11.md`).
