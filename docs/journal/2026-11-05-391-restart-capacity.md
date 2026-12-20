# Restart point table capacity

Part of #391, clean main b45e0440; independent of the record capacity PR. Named CRestart's ten-entry hospital/police point, heading and condition tables MAX_RESTART_POINTS, defined in the owning class and marked ours/unconfirmed. Applied to all six array declarations/definitions and two initialization bounds. No type, value or layout changes.

Windows NDK r15c: 9/9 emitted functions match both ABIs (ARMv7 1776 bytes; ARM64 1620 bytes). All four allocated sections per object are byte-identical before/after. clang-format21 and whitespace checks pass. Full-library/header regression verification pending CI. Other #391 literals remain outside this bounded pass.
