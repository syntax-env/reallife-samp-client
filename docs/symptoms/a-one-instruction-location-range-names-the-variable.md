# A one-instruction location range names the variable

Family: 4.11

**Symptom:** a local the draft assigns has the right shape in `tools/dwcmp.py --loclists` but another local's list
starts with an extra register range the draft doesn't produce (`original d2 =0x3f800000(1f) ...`, ours without the
`d2`). The range covers a single instruction, often the branch ending the block where a value is computed, and the
draft keeps that value in another variable (or in a local the original's DWARF doesn't list).

**Try:** dump the original's list (`llvm-dwarfdump --name=VAR lib/armeabi-v7a/libGTASA.so`) and see which value sits
in that register at that address: that's the value the original assigns to the variable. In
`cTransmission::CalculateDriveAcceleration` (#2521) `fMult` is `D2` at `0x581362`, the `bne` right after
`1.0f - (nCurrentGear - 1.0f) / (m_nNumberOfGears - 1.0f)` is computed into `s4`: the gear fraction goes in `fMult`, not
in `fScale`, which also removed the draft's extra `fBoost` local and fixed the locals' order in dwcmp.
