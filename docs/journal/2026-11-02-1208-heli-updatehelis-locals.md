# 2026-11-02: Heli.cpp UpdateHelis, FAKEMATCH #966 (empty loop)

## Done

- `CHeli::UpdateHelis`: the DWARF's location lists and local order now agree with the original (`tools/dwcmp.py
  --loclists --scopes --inlined --types --frame` reports nothing): the last loop counts down `Allowed`, a copy of
  `ReqNumHelis` after the zeroing tests, and `NumRandomHelis = 0` / `bWeHaveAPoliceHeli = false` are initialisers at
  their declarations. Bytes unchanged (`make` identical).
- The empty loop's FAKEMATCH (#966) stays; its comment and the issue have what's new.

## Learned

- The original's `Allowed` lives in r9 from the select of the three zeroing tests to the end of the function, and
  `ReqNumHelis`'s last location is the hoisted constant 0: a copy with no code takes the select's DBG_VALUE
  (`docs/symptoms/location-list-names-a-copy-of-a-local.md`). Where the copy stood is unconfirmed.
- The empty loop must be inside `if (NumRandomHelis < ReqNumHelis)` after the slot tests: in an `else` (both slots
  full) or after the timer test it gives 1080 bytes, right after that `if` 1040 bytes that differ. No local's location
  list has an entry starting in that block, so whatever loop was there touched none of the function's named locals.
  The line table has no rows between 1183 (the slot test's closing brace) and 1194 (the removal loop's `for`).

## Next

- #966: the loop's body is still unknown (a compiled-out debug check over the two slots is the likeliest); keep the
  FAKEMATCH unless the maintainer accepts the LoopDeletion mechanism as evidence.
