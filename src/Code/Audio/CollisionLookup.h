#pragma once

enum eCollisionSurfaceElements
{
    AE_COLLISION_SURFACE_FIRST_SOUND_ID,
    AE_COLLISION_SURFACE_LAST_SOUND_ID,
    AE_COLLISION_SURFACE_MAX_START_PERCENTAGE,
    AE_COLLISION_SURFACE_HARDNESS,
};

// defined in AECollisionAudioEntity.cpp
extern int gCollisionLookup[195][4];
