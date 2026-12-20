# arm64: two float registers swapped in a block with no rows of its own were two arms

Family: 4.9

**Symptom:** every instruction aligns, but arm64 gives two short-lived values each other's `s` register (a member load
and a `1.0` feeding an `fcsel` and an `fmadd`), and the original's line table has a single row for the whole block, on
the `if (` test's line, where ours has a row per statement after a plain `if`/`else` that only picks a constant.
The next row is a statement about ten lines further on (the `if`/`else` with its braces, then two statements per arm).

**Try:** the statements after the `if`/`else` written in both arms, with the constant in each:
`if (m_bSingleGear) { Freq = SINGLE + m_CrzCount * INC; Freq += ws / 5.0f * 0.25f; } else { Freq = BASE + ...; ... }`.
SimplifyCFG sinks the two arms into one (a `select` for the constant; the sunk instructions get no line, as in
`arm64-products-without-rows-were-sunk-from-two-arms.md`), and the IR comes out in another order, so the scheduled
block allocates the member load first. `CAEVehicleAudioEntity::GetFreqForPlayerEngineSound`'s `AE_SOUND_PLAYER_CRZ`
case (AEVehicleAudioEntity.cpp 4603-4613, the next row `Freq *= 1.0f + ...` exactly ten lines after the `if`); the
`AE_SOUND_PLAYER_AC` case below it has the same layout. armv7 matches either way.
