# Vehicle recording decoding scales

Part of #391, based on clean main 2b3864d6. Named the signed-byte recording divisors in record.h: matrix 127.0f, steering 20.0f, and pedals 100.0f. All identifiers are explicitly ours/unconfirmed. Kept the float literal types and all decoding arithmetic; no field or layout changes.

Windows NDK r15c: 29/29 emitted functions match on each ABI (ARMv7 10,534 bytes; ARM64 8,244 bytes). All allocated sections are byte-identical before/after: four on ARMv7 and five on ARM64. clang-format 21 and whitespace checks pass. Full-library/header CI is pending.
