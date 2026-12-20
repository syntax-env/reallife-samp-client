#pragma once

#include "baimage.h"

// functions (defined in baresamp.cpp)
RwImage *RwImageResample(RwImage *dstImage, const RwImage *srcImage);
RwImage *RwImageCreateResample(const RwImage *srcImage, RwInt32 width, RwInt32 height);
