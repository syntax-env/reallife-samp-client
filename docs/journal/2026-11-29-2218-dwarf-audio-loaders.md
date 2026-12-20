# 2026-11-29: DWARF pass over four audio units

**Done.** Scopes in `AEExplosionAudioEntity.cpp`, `AEMP3Decoder.cpp`, `AEMP3BankLoader.cpp` and
`AEMP3TrackLoader.cpp` made the original's, bytes unchanged: `fOldEmittedVolume` declared at function scope in
`UpdateParameters`, an early return in `CAEMP3Decoder::SetCursor` (its locals are at function scope, three lines
after the test), `CAEMP3BankLoader::Initialise`'s body inside `if (CAEBankLoader::Initialise()) { ... }` (the
original's block covers it all), and a brace block in `CAEMP3TrackLoader::GetDataStream` from the header read to
the beat copy (the line table's columns put `header = new tTrackHeader` one tab deeper than the stream code before
it).

**Next.** `CAEMP3BankLoader::LoadRequest` (`newTask` in a block that starts on its own declaration line) and
`LoadTrackLookupTable` (the original has no loop counter) are left.
