# Interior local direction names

Part of #328, clean main24e85cca. Named local tile directions NEG_Y0/POS_X1/POS_Y2/NEG_X3 in Interior.h, explicitly ours/unconfirmed. Evidence: AddInteriorInfo sets the corresponding local unit vectors; GetNumEmptyTiles selects X for1/3 and decreases for0/3. Used names in office/shop dir comparisons and dir2 scan assignments and office attachment switch. Wall/corner ids and other arithmetic remain outside this bounded pass. Types/layout unchanged.

Original Windows NDK r15c:combined17/17 functions match both ABIs (5672 ARMv7 bytes;7568 ARM64 bytes). All allocated sections identical before/after for both units (4 each ARMv7;5 each ARM64). Formatting21 and whitespace checks pass. Full-library/header CI pending.
