# IPL streaming flag names

Part of #300, clean main24e85cca. IplStore.cpp's seven streaming flag expressions now use existing original STRFLAG_* enum names in Streaming.h instead of replacement STREAMING_* macros. Mapping: KEEP_IN_MEMORY to FORCE_LOAD8, PRIORITY_REQUEST to PRIORITY_LOAD16, GAME_REQUIRED to DONTDELETE2, MISSION_REQUIRED to MISSION_REQUIRED4. No header changes.

Original Windows NDK r15c:33/33 emitted functions match both ABIs (7728 ARMv7 bytes;9608 ARM64 bytes). All allocated sections byte-identical before/after:5 ARMv7,7 ARM64. clang-format21 and whitespace checks pass. Full-library CI pending.
