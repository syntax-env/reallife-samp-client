# Weapon skill-table stride

Part of #343, clean base e6292f30. Named GetWeaponInfo's 11-weapon table stride NUM_WEAPON_TYPES_WITH_SKILL, derived from existing pistol-through-TEC9 enum bounds in WeaponInfo.h. The special table advances twice this count. The new name is ours/unconfirmed, explicitly marked; it is not claimed as an original DWARF identifier. Stat indices and WeaponEffects remain outside this bounded pass.

Windows NDK r15c: all 8 emitted functions match on both ABIs (ARMv7 340 bytes; ARM64 432 bytes). Before/after allocated sections are byte-identical. clang-format 21 and whitespace checks pass. Existing writable-string warnings occur before and after. Whole-library matching and header regression checks remain pending PR CI.
