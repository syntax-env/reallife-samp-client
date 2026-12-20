# Vehicle recording capacities

Part of #391, clean main b45e0440. Named CVehicleRecording's 16 concurrent playback slots MAX_PLAYBACKS and 475 streaming entries MAX_RECORDINGS in the owning class. Both names are ours/unconfirmed, marked explicitly. Used them for matching header declarations, source definitions, and playback/recording search and initialization bounds. Values, types and layout unchanged; packed state scales and restart logic are untouched.

Windows NDK r15c: 29/29 emitted functions match each ABI (ARMv7 10534 bytes; ARM64 8244 bytes). Before/after allocated sections are byte-identical (4 ARMv7,5 ARM64). clang-format21 and whitespace checks pass. Full library/header regression CI pending.
