# 2026-11-30: the pedless Initialise clears m_bFemale twice (#530)

**Done:** `CAEPedlessSpeechAudioEntity::Initialise`'s FAKEMATCH (a 5-byte `memcpy` from a `UInt64` temporary, then
`m_bFemale` before `m_PedType`) is gone. The source is now plain statements: the five flags `= false`,
`m_bFemale = false;`, `m_PedType = 4;`, `m_bFemale = false;` again, then `b_Initialised = true;`. The pain loop is
braced. Both builds are identical, `cuenums --brief` is 0/0/0, `dwcmp -a --loclists --inlined --scopes --types
--frame` reports `Initialise` OK on both targets, and the line rows come out in the original's order with its spacing
(flags +0, m_PedType +7, m_bFemale +9, b_Initialised +11; the braced loop's body 3 lines above the flags).

**Learned:**
- The first, dead `m_bFemale` store is what was missing. It makes the flags one `store i40` and puts `m_bFemale`'s
  surviving store before `m_PedType`'s, the two effects no natural source had given in this compiler. It sits on the
  original's free line 3094, and as a dead store it leaves no row.
- Found by comparing with the sibling `CAEPedSpeechAudioEntity::Initialise`. It has the same layout, and clears
  `m_bFemale` with the flags (one 7-byte clear on line 1456).
- `m_bFemale` cleared once before the flags (the ped version's order) also matches both builds' bytes. But the merged
  store then takes `m_bFemale`'s line where the original has the first flag's (3089:19), so that variant is out.
- The PC executable (`0x4e4e10`) stores `m_bFemale` once, after the flags and before `m_PedType`. That is what MSVC 7
  gives from this text by dropping the redundant second store, where the natural order would put `m_PedType` first.
