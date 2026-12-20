// Partial: from the DWARF; declarations are added as decompiled units need them. The tables are defined in
// AEPedSpeechAudioEntity.cpp.
#pragma once

#include "../../Core/dma.h"

extern char gSpecialPedVoiceNameLookup[45][20];
extern Int16 gSpecialPedVoiceLookup[45][3];
extern short gModelVoiceLookup[1][5];
extern short gSpeechContextLookup[360][8];
extern UInt32 gGlobalSpeechContextNextPlayTime[360];
