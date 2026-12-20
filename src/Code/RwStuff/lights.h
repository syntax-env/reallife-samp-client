// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"
#include "../../RWMBR/SDK/os/mbr/ostypes.h"
#include "../../RWMBR/SDK/src/plcore/bacolor.h"
#include "../../RWMBR/SDK/world/balight.h"
#include "../../RWMBR/SDK/world/baworld.h"

// defined in lights.cpp; that this header declares them is unconfirmed
extern RpLight *pAmbient;
extern RpLight *pDirect;
extern RpLight *pExtraDirectionals[3];
extern RwRGBAReal AmbientLightColourForFrame;
extern RwRGBAReal AmbientLightColourForFrame_PedsCarsAndObjects;
extern RwRGBAReal DirectionalLightColourForFrame;
extern RwRGBAReal DirectionalLightColourFromDay;

void SetLightsWithTimeOfDayColour(RpWorld *world);
void LightsEnable(RwBool enable);
RpWorld *LightsDestroy(RpWorld *world);
void WorldReplaceNormalLightsWithScorched(RpWorld *world, float Darkness);
void WorldReplaceScorchedLightsWithNormal(RpWorld *world);
void AddAnExtraDirectionalLight(RpWorld *world, float DirX, float DirY, float DirZ, float R, float G, float B);
void RemoveExtraDirectionalLights(RpWorld *world);
void SetAmbientAndDirectionalColours(float Mult);
void SetFlashyColours(float Mult);
void SetFlashyColours_Mild(float Mult);
void SetBrightMarkerColours(float Mult);
void ReSetAmbientAndDirectionalColours();
void DeActivateDirectional();
void ActivateDirectional();
void SetAmbientColoursToIndicateRoadGroup(Int32 Number);
void SetFullAmbient();
void SetAmbientColours();
void SetAmbientColours(RwRGBAReal *pRgba);
void SetDirectionalColours(RwRGBAReal *pRgba);
void SetLightColoursForPedsCarsAndObjects(float Mult);
void SetLightsForInfraredVisionHeatObjects();
void StoreAndSetLightsForInfraredVisionHeatObjects();
void RestoreLightsForInfraredVisionHeatObjects();
void SetLightsForInfraredVisionDefaultObjects();
void SetLightsForNightVision();
