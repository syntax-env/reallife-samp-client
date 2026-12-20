# MP3 track metadata capacities

Part of #297, clean main 02378a57. Named the track metadata's 1000 beats, eight streams and nine-byte pack basename, plus the 64-byte track filename buffer, in AEMP3TrackLoader.h. All identifiers explicitly ours/unconfirmed. Header/local beat arrays and loops share the capacity; snprintf uses the actual filename buffer size. Values, types and layouts unchanged.

Track loader and decoder compiled with Windows NDK r15c: combined 24/24 functions match both ABIs (ARMv7 2,500 bytes; ARM64 3,576 bytes). All allocated sections are byte-identical before/after in both units on both targets. Formatting and whitespace checks pass. Full-library/header CI is pending.
