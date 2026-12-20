# Weapon skill stat indices and crosshair modes

Part of #343, clean main fc278841. Defined STAT_PISTOL_SKILL=69 and STAT_MICRO_UZI_SKILL=75 in Stats.h, inferred directly from GetSkillStatIndex's existing weapon enum arithmetic and documented sharing for TEC9. Names ours/unconfirmed, explicitly marked, not claimed as DWARF names. WeaponInfo includes the owning header and uses them. Named WeaponEffects' standard0 and flight-lock-on1 paths in its owning class, also ours/unconfirmed. Field types and layout unchanged.

Original Windows NDK r15c:combined22/22 emitted functions match both ABIs (4864 ARMv7 bytes;4508 ARM64 bytes). WeaponInfo all9 allocated sections per target identical before/after; WeaponEffects all8 allocated sections per target identical. Formatting21 and whitespace checks pass. Full-library/header CI pending.
