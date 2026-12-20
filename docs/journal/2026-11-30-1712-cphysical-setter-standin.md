# 2026-11-30: CPhysical's no-code statement as SetUsesCollisionRecords(false) (#2009)

**Done:** `CPhysical::CPhysical`'s FAKEMATCH (the `bUsesCollisionRecords` flag moved up between the collision-record loop
and the damage fields) is gone. The flag is back in its declared slot in the flag group, and the original's empty
lines 126-129 hold `SetUsesCollisionRecords(false);`, `Physical.h`'s setter (from the DWARF). Both builds are
identical, and `dwcmp -a --loclists --inlined --scopes --types --frame` reports the constructor OK on both targets.
`cuenums --brief` gives the same two libc++ type-trait constants as main.

**Decided (maintainer):** the statement there can't be identified, so any fitting one will do; the setter was picked.
The comment marks it unconfirmed.

**Learned:** with the flag back in the group and nothing at 126-129, armv7 matches and arm64 misses. 35 of 62
candidates put there match both: any of the 32 flag assignments duplicated (merged into the flag word's single final
store), `SetUsesCollisionRecords(false)`, and the non-zero dead stores `m_fPrevDistFromCam = 100.0f` and
`m_lightingFromCollision = 1.0f`. A plain zero store doesn't end MemCpyOpt's run, so it doesn't help.
