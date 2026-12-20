# Audio bank metadata capacities

Part of #297, clean main2b3864d6. Named tBankSlot's400-sound capacity and tSfxPackFile's9-byte basename/10 copy-location capacities in AEBankLoader.h; all identifiers explicitly ours/unconfirmed. Used the sound capacity in AEMP3BankLoader's existing SoundID validation. Field types, sizes and layout unchanged. Separate from MP3Decoder PR.

Both loader units compiled with Windows NDK r15c:combined36/36 functions match both ABIs (6710 ARMv7 bytes;8140 ARM64 bytes). All allocated sections identical before/after: AEBankLoader3/3;AEMP3BankLoader24/13. Formatting21 and whitespace checks pass. Full-library/header CI pending.
