# 2026-11-29: #530: the pedless `Initialise` declares `i` at function scope

**Done:** `CAEPedlessSpeechAudioEntity::Initialise` declares `Int16 i;` first in the function and loops with
`for (i = 0; ...)`. The original's DWARF puts `i` (line 3074) at function scope; `dwcmp --scopes` had it in a
block. The `i40` FAKEMATCH for the five flags stays, and #530 stays open.

**Learned:**

- `dwcmp -a --loclists --inlined --types --scopes --frame` now reports `OK` for the function; both builds stay
  identical.
- The flags (0x98..0x9c) are plain `Bool8` members with no `DW_AT_bit_size`, so they weren't bitfields: clang's
  other way to emit a non-power-of-two integer store is ruled out for the `i40`.
- The same unit has the same scope difference (`i` or `PainContext` in a block against the original's function
  scope) in `Service`, `Reset`, `ReservePlayerConversationSpeechSlot`, `GetNextPlayTime` and
  `SetNextPlayTime`; not changed here.

**Next:** those five functions' declarations; the `i40` store's source (#530).
