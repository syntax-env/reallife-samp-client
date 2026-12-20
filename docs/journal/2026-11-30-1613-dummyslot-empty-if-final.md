# 2026-11-30: the player functions' empty m_DummySlot test kept as final (#731)

**Decided (maintainer):** `CAEVehicleAudioEntity::ProcessPlayerVehicleEngine` and `ProcessPlayerBicycle` keep their
empty `if (m_DummySlot == -1) { }` before `IsSoundBankLoaded`, and the FAKEMATCH tags go. Something must read the slot
there (the original loads it before the bank, and clang evaluates ARM call arguments left to right), and about ten
spellings give the same code on both targets. This one is the test the five dummy functions' slot request opens with,
so a player copy with the request's body removed would leave it. That reading is unconfirmed, and the comments say so.

**Learned:** the PC executable's two functions (`0x500040`, `0x4fbb10`) start straight with the call; MSVC 7 drops an
empty test, so it can't decide.
