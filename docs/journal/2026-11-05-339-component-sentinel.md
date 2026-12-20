# Damage component sentinel

Part of #339, clean base e6292f30. Named the GetComponentGroup output sentinel 254 as DAMAGE_COMPONENT_NONE in its owning header. The name is ours/unconfirmed, explicitly marked; the function initializes this value and returns false without overwriting it for unrecognized components. Other successful branches replace it with a component number. No layout or type changes.

Windows NDK r15c: 25/25 emitted functions match on ARMv7 (1454 bytes) and ARM64 (2140 bytes). All six allocated sections in each object are byte-identical before/after. clang-format 21 and whitespace checks pass. Full-library and header regression verification pending CI. Other vehicle naming remains outside this bounded pass.
