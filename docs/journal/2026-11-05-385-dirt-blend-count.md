# Dirt-texture blend count

Part of #385, clean main 02378a57. Used existing NUM_DIRT_TEXTURES for the repeated 16 divisors and complementary level terms in InitialiseDirtTexture. Kept integer arithmetic and channel expressions exactly equivalent. No header changes or new identifiers; the existing constant is already marked ours/unconfirmed.

Windows NDK r15c: 15/15 emitted functions match on each ABI (ARMv7 1,088 bytes; ARM64 1,140 bytes). All allocated sections are identical before/after: five ARMv7, four ARM64. Formatting and whitespace checks pass. Full-library CI is pending.
