# Speech ped types (#1504)

**Done**: added the DWARF's anonymous speech ped-type enum (AEPedSpeechAudioEntity.h:49: `PED_TYPE_GEN`, `EMG`,
`PLAYER`, `GANG`, `GIRLFRIEND`, `SPECIAL`, `END`) to AEPedSpeechAudioEntity.h. AEPedSpeechAudioEntity.cpp now uses it
for `m_PedType`'s tests and switches, the model-info range checks, and the size and lookup loop of
`aAudioPedTypeNames`.

**Learned**: `aAudioPedTypeNames`' strings ("PED_TYPE_GEN" ... "PED_TYPE_SPC") list the same types in the same
order, which confirms the values. The enum went above `CAEPedSpeechAudioEntity` and not at its DWARF line, so it
doesn't overlap #2170's speech-slot enum near the top of the header.

Also AEPedWeaponAudioEntity.cpp's `AddAudioEvent` switch, as the DWARF's weapon audio events (145-156).

**Next**: the rest of the intent read of both units.
