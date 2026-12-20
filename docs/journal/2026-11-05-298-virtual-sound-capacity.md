# Virtual sound capacity

Part of #298, clean main 02378a57. Named the sound manager's 300 virtual-sound capacity MAX_VIRTUAL_SOUNDS in its owning class, explicitly ours/unconfirmed. Applied it to three arrays, service/search bounds and the matching initialization allocation ceiling and loop. No edits to other overlay functions, values, types or layout.

Both affected units compiled with Windows NDK r15c: combined 71/71 functions match each ABI (ARMv7 10,446 bytes; ARM64 11,980 bytes). All allocated sections are identical before/after in both units: AESoundManager 10/7, initialization overlay 4/6. Formatting and whitespace checks pass. Full-library/header CI is pending.
