# ServiceAmbientGunFire matches with an explicit workaround (#1192)

`CAEGlobalWeaponAudioEntity::ServiceAmbientGunFire()` now matches all 2900 bytes, including its literal pool.
The whole unit matches 5/5 functions (3624/3624 bytes), so its last row is removed from `config/nonmatching.csv`.

In states 2 and 4, an empty `else if (pFogHorn) {}` follows the horn-expiry block. The first SimplifyCFG hoists
that pointer load into each switch-case entry and drops its DebugLoc. EarlyCSE removes the redundant load in
the StopSound path; CodeGenPrepare still has the case-entry load. The emitted load is sunk back into the
expiry path, but its literal-pool entry is now created before the time and LastTime entries. This reproduces
the original load's absent source line (0:8) and its pool order.

These two empty branches are tagged FAKEMATCH and tracked in cleanup #1387. They have no runtime effect, but
we have not established the original inactive-path source. The unused full-volume duration and decrement
constants suggest disabled fading logic. A pointer-first conjunction with the full-volume time test and an
empty body also matches; a time-first outer test followed by an empty pointer test does not. Reversing the
expiry condition, duplicating the state store, or moving the state store before StopSound did not match.

Validation used the original Windows NDK r15c compiler under Wine. `funcdiff.py` confirms 5/5. A full relink
using the existing matching source-object graph was first verified unchanged, then the new object was grafted
without any original-function override and relinked. Both files compare identical to the original. SHA-256:
`798751ae5cc0f3b7a65f63b70e23879bc1d4c6c28af914f539fcb47ee553adb7`.

DWARF comparison retains the pre-existing static-constant/type-only differences; no new local, scope, frame,
or location-list differences were introduced. No headers changed. Formatting and `git diff --check` pass.

Before this issue, #1189 was investigated and released without source changes. The restored blendOut variants
change the latch's IR placement and register allocation; two independent isFacial-first incompatibility checks
recover the baseline allocation but not the required negative facial predicate. The original 43 matches remain
intact, and the detailed probe results are recorded on that issue.
