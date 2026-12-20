// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../../../../src/plcore/bastream.h"
#include "../../../bageomet.h"
#include "../../../basector.h"

// defined in native.cpp; that this header declares them is unconfirmed
RwStream *_rpGeometryNativeWrite(RwStream *stream, const RpGeometry *geometry);
RpGeometry *_rpGeometryNativeRead(RwStream *stream, RpGeometry *geometry);
RwInt32 _rpGeometryNativeSize(const RpGeometry *geometry);
RwStream *_rpWorldSectorNativeWrite(RwStream *stream, const RpWorldSector *sector);
RpWorldSector *_rpWorldSectorNativeRead(RwStream *stream, RpWorldSector *sector);
RwInt32 _rpWorldSectorNativeSize(const RpWorldSector *sector);
