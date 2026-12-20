// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../../../os/mbr/ostypes.h"

// functions (defined in p2resort.cpp)
void _rx_rxRadixExchangeSort(void *elements, RwUInt32 numElements, RwUInt32 elementSize, RwUInt32 elementKeyOffset,
                             RwUInt32 keyLo, RwUInt32 keyHi);
void _rxSelectionSort(void *elements, RwUInt32 numElements, RwUInt32 elementSize, RwUInt32 elementKeyOffset,
                      RwUInt32 keyLo, RwUInt32 keyHi);
