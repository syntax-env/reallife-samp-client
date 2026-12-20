# 2026-11-30: the cheat hash keys written as their codes (CheatHash, compile time)

**Done:** `CCheat::m_aCheatHashKeys`' 87 non-zero hex values are now `CheatHash("THUGSARMOURY")` and so on, each
computed at compile time by a `constexpr` bitwise version of `CKeyGen::GetKey` over the code reversed
(`AddToCheatString` keeps the typed keys newest first). The 24 zero slots (cheats with no code) stay `0`. Both
builds are identical, the table is still constant-initialised in `.data`, `CheatHash` leaves no code or DWARF, and
`cuenums` is 0/0/0.

**Learned:**
- Every code comes from the binary itself, so no outside list was needed: `m_aCheatStrings` holds the readable
  phrases, and each of the 87 non-zero hashes is the `GetKey` of one of them, reversed. A wrong string would change
  the data and fail the build check, so each entry is verified.
- `m_aCheatStrings` has one entry with no hash, `"THEGAMBLER"` (its 38th). From there on it is one entry behind the
  hash table: `"LEANANDMEAN"` is string 39 but hash 38, and so on to `"MONSTERMASH"`. The source comment notes it.
