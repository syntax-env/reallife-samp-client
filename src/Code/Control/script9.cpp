#include "script.h"
#include "commands.h"
#include "cheat.h"
#include "conversations.h"
#include "entryexits.h"
#include "gamelogic.h"
#include "gangwars.h"
#include "garages.h"
#include "pickups.h"
#include "restart.h"
#include "../Audio/AEPedSpeechAudioEntity.h"
#include "../Audio/AudioEngine.h"
#include "../Core/Camera.h"
#include "../Core/LoadMonitor.h"
#include "../Core/Pad.h"
#include "../Core/Pools.h"
#include "../Core/Stats.h"
#include "../Core/Timer.h"
#include "../Core/Wanted.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../FrontEnd/Frontend.h"
#include "../FrontEnd/HID.h"
#include "../FrontEnd/MobileSettings.h"
#include "../FrontEnd/TouchInterface.h"
#include "../FrontEnd/Widget.h"
#include "../FrontEnd/WidgetHelpText.h"
#include "../FrontEnd/WidgetListShop.h"
#include "../FrontEnd/hud.h"
#include "../FrontEnd/menusystem.h"
#include "../Maths/Maths.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Objects/CutsceneObject.h"
#include "../Objects/Object.h"
#include "../Peds/Ped.h"
#include "../Peds/PedAttractor.h"
#include "../Peds/copped.h"
#include "../Peds/PedGroup.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/population.h"
#include "../Renderer/PostEffects.h"
#include "../Renderer/Streaming.h"
#include "../Renderer/font.h"
#include "../Renderer/pointlights.h"
#include "../Renderer/zonecull.h"
#include "../Core/Renderer.h"
#include "../Renderer/specialfx.h"
#include "../Task/TaskBasic.h"
#include "../Task/TaskCarAccessories.h"
#include "../Task/TaskCarUtils.h"
#include "../Task/TaskGangs.h"
#include "../Task/TaskGoTo.h"
#include "../Task/TaskPlayer.h"
#include "../Task/TaskSecondary.h"
#include "../Task/TaskTypes.h"
#include "../Text/messages.h"
#include "../Text/text.h"
#include "../Vehicles/Automobile.h"
#include "../Vehicles/Bike.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/Planes.h"
#include "../Vehicles/Vehicle.h"
#include "../Vehicles/cargen.h"
#include "../Vehicles/handlingMgr.h"
#include "../Vehicles/train.h"
#include "../Weapons/Weapon.h"
#include "../Weapons/WeaponEffects.h"
#include "../skeleton/skeleton.h"
#include "pathfind.h"
#include "../Effects/fxManager.h"
#include "../Effects/fxSystem.h"
#include "../Task/TaskSeekEntity.h"
#include "../Effects/fx.h"
#include "../Peds/PedTaskRecord.h"
#include "../Ragdoll/IKChain.h"
#include "../Renderer/2DEffect.h"
#include "../Task/TaskAttack.h"
#include "../Task/TaskPartner.h"
#include "../Vehicles/DamageMgr.h"
#include "../Weapons/WeaponInfo.h"
#include "carctrl.h"
#include "../FrontEnd/Radar.h"
#include "record.h"
#include "../Core/Fire.h"
#include "../Animation/CutsceneMgr.h"
#include "../Task/TaskCar.h"
#include "../Task/TaskCollisionResponse.h"
#include "tag.h"
#include "../Maths/Rect.h"
#include "../ModelInfo/AtomicModelInfo.h"
#include "../Renderer/HierarchyIds.h"
#include "../Task/TaskAnims.h"
#include "../Task/TaskPolice.h"
#include <stdio.h>
#include <string.h>

// Globals.cpp
extern bool gbLARiots;

// [HELPERS BEGIN]
int32 CTheScripts::AddScriptEffectSystem(FxSystem_c *pNewFXSystem)
{
    UInt32 Index = 0;

    // the slot search has no found test: a full array writes past its end
    while ((ScriptEffectSystemArray[Index].bUsed) && (Index < 32))
    {
        Index++;
    }

    ScriptEffectSystemArray[Index].bUsed = TRUE;
    ScriptEffectSystemArray[Index].pFXSystem = pNewFXSystem;

    return GetNewUniqueScriptThingIndex(Index, SCRIPT_THING_EFFECT_SYSTEM);
}

void CTheScripts::RemoveScriptEffectSystem(int32 ScriptEffectSystemIndex)
{
    int32 ActualIndex;

    ActualIndex = GetActualScriptThingIndex(ScriptEffectSystemIndex, SCRIPT_THING_EFFECT_SYSTEM);

    if (ActualIndex != -1)
    {
        ScriptEffectSystemArray[ActualIndex].bUsed = FALSE;
        ScriptEffectSystemArray[ActualIndex].pFXSystem = NULL;
    }
}

int32 CTheScripts::AddScriptSearchLight(float NewSourceX, float NewSourceY, float NewSourceZ, CEntity *pSourceEntity,
                                        float NewPointAtX, float NewPointAtY, float NewPointAtZ, float NewRadius,
                                        float NewSourceRadius)
{
    UInt32 Index = 0;

    // as in AddScriptEffectSystem, no found test: a full array writes past its end
    while ((ScriptSearchLightArray[Index].bUsed) && (Index < 8))
    {
        Index++;
    }
#ifdef SAMP_BUILD
    if (Index >= 8)
        return -1;
#endif

    ScriptSearchLightArray[Index].bUsed = TRUE;
    ScriptSearchLightArray[Index].bClipIfColliding = FALSE;
    ScriptSearchLightArray[Index].bRenderGroundLight = TRUE;
    ScriptSearchLightArray[Index].SearchLightState = 0x80 | SEARCHLIGHT_STATIONARY;
    ScriptSearchLightArray[Index].SearchLightSource.Set(NewSourceX, NewSourceY, NewSourceZ);
    ScriptSearchLightArray[Index].SearchLightPointAt.Set(NewPointAtX, NewPointAtY, NewPointAtZ);
    ScriptSearchLightArray[Index].Radius = NewRadius;
    ScriptSearchLightArray[Index].SourceRadius = NewSourceRadius;
    ScriptSearchLightArray[Index].SearchLightPoint1.Set(0.0f, 0.0f, 0.0f);
    ScriptSearchLightArray[Index].SearchLightPoint2.Set(0.0f, 0.0f, 0.0f);
    ScriptSearchLightArray[Index].MoveSpeed = 0.0f;

    TIDYREF(ScriptSearchLightArray[Index].pSearchLightTargetEntity,
            &ScriptSearchLightArray[Index].pSearchLightTargetEntity);
    ScriptSearchLightArray[Index].pSearchLightTargetEntity = NULL;

    TIDYREF(ScriptSearchLightArray[Index].pSearchLightSourceEntity,
            &ScriptSearchLightArray[Index].pSearchLightSourceEntity);
    ScriptSearchLightArray[Index].pSearchLightSourceEntity = pSourceEntity;
    if (pSourceEntity)
    {
        REGREF(pSourceEntity, &ScriptSearchLightArray[Index].pSearchLightSourceEntity);
    }

    TIDYREF(ScriptSearchLightArray[Index].pSearchLightBase,
            (CEntity **)&ScriptSearchLightArray[Index].pSearchLightBase);
    ScriptSearchLightArray[Index].pSearchLightBase = NULL;
    TIDYREF(ScriptSearchLightArray[Index].pSearchLightHousing,
            (CEntity **)&ScriptSearchLightArray[Index].pSearchLightHousing);
    ScriptSearchLightArray[Index].pSearchLightHousing = NULL;
    TIDYREF(ScriptSearchLightArray[Index].pSearchLightBulb,
            (CEntity **)&ScriptSearchLightArray[Index].pSearchLightBulb);
    ScriptSearchLightArray[Index].pSearchLightBulb = NULL;

    NumberOfScriptSearchLights++;

    return GetNewUniqueScriptThingIndex(Index, SCRIPT_THING_SEARCHLIGHT);
}

void CTheScripts::RemoveScriptSearchLight(int32 ScriptSearchLightIndex)
{
    int32 ActualIndex;

    ActualIndex = GetActualScriptThingIndex(ScriptSearchLightIndex, SCRIPT_THING_SEARCHLIGHT);

    if (ActualIndex != -1)
    {
        ScriptSearchLightArray[ActualIndex].bUsed = FALSE;
        ScriptSearchLightArray[ActualIndex].bClipIfColliding = FALSE;
        ScriptSearchLightArray[ActualIndex].bRenderGroundLight = TRUE;
        ScriptSearchLightArray[ActualIndex].SearchLightState = 0;
        ScriptSearchLightArray[ActualIndex].SearchLightSource.Set(0.0f, 0.0f, 0.0f);
        ScriptSearchLightArray[ActualIndex].SearchLightPointAt.Set(0.0f, 0.0f, 0.0f);
        ScriptSearchLightArray[ActualIndex].Radius = 0.0f;
        ScriptSearchLightArray[ActualIndex].SourceRadius = 0.0f;
        ScriptSearchLightArray[ActualIndex].SearchLightPoint1.Set(0.0f, 0.0f, 0.0f);
        ScriptSearchLightArray[ActualIndex].SearchLightPoint2.Set(0.0f, 0.0f, 0.0f);
        ScriptSearchLightArray[ActualIndex].MoveSpeed = 0.0f;

        TIDYREF(ScriptSearchLightArray[ActualIndex].pSearchLightTargetEntity,
                &ScriptSearchLightArray[ActualIndex].pSearchLightTargetEntity);
        ScriptSearchLightArray[ActualIndex].pSearchLightTargetEntity = NULL;
        TIDYREF(ScriptSearchLightArray[ActualIndex].pSearchLightSourceEntity,
                &ScriptSearchLightArray[ActualIndex].pSearchLightSourceEntity);
        ScriptSearchLightArray[ActualIndex].pSearchLightSourceEntity = NULL;
        TIDYREF(ScriptSearchLightArray[ActualIndex].pSearchLightBase,
                (CEntity **)&ScriptSearchLightArray[ActualIndex].pSearchLightBase);
        ScriptSearchLightArray[ActualIndex].pSearchLightBase = NULL;
        TIDYREF(ScriptSearchLightArray[ActualIndex].pSearchLightHousing,
                (CEntity **)&ScriptSearchLightArray[ActualIndex].pSearchLightHousing);
        ScriptSearchLightArray[ActualIndex].pSearchLightHousing = NULL;
        TIDYREF(ScriptSearchLightArray[ActualIndex].pSearchLightBulb,
                (CEntity **)&ScriptSearchLightArray[ActualIndex].pSearchLightBulb);
        ScriptSearchLightArray[ActualIndex].pSearchLightBulb = NULL;

        NumberOfScriptSearchLights--;
    }
}

Bool8 CTheScripts::IsPointWithinSearchLight(CVector &Position, Int32 ActualSearchlightIndex)
{
    CVector ForwardEllipseUnitVector, SideEllipseUnitVector, vecCentreOfEllipseToPoint;
    float fLengthOfForwardVector, fLengthOfSideVector;
    float ComponentOfVectorAlongForward, ComponentOfVectorAlongSide;

    Bool8 ReturnValue = FALSE;

    ForwardEllipseUnitVector = ScriptSearchLightArray[ActualSearchlightIndex].vecEllipseForward;
    SideEllipseUnitVector = ScriptSearchLightArray[ActualSearchlightIndex].vecEllipseSide;

    fLengthOfForwardVector = ForwardEllipseUnitVector.NormaliseAndMag();
    fLengthOfSideVector = SideEllipseUnitVector.NormaliseAndMag();

    vecCentreOfEllipseToPoint = Position - ScriptSearchLightArray[ActualSearchlightIndex].vecEllipseCentre;
    ComponentOfVectorAlongForward = DotProduct(vecCentreOfEllipseToPoint, ForwardEllipseUnitVector);
    ComponentOfVectorAlongSide = DotProduct(vecCentreOfEllipseToPoint, SideEllipseUnitVector);

    ComponentOfVectorAlongForward /= fLengthOfForwardVector;
    ComponentOfVectorAlongSide /= fLengthOfSideVector;

    if (ComponentOfVectorAlongForward * ComponentOfVectorAlongForward +
            ComponentOfVectorAlongSide * ComponentOfVectorAlongSide <=
        1.0f)
    {
        ReturnValue = TRUE;
    }

    return ReturnValue;
}

Bool8 CTheScripts::IsEntityWithinSearchLight(int32 ScriptSearchLightIndex, CEntity *pEntityToCheck)
{
    int32 ActualIndex;
    CVector EntityPos;

    ActualIndex = GetActualScriptThingIndex(ScriptSearchLightIndex, SCRIPT_THING_SEARCHLIGHT);

    if (ActualIndex >= 0)
    {
        EntityPos = pEntityToCheck->GetPosition();

        if (IsPointWithinSearchLight(EntityPos, ActualIndex))
        {
            return TRUE;
        }
    }

    return FALSE;
}

Bool8 CTheScripts::IsEntityWithinAnySearchLight(CEntity *pEntityToCheck, Int32 *pSearchLightIndex)
{
    Int32 ArrayIndex;
    CVector EntityPos;

    *pSearchLightIndex = -1;

    EntityPos = pEntityToCheck->GetPosition();

    for (ArrayIndex = 0; ArrayIndex < MAX_SCRIPT_SEARCHLIGHTS; ArrayIndex++)
    {
        if (ScriptSearchLightArray[ArrayIndex].bUsed)
        {
            if (IsPointWithinSearchLight(EntityPos, ArrayIndex))
            {
                *pSearchLightIndex = (ScriptSearchLightArray[ArrayIndex].ReferenceIndex << 16) | ArrayIndex;
                return TRUE;
            }
        }
    }

    return FALSE;
}

void CTheScripts::MoveSearchLightBetweenTwoPoints(int32 ScriptSearchLightIndex, float X1, float Y1, float Z1, float X2,
                                                  float Y2, float Z2, float Speed)
{
    int32 ActualIndex;
    script_searchlight_struct *pSearchLight;
    float XDiff, YDiff, DistanceToPoint1Sqr, DistanceToPoint2Sqr;

    ActualIndex = GetActualScriptThingIndex(ScriptSearchLightIndex, SCRIPT_THING_SEARCHLIGHT);

    if (ActualIndex >= 0)
    {
        pSearchLight = &ScriptSearchLightArray[ActualIndex];

        XDiff = pSearchLight->SearchLightPointAt.x - X1;
        YDiff = pSearchLight->SearchLightPointAt.y - Y1;
        DistanceToPoint1Sqr = XDiff * XDiff + YDiff * YDiff;

        XDiff = pSearchLight->SearchLightPointAt.x - X2;
        YDiff = pSearchLight->SearchLightPointAt.y - Y2;
        DistanceToPoint2Sqr = XDiff * XDiff + YDiff * YDiff;

        pSearchLight->SearchLightPoint1.Set(X1, Y1, Z1);
        pSearchLight->SearchLightPoint2.Set(X2, Y2, Z2);

        if (DistanceToPoint1Sqr <= DistanceToPoint2Sqr)
        {
            pSearchLight->SearchLightState = 0x80 | SEARCHLIGHT_MOVING_TOWARDS_POINT1;
        }
        else
        {
            pSearchLight->SearchLightState = 0x80 | SEARCHLIGHT_MOVING_TOWARDS_POINT2;
        }

        pSearchLight->MoveSpeed = Speed;

        TIDYREF(pSearchLight->pSearchLightTargetEntity, &pSearchLight->pSearchLightTargetEntity);
        pSearchLight->pSearchLightTargetEntity = NULL;
    }
}

void CTheScripts::MoveSearchLightToEntity(int32 ScriptSearchLightIndex, CEntity *pNewSearchLightTargetEntity,
                                          float Speed)
{
    int32 ActualIndex;
    script_searchlight_struct *pSearchLight;

    ActualIndex = GetActualScriptThingIndex(ScriptSearchLightIndex, SCRIPT_THING_SEARCHLIGHT);

    if (ActualIndex >= 0)
    {
        pSearchLight = &ScriptSearchLightArray[ActualIndex];

        pSearchLight->SearchLightState = 0x80 | SEARCHLIGHT_MOVING_TOWARDS_TARGET_ENTITY;
        pSearchLight->SearchLightPoint1.Set(0.0f, 0.0f, 0.0f);
        pSearchLight->SearchLightPoint2.Set(0.0f, 0.0f, 0.0f);
        pSearchLight->MoveSpeed = Speed;

        TIDYREF(pSearchLight->pSearchLightTargetEntity, &pSearchLight->pSearchLightTargetEntity);
        pSearchLight->pSearchLightTargetEntity = pNewSearchLightTargetEntity;
        REGREF(pNewSearchLightTargetEntity, &pSearchLight->pSearchLightTargetEntity);
    }
}

void CTheScripts::MoveSearchLightToPointAndStop(int32 ScriptSearchLightIndex, float X1, float Y1, float Z1, float Speed)
{
    int32 ActualIndex;
    script_searchlight_struct *pSearchLight;

    ActualIndex = GetActualScriptThingIndex(ScriptSearchLightIndex, SCRIPT_THING_SEARCHLIGHT);

    if (ActualIndex >= 0)
    {
        pSearchLight = &ScriptSearchLightArray[ActualIndex];

        pSearchLight->SearchLightPoint1.Set(X1, Y1, Z1);
        pSearchLight->SearchLightPoint2.Set(0.0f, 0.0f, 0.0f);
        pSearchLight->SearchLightState = 0x80 | SEARCHLIGHT_MOVING_TOWARDS_POINT1_TO_STOP;
        pSearchLight->MoveSpeed = Speed;

        TIDYREF(pSearchLight->pSearchLightTargetEntity, &pSearchLight->pSearchLightTargetEntity);
        pSearchLight->pSearchLightTargetEntity = NULL;
    }
}

void CTheScripts::AttachSearchlightToSearchlightObject(int32 ScriptSearchLightIndex, CObject *pBaseObject,
                                                       CObject *pHousingObject, CObject *pBulbObject, float OffsetX,
                                                       float OffsetY, float OffsetZ)
{
    int32 ActualIndex;
    script_searchlight_struct *pSearchLight;

    ActualIndex = GetActualScriptThingIndex(ScriptSearchLightIndex, SCRIPT_THING_SEARCHLIGHT);

    if (ActualIndex >= 0)
    {
        ScriptSearchLightArray[ActualIndex].SearchLightSource.Set(OffsetX, OffsetY, OffsetZ);

        TIDYREF(ScriptSearchLightArray[ActualIndex].pSearchLightSourceEntity,
                &ScriptSearchLightArray[ActualIndex].pSearchLightSourceEntity);
        ScriptSearchLightArray[ActualIndex].pSearchLightSourceEntity = NULL;

        TIDYREF(ScriptSearchLightArray[ActualIndex].pSearchLightBase,
                (CEntity **)&ScriptSearchLightArray[ActualIndex].pSearchLightBase);
        ScriptSearchLightArray[ActualIndex].pSearchLightBase = pBaseObject;
        if (pBaseObject)
        {
            REGREF(pBaseObject, (CEntity **)&ScriptSearchLightArray[ActualIndex].pSearchLightBase);
        }

        TIDYREF(ScriptSearchLightArray[ActualIndex].pSearchLightHousing,
                (CEntity **)&ScriptSearchLightArray[ActualIndex].pSearchLightHousing);
        ScriptSearchLightArray[ActualIndex].pSearchLightHousing = pHousingObject;
        if (pHousingObject)
        {
            REGREF(pHousingObject, (CEntity **)&ScriptSearchLightArray[ActualIndex].pSearchLightHousing);
        }

        TIDYREF(ScriptSearchLightArray[ActualIndex].pSearchLightBulb,
                (CEntity **)&ScriptSearchLightArray[ActualIndex].pSearchLightBulb);
        ScriptSearchLightArray[ActualIndex].pSearchLightBulb = pBulbObject;
        if (pBulbObject)
        {
            REGREF(pBulbObject, (CEntity **)&ScriptSearchLightArray[ActualIndex].pSearchLightBulb);
        }
    }
}

void CTheScripts::ProcessAllSearchLights()
{
    UInt8 loop;
    script_searchlight_struct *pSearchLight;
    CVector vecDiff, vecTranslation;
    float DistanceToPoint;

    for (loop = 0; loop < MAX_SCRIPT_SEARCHLIGHTS; loop++)
    {
        pSearchLight = &ScriptSearchLightArray[loop];
        if (pSearchLight->bUsed)
        {
            if (pSearchLight->SearchLightState & 0x80)
            {
                switch (pSearchLight->SearchLightState & 0x7f)
                {
                case SEARCHLIGHT_STATIONARY:
                    break;
                case SEARCHLIGHT_MOVING_TOWARDS_POINT1:
                    vecDiff = pSearchLight->SearchLightPoint1 - pSearchLight->SearchLightPointAt;
                    DistanceToPoint = vecDiff.Magnitude();
                    if (DistanceToPoint <= pSearchLight->MoveSpeed)
                    {
                        pSearchLight->SearchLightPointAt = pSearchLight->SearchLightPoint1;
                        pSearchLight->SearchLightState = 0x80 | SEARCHLIGHT_MOVING_TOWARDS_POINT2;
                    }
                    else
                    {
                        vecDiff.Normalise();
                        vecDiff *= pSearchLight->MoveSpeed;
                        pSearchLight->SearchLightPointAt += vecDiff;
                    }
                    break;
                case SEARCHLIGHT_MOVING_TOWARDS_POINT2:
                    vecDiff = pSearchLight->SearchLightPoint2 - pSearchLight->SearchLightPointAt;
                    DistanceToPoint = vecDiff.Magnitude();
                    if (DistanceToPoint <= pSearchLight->MoveSpeed)
                    {
                        pSearchLight->SearchLightPointAt = pSearchLight->SearchLightPoint2;
                        pSearchLight->SearchLightState = 0x80 | SEARCHLIGHT_MOVING_TOWARDS_POINT1;
                    }
                    else
                    {
                        vecDiff.Normalise();
                        vecDiff *= pSearchLight->MoveSpeed;
                        pSearchLight->SearchLightPointAt += vecDiff;
                    }
                    break;
                case SEARCHLIGHT_MOVING_TOWARDS_TARGET_ENTITY:
                    vecDiff = pSearchLight->pSearchLightTargetEntity->GetPosition() - pSearchLight->SearchLightPointAt;
                    DistanceToPoint = vecDiff.Magnitude();
                    if (DistanceToPoint <= pSearchLight->MoveSpeed)
                    {
                        pSearchLight->SearchLightPointAt = pSearchLight->pSearchLightTargetEntity->GetPosition();
                    }
                    else
                    {
                        vecDiff.Normalise();
                        vecDiff *= pSearchLight->MoveSpeed;
                        pSearchLight->SearchLightPointAt += vecDiff;
                    }
                    break;
                case SEARCHLIGHT_MOVING_TOWARDS_POINT1_TO_STOP:
                    vecDiff = pSearchLight->SearchLightPoint1 - pSearchLight->SearchLightPointAt;
                    DistanceToPoint = vecDiff.Magnitude();
                    if (DistanceToPoint <= pSearchLight->MoveSpeed)
                    {
                        pSearchLight->SearchLightPointAt = pSearchLight->SearchLightPoint1;
                        pSearchLight->SearchLightState = 0x80 | SEARCHLIGHT_STATIONARY;
                        pSearchLight->SearchLightPoint1.Set(0.0f, 0.0f, 0.0f);
                        pSearchLight->MoveSpeed = 0.0f;
                    }
                    else
                    {
                        vecDiff.Normalise();
                        vecDiff *= pSearchLight->MoveSpeed;
                        pSearchLight->SearchLightPointAt += vecDiff;
                    }
                    break;
                }

                if (pSearchLight->pSearchLightBulb)
                {
                    vecDiff = pSearchLight->SearchLightPointAt - pSearchLight->pSearchLightBulb->GetPosition();
                    vecDiff.Normalise();

                    float fRotZ = CMaths::ATan2(-vecDiff.x, vecDiff.y);
                    float fRotX = CMaths::ATan2(vecDiff.z, vecDiff.Magnitude2D());

                    vecTranslation = pSearchLight->pSearchLightBulb->GetMatrix().GetTranslate();

                    pSearchLight->pSearchLightBulb->GetMatrix().SetRotateX(fRotX);
                    pSearchLight->pSearchLightBulb->GetMatrix().RotateZ(fRotZ);
                    pSearchLight->pSearchLightBulb->GetMatrix().Translate(vecTranslation);
                    pSearchLight->pSearchLightBulb->UpdateRwMatrix();
                    pSearchLight->pSearchLightBulb->UpdateRwFrame();

                    pSearchLight->pSearchLightHousing->GetMatrix().SetRotateX(fRotX);
                    pSearchLight->pSearchLightHousing->GetMatrix().RotateZ(fRotZ);
                    pSearchLight->pSearchLightHousing->GetMatrix().Translate(vecTranslation);
                    pSearchLight->pSearchLightHousing->UpdateRwMatrix();
                    pSearchLight->pSearchLightHousing->UpdateRwFrame();
                }
            }
        }
    }
}

void CTheScripts::RenderAllSearchLights()
{
    UInt8 loop;
    CEntity *pLightSource;

    for (loop = 0; loop < MAX_SCRIPT_SEARCHLIGHTS; loop++)
    {
        if (ScriptSearchLightArray[loop].bUsed)
        {
            pLightSource = ScriptSearchLightArray[loop].pSearchLightSourceEntity;
            if (pLightSource == NULL)
            {
                pLightSource = ScriptSearchLightArray[loop].pSearchLightBulb;
            }

            if (pLightSource)
            {
                CVector vecSearchLightSource = ScriptSearchLightArray[loop].SearchLightSource;
                vecSearchLightSource = Multiply3x3(pLightSource->GetMatrix(), vecSearchLightSource);
                vecSearchLightSource += pLightSource->GetPosition();

                CHeli::SearchLightCone(
                    534 + loop, vecSearchLightSource, ScriptSearchLightArray[loop].SearchLightPointAt,
                    ScriptSearchLightArray[loop].Radius, 1.0f, ScriptSearchLightArray[loop].bClipIfColliding,
                    ScriptSearchLightArray[loop].bRenderGroundLight, &ScriptSearchLightArray[loop].vecEllipseCentre,
                    &ScriptSearchLightArray[loop].vecEllipseForward, &ScriptSearchLightArray[loop].vecEllipseSide, true,
                    ScriptSearchLightArray[loop].SourceRadius, 0.0f, 0.0f, 1.0f);
            }
            else
            {
                CHeli::SearchLightCone(
                    534 + loop, ScriptSearchLightArray[loop].SearchLightSource,
                    ScriptSearchLightArray[loop].SearchLightPointAt, ScriptSearchLightArray[loop].Radius, 1.0f,
                    ScriptSearchLightArray[loop].bClipIfColliding, ScriptSearchLightArray[loop].bRenderGroundLight,
                    &ScriptSearchLightArray[loop].vecEllipseCentre, &ScriptSearchLightArray[loop].vecEllipseForward,
                    &ScriptSearchLightArray[loop].vecEllipseSide, true, ScriptSearchLightArray[loop].SourceRadius, 0.0f,
                    0.0f, 1.0f);
            }
        }
    }
}

int32 CTheScripts::AddScriptCheckpoint(float NewX, float NewY, float NewZ, float PointAtX, float PointAtY,
                                       float PointAtZ, float Size, int32 CheckpointType)
{
    UInt32 Index = 0, UniqueIndex;
    CVector vecSource, vecPointAt;
    UInt8 red, green, blue, alpha;

    // as in AddScriptEffectSystem, no found test: a full array writes past its end
    while ((ScriptCheckpointArray[Index].bUsed) && (Index < 20))
    {
        Index++;
    }

    ScriptCheckpointArray[Index].bUsed = TRUE;

    UniqueIndex = GetNewUniqueScriptThingIndex(Index, SCRIPT_THING_CHECKPOINT);

    vecSource = CVector(NewX, NewY, NewZ);
    vecPointAt = CVector(PointAtX, PointAtY, PointAtZ);

    // types 0-2 are tubes, 3-8 tori (drawn more transparent)
    switch (CheckpointType)
    {
    case 0:
    case 1:
    case 2:
        red = COLMISSIONTUBE.red;
        green = COLMISSIONTUBE.green;
        blue = COLMISSIONTUBE.blue;
        alpha = COLMISSIONTUBE.alpha;
        break;
    case 3:
    case 4:
    case 5:
    case 6:
    case 7:
    case 8:
        red = COLMISSIONTORUS.red;
        green = COLMISSIONTORUS.green;
        blue = COLMISSIONTORUS.blue;
        alpha = 96;
        break;
    }

    CCheckpoint *pNewCheckpoint = CCheckpoints::PlaceMarker(UniqueIndex, CheckpointType, vecSource, vecPointAt, Size,
                                                            red, green, blue, alpha, 1024, 0.075f, 0);

    ScriptCheckpointArray[Index].pCheckpoint = pNewCheckpoint;

    NumberOfScriptCheckpoints++;

    return UniqueIndex;
}

void CTheScripts::RemoveScriptCheckpoint(int32 ScriptCheckpointIndex)
{
    int32 ActualIndex;

    ActualIndex = GetActualScriptThingIndex(ScriptCheckpointIndex, SCRIPT_THING_CHECKPOINT);

    if (ActualIndex != -1)
    {
        ScriptCheckpointArray[ActualIndex].bUsed = FALSE;

        if (ScriptCheckpointArray[ActualIndex].pCheckpoint)
        {
            CCheckpoints::DeleteCP(ScriptCheckpointArray[ActualIndex].pCheckpoint->m_nIdentifier,
                                   ScriptCheckpointArray[ActualIndex].pCheckpoint->m_nType);
        }
        ScriptCheckpointArray[ActualIndex].pCheckpoint = NULL;

        NumberOfScriptCheckpoints--;
    }
}
// [HELPERS END]

Int8 CRunningScript::ProcessCommands1600To1699(Int32 CurrCommand)
{
    Bool8 LatestCmpFlagResult;

    CPed *pPed;
    CPed *pSecondPed;
    CVehicle *pVehicle;
    CVehicle *pSecondVehicle;

    CObject *pObj, *pSecondObj;

    CPlayerInfo *pPlayer;

    CVector TempCoors;
    CVector TempVec;
    CVector NewCoors;

    CVector ObjRightVec, ObjUpVec, ObjForwardVec;
    CVector rightVec, upVec, forwardVec;

    Int32 FXSystemIndex, ActualIndex;

    float temp_float;

    UInt16 GlobalVarIndex;
    Char ScriptDebugLabel[70];

    float NewX, NewY, NewZ;
    float DirX, DirY, DirZ;

    CVector CurrentObjectSpeed;

    CRGBA tempRGBA;
    float fHeading;
    Int32 loop;

    CTask *pTask;

    switch (CurrCommand)
    {
    // [CASES 1600-1650 BEGIN]
    case COMMAND_IS_CHAR_AT_SCRIPTED_ATTRACTOR:
    {
        CollectParameters(2);
        const int iPedID = ScriptParams[0];

        const int iEffectID = CTheScripts::GetActualScriptThingIndex(ScriptParams[1], SCRIPT_THING_2D_EFFECT);

        LatestCmpFlagResult = FALSE;
        if ((iEffectID >= 0) && (iEffectID < CScripted2dEffects::MAX_NUM_SCRIPTED_EFFECTS))
        {
            const C2dEffect &effect = CScripted2dEffects::ms_effects[iEffectID];

            CPed *pPedUsingEffect = GetPedAttractorManager()->GetPedUsingEffect(&effect, NULL);
            if (-1 == iPedID)
            {
                LatestCmpFlagResult = (pPedUsingEffect != NULL);
            }
            else
            {
                pPed = CPools::GetPedPool().GetAt(iPedID);
                LatestCmpFlagResult = (pPed == pPedUsingEffect);
            }
        }
        UpdateCompareFlag(LatestCmpFlagResult);
    }
        return 0;
    case COMMAND_SET_SEQUENCE_TO_REPEAT:
    {
        CollectParameters(2);
        const int iSequenceTaskID = CTheScripts::GetActualScriptThingIndex(ScriptParams[0], SCRIPT_THING_SEQUENCE_TASK);
        const int iRepeatMode = ScriptParams[1];

        // original bug (unconfirmed): checks the script's sequence but sets the repeat mode of the one open for
        // adding tasks (ms_iActiveSequence)
        if ((iSequenceTaskID >= 0) && (iSequenceTaskID < CTaskSequences::MAX_NUM_SEQUENCE_TASKS))
        {
            CTaskSequences::ms_taskSequence[CTaskSequences::ms_iActiveSequence].SetRepeatMode(iRepeatMode);
        }
    }
        return 0;
    case COMMAND_GET_SEQUENCE_PROGRESS:
    {
        CollectParameters(1);
        const int iPedID = ScriptParams[0];
        pPed = CPools::GetPedPool().GetAt(iPedID);

        int iProgress = -1;
        const int iStage = CPedScriptedTaskRecord::GetStatus(pPed, COMMAND_PERFORM_SEQUENCE_TASK);
        // past the event stage, the ped's primary task is the sequence; original bug (unconfirmed): a ped with no
        // record (-1) passes too, and its primary task is read as a sequence unchecked
        if (iStage != CPedScriptedTaskRecordData::EVENT_STAGE)
        {
            CTask *pTask = pPed->GetPedIntelligence()->GetTaskPrimary();

            CTaskComplexUseSequence *pTaskSequence = (CTaskComplexUseSequence *)pTask;

            if (pTaskSequence)
            {
                iProgress = pTaskSequence->GetProgress1();
            }
        }

        ScriptParams[0] = iProgress;
        StoreParameters(1);
    }
        return 0;
    case COMMAND_CLEAR_LOOK_AT:
    {
        CollectParameters(1);
        const int iPedID = ScriptParams[0];

        if (-1 != iPedID)
        {
            pPed = CPools::GetPedPool().GetAt(iPedID);

            if (g_ikChainMan.IsLooking(pPed))
            {
                g_ikChainMan.AbortLookAt(pPed, 500);
            }
        }
        else
        {
            pTask = new CTaskSimpleClearLookAt;

            CTaskSequences::ms_taskSequence[CTaskSequences::ms_iActiveSequence].AddTask(pTask);
        }
    }
        return 0;
    case COMMAND_SET_FOLLOW_NODE_THRESHOLD_DISTANCE:
    {
        CollectParameters(2);
        const int iPedID = ScriptParams[0];

        const float fFollowNodeThresholdDistance = *(float *)&ScriptParams[1];

        CPools::GetPedPool().GetAt(iPedID)->GetPedIntelligence()->SetFollowNodeThresholdDistance(
            fFollowNodeThresholdDistance);
    }
        return 0;
    case COMMAND_ADD_PEDMODEL_AS_ATTRACTOR_USER:
        return 0;
    case COMMAND_CREATE_FX_SYSTEM:
    {
        Char FXName[32];
        FxSystem_c *pNewFxSystem;

        ReadTextLabelFromScript(FXName, 32);

        CollectParameters(4);

        // the return variable's old effect, peeked at (without moving past it) and dropped; the other
        // CREATE_FX_SYSTEM commands do the same
        FXSystemIndex = CTheScripts::GetActualScriptThingIndex(CollectNextParameterWithoutIncreasingPC(),
                                                               SCRIPT_THING_EFFECT_SYSTEM);

        NewX = *(float *)&ScriptParams[0];
        NewY = *(float *)&ScriptParams[1];
        NewZ = *(float *)&ScriptParams[2];

        if (NewZ <= FIND_GROUND_Z_BELOW)
        {
            NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
        }

        RwV3d FXPosition;
        FXPosition.x = NewX;
        FXPosition.y = NewY;
        FXPosition.z = NewZ;

        pNewFxSystem = g_fxMan.CreateFxSystem(FXName, &FXPosition, NULL, ScriptParams[3] != 0);

        if (pNewFxSystem)
        {
            ScriptParams[0] = CTheScripts::AddScriptEffectSystem(pNewFxSystem);
            if (IsThisAMissionScript)
            {
                CTheScripts::MissionCleanUp.AddEntityToList(ScriptParams[0], CLEANUP_EFFECT_SYSTEM);
            }
        }
        else
        {
            ScriptParams[0] = -1;
        }
        StoreParameters(1);
    }
        return 0;
    case COMMAND_PLAY_FX_SYSTEM:
        CollectParameters(1);
        FXSystemIndex = ScriptParams[0];

        ActualIndex = CTheScripts::GetActualScriptThingIndex(FXSystemIndex, SCRIPT_THING_EFFECT_SYSTEM);

        if (ActualIndex >= 0)
        {
            if (CTheScripts::ScriptEffectSystemArray[ActualIndex].pFXSystem)
            {
                CTheScripts::ScriptEffectSystemArray[ActualIndex].pFXSystem->Play();
            }
        }
        return 0;
    case COMMAND_PAUSE_FX_SYSTEM:
        return 0;
    case COMMAND_STOP_FX_SYSTEM:
        CollectParameters(1);
        FXSystemIndex = ScriptParams[0];

        ActualIndex = CTheScripts::GetActualScriptThingIndex(FXSystemIndex, SCRIPT_THING_EFFECT_SYSTEM);

        if (ActualIndex >= 0)
        {
            if (CTheScripts::ScriptEffectSystemArray[ActualIndex].pFXSystem)
            {
                CTheScripts::ScriptEffectSystemArray[ActualIndex].pFXSystem->Stop();
            }
        }
        return 0;
    case COMMAND_PLAY_AND_KILL_FX_SYSTEM:
        CollectParameters(1);
        FXSystemIndex = ScriptParams[0];

        ActualIndex = CTheScripts::GetActualScriptThingIndex(FXSystemIndex, SCRIPT_THING_EFFECT_SYSTEM);

        if (ActualIndex >= 0)
        {
            if (CTheScripts::ScriptEffectSystemArray[ActualIndex].pFXSystem)
            {
                CTheScripts::ScriptEffectSystemArray[ActualIndex].pFXSystem->PlayAndKill();
                CTheScripts::RemoveScriptEffectSystem(FXSystemIndex);

                if (IsThisAMissionScript)
                {
                    CTheScripts::MissionCleanUp.RemoveEntityFromList(FXSystemIndex, CLEANUP_EFFECT_SYSTEM);
                }
            }
        }
        return 0;
    case COMMAND_KILL_FX_SYSTEM:
        CollectParameters(1);
        FXSystemIndex = ScriptParams[0];

        ActualIndex = CTheScripts::GetActualScriptThingIndex(FXSystemIndex, SCRIPT_THING_EFFECT_SYSTEM);

        if (ActualIndex >= 0)
        {
            if (CTheScripts::ScriptEffectSystemArray[ActualIndex].pFXSystem)
            {
                CTheScripts::ScriptEffectSystemArray[ActualIndex].pFXSystem->Kill();
                CTheScripts::RemoveScriptEffectSystem(FXSystemIndex);

                if (IsThisAMissionScript)
                {
                    CTheScripts::MissionCleanUp.RemoveEntityFromList(FXSystemIndex, CLEANUP_EFFECT_SYSTEM);
                }
            }
        }
        return 0;
    case COMMAND_CREATE_FX_SYSTEM_WITH_DIRECTION:
        return 0;
    case COMMAND_GET_INT_STAT:
        CollectParameters(1);

        ScriptParams[0] = CStats::GetStatValue(ScriptParams[0]);
        StoreParameters(1);
        return 0;
    case COMMAND_GET_FLOAT_STAT:
        CollectParameters(1);

        temp_float = CStats::GetStatValue(ScriptParams[0]);
        *(float *)&ScriptParams[0] = temp_float;
        StoreParameters(1);
        return 0;
    case COMMAND_SET_OBJECT_RENDER_SCORCHED:
        CollectParameters(2);
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);

        if (ScriptParams[1])
        {
            pObj->m_nPhysicalFlags.bRenderScorched = TRUE;
        }
        else
        {
            pObj->m_nPhysicalFlags.bRenderScorched = FALSE;
        }
        return 0;
    case COMMAND_TASK_LOOK_AT_OBJECT:
    {
        CollectParameters(3);
        const int iPedID = ScriptParams[0];
        const int iObjectID = ScriptParams[1];
        int iLookTime = ScriptParams[2];

        // -1: the default 20 seconds, -2: for good
        if (iLookTime == -1)
        {
            iLookTime = 20000;
        }
        else if (iLookTime == -2)
        {
            iLookTime = 999999;
        }

        pObj = CPools::GetObjectPool().GetAt(iObjectID);

        if (-1 != iPedID)
        {
            pPed = CPools::GetPedPool().GetAt(iPedID);
            g_ikChainMan.LookAt("COMMAND_TASK_LOOK_AT_OBJECT", pPed, pObj, iLookTime, -1, NULL, false, 0.25f, 500, 6,
                                true);
        }
        else
        {
            RwV3d offset = {0.0f, 0.0f, 0.0f};
            pTask = new CTaskSimpleTriggerLookAt(pObj, iLookTime, -1, offset, true, 0.25f, 1000, 3);

            CTaskSequences::ms_taskSequence[CTaskSequences::ms_iActiveSequence].AddTask(pTask);
        }
    }
        return 0;
    case COMMAND_LIMIT_ANGLE:
        CollectParameters(1);

        fHeading = *(float *)&ScriptParams[0];

        while (fHeading < 0.0f)
        {
            fHeading += 360.0f;
        }

        while (fHeading > 360.0f)
        {
            fHeading -= 360.0f;
        }

        ScriptParams[0] = *(Int32 *)&fHeading;
        StoreParameters(1);
        return 0;
    case COMMAND_OPEN_CAR_DOOR:
        CollectParameters(2);

        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);

        {
            int32 PanelId;
            const eDoors DoorId = (eDoors)ScriptParams[1];
            PanelId = CDamageManager::GetCarNodeIndexFromDoor(DoorId);

            if (!pVehicle->IsDoorMissing(DoorId))
            {
                if (((CAutomobile *)pVehicle)->m_aCarNodes[PanelId])
                {
                    pVehicle->OpenDoor(NULL, PanelId, DoorId, 1.0f, true);
                }
            }
        }
        return 0;
    case COMMAND_SET_ATTRACTOR_PAIR:
    case COMMAND_PLACE_CHAR_AT_ATTRACTOR:
        return 0;
    case COMMAND_GET_PICKUP_COORDINATES:
    {
        CollectParameters(1);
        const int iPickupID = ScriptParams[0];

        Int32 PickupIndex = CPickups::GetActualPickupIndex(iPickupID);
        CVector coordVec;
        if (PickupIndex != -1)
        {
            coordVec = CPickups::aPickUps[PickupIndex].GetCoors();
        }
        else
        {
            // no such pickup: a z of -100, the scripts' "no position"
            coordVec.x = 0.0f;
            coordVec.y = 0.0f;
            coordVec.z = -100.0f;
        }

        *(float *)&ScriptParams[0] = coordVec.x;
        *(float *)&ScriptParams[1] = coordVec.y;
        *(float *)&ScriptParams[2] = coordVec.z;
        StoreParameters(3);
    }
        return 0;
    case COMMAND_REMOVE_DECISION_MAKER:
    {
        CollectParameters(1);
        const int UniqueID = ScriptParams[0];

        const int iDecisionMakerIndex = CTheScripts::GetActualScriptThingIndex(UniqueID, SCRIPT_THING_DECISION_MAKER);

        if ((iDecisionMakerIndex >= 0) && (iDecisionMakerIndex < CDecisionMakerTypes::MAX_NUM_DECISION_MAKER_TYPES))
        {
            if (CTheScripts::ScriptResourceManager.RemoveFromResourceManager(UniqueID, SCRIPT_RESOURCE_DECISION_MAKER,
                                                                             this))
            {
                CDecisionMakerTypesFileLoader::UnloadDecisionMaker(iDecisionMakerIndex);
            }
        }

        if (IsThisAMissionScript)
        {
            CTheScripts::MissionCleanUp.RemoveEntityFromList(UniqueID, CLEANUP_DECISION_MAKER);
        }
    }
        return 0;
    case COMMAND_VIEW_INTEGER_VARIABLE:
    case COMMAND_VIEW_FLOAT_VARIABLE:
    case COMMAND_WATCH_INTEGER_VARIABLE:
    case COMMAND_WATCH_FLOAT_VARIABLE:
        GlobalVarIndex = GetIndexOfGlobalVariable();
        ReadTextLabelFromScript(ScriptDebugLabel, 70);
        return 0;
    case COMMAND_BREAKPOINT:
    case COMMAND_WRITE_DEBUG:
        ReadTextLabelFromScript(ScriptDebugLabel, 70);
        return 0;
    case COMMAND_WRITE_DEBUG_WITH_INT:
    case COMMAND_WRITE_DEBUG_WITH_FLOAT:
        ReadTextLabelFromScript(ScriptDebugLabel, 70);
        CollectParameters(1);
        return 0;
    case COMMAND_GET_CHAR_MODEL:
        CollectParameters(1);
        ScriptParams[0] = CPools::GetPedPool().GetAt(ScriptParams[0])->GetModelIndex();
        StoreParameters(1);
        return 0;
    case COMMAND_IS_CHAR_TOUCHING_ANY_OBJECT:
        return 0;
    case COMMAND_TASK_AIM_GUN_AT_COORD:
    {
        CollectParameters(5);
        const int iPedID = ScriptParams[0];
        NewX = *(float *)&ScriptParams[1];
        NewY = *(float *)&ScriptParams[2];
        NewZ = *(float *)&ScriptParams[3];

        CVector vecAimTarget(NewX, NewY, NewZ);
        pTask = new CTaskSimpleGunControl(NULL, &vecAimTarget, NULL, FTASK_AIM, 500, ScriptParams[4]);

        GivePedScriptedTask(iPedID, pTask, CurrCommand);
    }
        return 0;
    case COMMAND_TASK_SHOOT_AT_COORD:
    {
        CollectParameters(5);
        const int iPedID = ScriptParams[0];

        TempCoors.x = *(float *)&ScriptParams[1];
        TempCoors.y = *(float *)&ScriptParams[2];
        TempCoors.z = *(float *)&ScriptParams[3];

        pTask = NULL;

        if (-1 != iPedID)
        {
            pPed = CPools::GetPedPool().GetAt(iPedID);
            if (CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), WEAPONSKILL_STD)->m_nFlags &
                WEAPONINFO_THROW)
            {
                pTask = new CTaskSimpleThrowControl(NULL, &TempCoors);
            }
        }

        if (!pTask)
        {
            pTask = new CTaskSimpleGunControl(NULL, &TempCoors, NULL, FTASK_FIRE_RANDOM_BURSTS, 5, ScriptParams[4]);
        }
        GivePedScriptedTask(iPedID, pTask, CurrCommand);
    }
        return 0;
    case COMMAND_CREATE_FX_SYSTEM_ON_CHAR:
    {
        Char FXName[32];
        FxSystem_c *pNewFxSystem = NULL;

        ReadTextLabelFromScript(FXName, 32);

        CollectParameters(5);

        FXSystemIndex = CTheScripts::GetActualScriptThingIndex(CollectNextParameterWithoutIncreasingPC(),
                                                               SCRIPT_THING_EFFECT_SYSTEM);

        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);

        NewX = *(float *)&ScriptParams[1];
        NewY = *(float *)&ScriptParams[2];
        NewZ = *(float *)&ScriptParams[3];

        if (NewZ <= FIND_GROUND_Z_BELOW)
        {
            NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
        }

        RwV3d FXPosition;
        FXPosition.x = NewX;
        FXPosition.y = NewY;
        FXPosition.z = NewZ;

        if (!pPed->GetRwObject())
        {
            pPed->CreateRwObject();
        }
        RwMatrix *pParentMat = pPed->GetRwMatrix();

        if (pParentMat)
        {
            pNewFxSystem = g_fxMan.CreateFxSystem(FXName, &FXPosition, pParentMat, ScriptParams[4] != 0);
        }

        if (pNewFxSystem)
        {
            ScriptParams[0] = CTheScripts::AddScriptEffectSystem(pNewFxSystem);
            if (IsThisAMissionScript)
            {
                CTheScripts::MissionCleanUp.AddEntityToList(ScriptParams[0], CLEANUP_EFFECT_SYSTEM);
            }
        }
        else
        {
            ScriptParams[0] = -1;
        }
        StoreParameters(1);
    }
        return 0;
    case COMMAND_CREATE_FX_SYSTEM_ON_CHAR_WITH_DIRECTION:
    {
        Char FXName[32];
        FxSystem_c *pNewFxSystem = NULL;
        RwMatrix EffectOrientationMatrix;

        ReadTextLabelFromScript(FXName, 32);

        CollectParameters(8);

        FXSystemIndex = CTheScripts::GetActualScriptThingIndex(CollectNextParameterWithoutIncreasingPC(),
                                                               SCRIPT_THING_EFFECT_SYSTEM);

        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);

        NewX = *(float *)&ScriptParams[1];
        NewY = *(float *)&ScriptParams[2];
        NewZ = *(float *)&ScriptParams[3];

        if (NewZ <= FIND_GROUND_Z_BELOW)
        {
            NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
        }

        CVector PositionVector(NewX, NewY, NewZ);

        DirX = *(float *)&ScriptParams[4];
        DirY = *(float *)&ScriptParams[5];
        DirZ = *(float *)&ScriptParams[6];

        CVector DirectionVector(DirX, DirY, DirZ);
        g_fx.CreateMatFromVec(&EffectOrientationMatrix, &PositionVector, &DirectionVector);

        if (pPed->GetRwObject() == NULL)
        {
            pPed->CreateRwObject();
        }
        RwMatrix *pParentMat = pPed->GetRwMatrix();

        if (pParentMat)
        {
            pNewFxSystem = g_fxMan.CreateFxSystem(FXName, &EffectOrientationMatrix, pParentMat, ScriptParams[7] != 0);
        }

        if (pNewFxSystem)
        {
            ScriptParams[0] = CTheScripts::AddScriptEffectSystem(pNewFxSystem);
            if (IsThisAMissionScript)
            {
                CTheScripts::MissionCleanUp.AddEntityToList(ScriptParams[0], CLEANUP_EFFECT_SYSTEM);
            }
        }
        else
        {
            ScriptParams[0] = -1;
        }
        StoreParameters(1);
    }
        return 0;
    case COMMAND_CREATE_FX_SYSTEM_ON_CAR:
    {
        Char FXName[32];
        FxSystem_c *pNewFxSystem = NULL;

        ReadTextLabelFromScript(FXName, 32);

        CollectParameters(5);

        FXSystemIndex = CTheScripts::GetActualScriptThingIndex(CollectNextParameterWithoutIncreasingPC(),
                                                               SCRIPT_THING_EFFECT_SYSTEM);

        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);

        NewX = *(float *)&ScriptParams[1];
        NewY = *(float *)&ScriptParams[2];
        NewZ = *(float *)&ScriptParams[3];

        if (NewZ <= FIND_GROUND_Z_BELOW)
        {
            NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
        }

        RwV3d FXPosition;
        FXPosition.x = NewX;
        FXPosition.y = NewY;
        FXPosition.z = NewZ;

        if (!pVehicle->GetRwObject())
        {
            pVehicle->CreateRwObject();
        }
        RwMatrix *pParentMat = pVehicle->GetRwMatrix();

        if (pParentMat)
        {
            pNewFxSystem = g_fxMan.CreateFxSystem(FXName, &FXPosition, pParentMat, ScriptParams[4] != 0);
        }

        if (pNewFxSystem)
        {
            ScriptParams[0] = CTheScripts::AddScriptEffectSystem(pNewFxSystem);
            if (IsThisAMissionScript)
            {
                CTheScripts::MissionCleanUp.AddEntityToList(ScriptParams[0], CLEANUP_EFFECT_SYSTEM);
            }
        }
        else
        {
            ScriptParams[0] = -1;
        }
        StoreParameters(1);
    }
        return 0;
    case COMMAND_CREATE_FX_SYSTEM_ON_CAR_WITH_DIRECTION:
    {
        Char FXName[32];
        FxSystem_c *pNewFxSystem = NULL;
        RwMatrix EffectOrientationMatrix;

        ReadTextLabelFromScript(FXName, 32);

        CollectParameters(8);

        FXSystemIndex = CTheScripts::GetActualScriptThingIndex(CollectNextParameterWithoutIncreasingPC(),
                                                               SCRIPT_THING_EFFECT_SYSTEM);

        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);

        NewX = *(float *)&ScriptParams[1];
        NewY = *(float *)&ScriptParams[2];
        NewZ = *(float *)&ScriptParams[3];

        if (NewZ <= FIND_GROUND_Z_BELOW)
        {
            NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
        }

        CVector PositionVector(NewX, NewY, NewZ);

        DirX = *(float *)&ScriptParams[4];
        DirY = *(float *)&ScriptParams[5];
        DirZ = *(float *)&ScriptParams[6];

        CVector DirectionVector(DirX, DirY, DirZ);
        g_fx.CreateMatFromVec(&EffectOrientationMatrix, &PositionVector, &DirectionVector);

        if (pVehicle->GetRwObject() == NULL)
        {
            pVehicle->CreateRwObject();
        }
        RwMatrix *pParentMat = pVehicle->GetRwMatrix();

        if (pParentMat)
        {
            pNewFxSystem = g_fxMan.CreateFxSystem(FXName, &EffectOrientationMatrix, pParentMat, ScriptParams[7] != 0);
        }

        if (pNewFxSystem)
        {
            ScriptParams[0] = CTheScripts::AddScriptEffectSystem(pNewFxSystem);
            if (IsThisAMissionScript)
            {
                CTheScripts::MissionCleanUp.AddEntityToList(ScriptParams[0], CLEANUP_EFFECT_SYSTEM);
            }
        }
        else
        {
            ScriptParams[0] = -1;
        }
        StoreParameters(1);
    }
        return 0;
    case COMMAND_CREATE_FX_SYSTEM_ON_OBJECT:
    {
        Char FXName[32];
        FxSystem_c *pNewFxSystem = NULL;

        ReadTextLabelFromScript(FXName, 32);

        CollectParameters(5);

        FXSystemIndex = CTheScripts::GetActualScriptThingIndex(CollectNextParameterWithoutIncreasingPC(),
                                                               SCRIPT_THING_EFFECT_SYSTEM);

        pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);

        NewX = *(float *)&ScriptParams[1];
        NewY = *(float *)&ScriptParams[2];
        NewZ = *(float *)&ScriptParams[3];

        if (NewZ <= FIND_GROUND_Z_BELOW)
        {
            NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
        }

        RwV3d FXPosition;
        FXPosition.x = NewX;
        FXPosition.y = NewY;
        FXPosition.z = NewZ;

        if (!pObj->GetRwObject())
        {
            pObj->CreateRwObject();
        }
        RwMatrix *pParentMat = pObj->GetRwMatrix();

        if (pParentMat)
        {
            pNewFxSystem = g_fxMan.CreateFxSystem(FXName, &FXPosition, pParentMat, ScriptParams[4] != 0);
        }

        if (pNewFxSystem)
        {
            ScriptParams[0] = CTheScripts::AddScriptEffectSystem(pNewFxSystem);
            if (IsThisAMissionScript)
            {
                CTheScripts::MissionCleanUp.AddEntityToList(ScriptParams[0], CLEANUP_EFFECT_SYSTEM);
            }
        }
        else
        {
            ScriptParams[0] = -1;
        }
        StoreParameters(1);
    }
        return 0;
    case COMMAND_CREATE_FX_SYSTEM_ON_OBJECT_WITH_DIRECTION:
    {
        Char FXName[32];
        FxSystem_c *pNewFxSystem = NULL;
        RwMatrix EffectOrientationMatrix;

        ReadTextLabelFromScript(FXName, 32);

        CollectParameters(8);

        FXSystemIndex = CTheScripts::GetActualScriptThingIndex(CollectNextParameterWithoutIncreasingPC(),
                                                               SCRIPT_THING_EFFECT_SYSTEM);

        pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);

        NewX = *(float *)&ScriptParams[1];
        NewY = *(float *)&ScriptParams[2];
        NewZ = *(float *)&ScriptParams[3];

        if (NewZ <= FIND_GROUND_Z_BELOW)
        {
            NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
        }

        CVector PositionVector(NewX, NewY, NewZ);

        DirX = *(float *)&ScriptParams[4];
        DirY = *(float *)&ScriptParams[5];
        DirZ = *(float *)&ScriptParams[6];

        CVector DirectionVector(DirX, DirY, DirZ);
        g_fx.CreateMatFromVec(&EffectOrientationMatrix, &PositionVector, &DirectionVector);

        if (pObj->GetRwObject() == NULL)
        {
            pObj->CreateRwObject();
        }
        RwMatrix *pParentMat = pObj->GetRwMatrix();

        if (pParentMat)
        {
            pNewFxSystem = g_fxMan.CreateFxSystem(FXName, &EffectOrientationMatrix, pParentMat, ScriptParams[7] != 0);
        }

        if (pNewFxSystem)
        {
            ScriptParams[0] = CTheScripts::AddScriptEffectSystem(pNewFxSystem);
            if (IsThisAMissionScript)
            {
                CTheScripts::MissionCleanUp.AddEntityToList(ScriptParams[0], CLEANUP_EFFECT_SYSTEM);
            }
        }
        else
        {
            ScriptParams[0] = -1;
        }
        StoreParameters(1);
    }
        return 0;
    case COMMAND_ADD_QUEUED_DIALOGUE:
    case COMMAND_IS_DIALOGUE_FINISHED:
    case COMMAND_IS_DIALOGUE_PLAYING:
        return 0;
    case COMMAND_TASK_DESTROY_CAR:
    {
        CollectParameters(2);
        const int iPedID = ScriptParams[0];
        const int iVehicleID = ScriptParams[1];

        pVehicle = CPools::GetVehiclePool().GetAt(iVehicleID);
        pTask = new CTaskComplexDestroyCar(pVehicle, 0, 0, 0);

        GivePedScriptedTask(iPedID, pTask, CurrCommand);
    }
        return 0;
    // [CASES 1600-1650 END]
    // [CASES 1651-1699 BEGIN]
    case COMMAND_TASK_DIVE_AND_GET_UP:
        CollectParameters(4);
        {
            const int iPedID = ScriptParams[0];
            NewX = *(float *)&ScriptParams[1];
            NewY = *(float *)&ScriptParams[2];
            CVector vecDive(NewX, NewY, 0.0f);
            vecDive.Normalise();
            pTask = new CTaskComplexEvasiveDiveAndGetUp(NULL, ScriptParams[3], vecDive, true);
            GivePedScriptedTask(iPedID, pTask, COMMAND_TASK_DIVE_AND_GET_UP);
        }
        return 0;
    case COMMAND_CUSTOM_PLATE_FOR_NEXT_CAR:
    {
        Char CustomPlateString[9];
        CBaseModelInfo *pModelInfo;
        CVehicleModelInfo *pVehicleModelInfo;

        CollectParameters(1);

        ReadTextLabelFromScript(CustomPlateString, 9);

        for (loop = 0; loop < 8; loop++)
        {
            if ((CustomPlateString[loop] == '_') || (CustomPlateString[loop] == 0))
            {
                CustomPlateString[loop] = ' ';
            }
        }

        CustomPlateString[8] = 0;

        pModelInfo = CModelInfo::GetModelInfo(ScriptParams[0]);

        if (pModelInfo)
        {
            if (pModelInfo->GetModelType() == MI_TYPE_VEHICLE)
            {
                pVehicleModelInfo = (CVehicleModelInfo *)pModelInfo;
                if (pVehicleModelInfo->CustomCarPlatingAvailable())
                {
                    pVehicleModelInfo->SetCustomCarPlateText(CustomPlateString);
                }
            }
        }
    }
        return 0;
    case COMMAND_CREATE_PED_GENERATOR_AT_ATTRACTOR:
        return 0;
    case COMMAND_TASK_SHUFFLE_TO_NEXT_CAR_SEAT:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[1]);
        pTask = new CTaskComplexShuffleSeats(pVehicle);
        GivePedScriptedTask(ScriptParams[0], pTask, COMMAND_TASK_SHUFFLE_TO_NEXT_CAR_SEAT);
        return 0;
    case COMMAND_TASK_CHAT_WITH_CHAR:
        CollectParameters(4);
        {
            const int iPedID = ScriptParams[0];
            const int iOtherPedID = ScriptParams[1];
            const bool bIsLeader = (ScriptParams[2] != 0);
            const bool bRepeat = (ScriptParams[3] != 0);

            CPed *pOtherPed = CPools::GetPedPool().GetAt(iOtherPedID);

            int32 numLoops = 4;
            if (bRepeat)
            {
                numLoops = -1;
            }

            pTask = new CTaskComplexPartnerChat("COMMAND_TASK_CHAT_WITH_CHAR", pOtherPed, bIsLeader, 0.5f, numLoops,
                                                true, true, CVector(0.0f, 0.0f, 0.0f));
            GivePedScriptedTask(iPedID, pTask, COMMAND_TASK_CHAT_WITH_CHAR);
        }
        return 0;
    case COMMAND_GET_CHAR_AT_SCRIPTED_ATTRACTOR:
        return 0;
    case COMMAND_ATTACH_CAMERA_TO_VEHICLE:
        CollectParameters(9);
        {
            const int iVehicleID = ScriptParams[0];
            CVector Offset;
            CVector LookAt;
            float Tilt;
            int16 iSwitchMode = ScriptParams[8];

            Offset = CVector(*(float *)&ScriptParams[1], *(float *)&ScriptParams[2], *(float *)&ScriptParams[3]);
            LookAt = CVector(*(float *)&ScriptParams[4], *(float *)&ScriptParams[5], *(float *)&ScriptParams[6]);
            Tilt = *(float *)&ScriptParams[7];

            TheCamera.TakeControlAttachToEntity(NULL, CPools::GetVehiclePool().GetAt(iVehicleID), Offset, LookAt, Tilt,
                                                iSwitchMode, 1);
        }
        return 0;
    case COMMAND_ATTACH_CAMERA_TO_VEHICLE_LOOK_AT_VEHICLE:
        CollectParameters(7);
        {
            const int iVehicleID = ScriptParams[0];
            const int iVehicleID2 = ScriptParams[4];
            CVector Offset;
            CVector LookAt;
            float Tilt;
            int16 iSwitchMode = ScriptParams[6];

            Offset = CVector(*(float *)&ScriptParams[1], *(float *)&ScriptParams[2], *(float *)&ScriptParams[3]);
            Tilt = *(float *)&ScriptParams[5];

            pVehicle = CPools::GetVehiclePool().GetAt(iVehicleID);
            TheCamera.TakeControlAttachToEntity(CPools::GetVehiclePool().GetAt(iVehicleID2), pVehicle, Offset, LookAt,
                                                Tilt, iSwitchMode, 1);
        }
        return 0;
    case COMMAND_ATTACH_CAMERA_TO_VEHICLE_LOOK_AT_CHAR:
        CollectParameters(7);
        {
            const int iVehicleID = ScriptParams[0];
            const int iCharID = ScriptParams[4];
            CVector Offset;
            CVector LookAt;
            float Tilt;
            int16 iSwitchMode = ScriptParams[6];

            Offset = CVector(*(float *)&ScriptParams[1], *(float *)&ScriptParams[2], *(float *)&ScriptParams[3]);
            Tilt = *(float *)&ScriptParams[5];

            pVehicle = CPools::GetVehiclePool().GetAt(iVehicleID);
            TheCamera.TakeControlAttachToEntity(CPools::GetPedPool().GetAt(iCharID), pVehicle, Offset, LookAt, Tilt,
                                                iSwitchMode, 1);
        }
        return 0;
    case COMMAND_ATTACH_CAMERA_TO_CHAR:
        CollectParameters(9);
        {
            const int iCharID = ScriptParams[0];
            CVector Offset;
            CVector LookAt;
            float Tilt;
            int16 iSwitchMode = ScriptParams[8];

            Offset = CVector(*(float *)&ScriptParams[1], *(float *)&ScriptParams[2], *(float *)&ScriptParams[3]);
            LookAt = CVector(*(float *)&ScriptParams[4], *(float *)&ScriptParams[5], *(float *)&ScriptParams[6]);
            Tilt = *(float *)&ScriptParams[7];

            TheCamera.TakeControlAttachToEntity(NULL, CPools::GetPedPool().GetAt(iCharID), Offset, LookAt, Tilt,
                                                iSwitchMode, 1);
        }
        return 0;
    case COMMAND_ATTACH_CAMERA_TO_CHAR_LOOK_AT_VEHICLE:
        CollectParameters(7);
        {
            const int iCharID = ScriptParams[0];
            const int iVehicleID = ScriptParams[4];
            CVector Offset;
            CVector LookAt;
            float Tilt;
            int16 iSwitchMode = ScriptParams[6];

            Offset = CVector(*(float *)&ScriptParams[1], *(float *)&ScriptParams[2], *(float *)&ScriptParams[3]);
            Tilt = *(float *)&ScriptParams[5];

            TheCamera.TakeControlAttachToEntity(CPools::GetVehiclePool().GetAt(iVehicleID),
                                                CPools::GetPedPool().GetAt(iCharID), Offset, LookAt, Tilt, iSwitchMode,
                                                1);
        }
        return 0;
    case COMMAND_ATTACH_CAMERA_TO_CHAR_LOOK_AT_CHAR:
        CollectParameters(7);
        {
            const int iCharID = ScriptParams[0];
            const int iCharID2 = ScriptParams[4];
            CVector Offset;
            CVector LookAt;
            float Tilt;
            int16 iSwitchMode = ScriptParams[6];

            Offset = CVector(*(float *)&ScriptParams[1], *(float *)&ScriptParams[2], *(float *)&ScriptParams[3]);
            Tilt = *(float *)&ScriptParams[5];

            TheCamera.TakeControlAttachToEntity(CPools::GetPedPool().GetAt(iCharID2),
                                                CPools::GetPedPool().GetAt(iCharID), Offset, LookAt, Tilt, iSwitchMode,
                                                1);
        }
        return 0;
    case COMMAND_FORCE_CAR_LIGHTS:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);

        pVehicle->OverrideLights = ScriptParams[1];
        return 0;
    case COMMAND_ADD_PEDTYPE_AS_ATTRACTOR_USER:
        CollectParameters(2);
        {
            const int iAttractorID = CTheScripts::GetActualScriptThingIndex(ScriptParams[0], SCRIPT_THING_2D_EFFECT);

            if ((iAttractorID >= 0) && (iAttractorID < CScripted2dEffects::MAX_NUM_SCRIPTED_EFFECTS))
            {
                const int iPedType = ScriptParams[1];
                CScripted2dEffects::ms_userLists[iAttractorID].AddUserByType(iPedType);
            }
        }
        return 0;
    case COMMAND_ATTACH_OBJECT_TO_CAR:
        CollectParameters(8);
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[1]);
        TempCoors.x = *(float *)&ScriptParams[2];
        TempCoors.y = *(float *)&ScriptParams[3];
        TempCoors.z = *(float *)&ScriptParams[4];
        TempVec.x = *(float *)&ScriptParams[5] * PI / 180.0f;
        TempVec.y = *(float *)&ScriptParams[6] * PI / 180.0f;
        TempVec.z = *(float *)&ScriptParams[7] * PI / 180.0f;
        pObj->AttachEntityToEntity(pVehicle, TempCoors, TempVec);
        return 0;
    case COMMAND_DETACH_OBJECT:
        CollectParameters(5);
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
        TempVec.x = *(float *)&ScriptParams[1];
        TempVec.y = *(float *)&ScriptParams[2];
        TempVec.z = *(float *)&ScriptParams[3];
        if (pObj)
        {
            if (pObj->m_pAttachToEntity)
            {
                if (ScriptParams[4])
                {
                    pObj->DettachEntityFromEntity(TempVec.x * PI / 180.0f, -TempVec.y * PI / 180.0f, TempVec.z, true);
                }
                else
                {
                    pObj->DettachEntityFromEntity(TempVec.x * PI / 180.0f, -TempVec.y * PI / 180.0f, TempVec.z, false);
                }
            }
        }
        return 0;
    case COMMAND_ATTACH_CAR_TO_CAR:
        CollectParameters(8);
        pSecondVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[1]);
        TempCoors.x = *(float *)&ScriptParams[2];
        TempCoors.y = *(float *)&ScriptParams[3];
        TempCoors.z = *(float *)&ScriptParams[4];
        TempVec.x = *(float *)&ScriptParams[5] * PI / 180.0f;
        TempVec.y = *(float *)&ScriptParams[6] * PI / 180.0f;
        TempVec.z = *(float *)&ScriptParams[7] * PI / 180.0f;
        // an x offset of -1000: attach where the car already is (no offset or rotation)
        if (TempCoors.x <= -999.9f)
        {
            pSecondVehicle->AttachEntityToEntity(pVehicle, (CVector *)NULL, (RtQuat *)NULL);
        }
        else
        {
            pSecondVehicle->AttachEntityToEntity(pVehicle, TempCoors, TempVec);
        }
        return 0;
    case COMMAND_DETACH_CAR:
        CollectParameters(5);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        TempVec.x = *(float *)&ScriptParams[1];
        TempVec.y = *(float *)&ScriptParams[2];
        TempVec.z = *(float *)&ScriptParams[3];
        if (pVehicle)
        {
            if (pVehicle->m_pAttachToEntity)
            {
                if (ScriptParams[4])
                {
                    pVehicle->DettachEntityFromEntity(TempVec.x * PI / 180.0f, -TempVec.y * PI / 180.0f, TempVec.z,
                                                      true);
                }
                else
                {
                    pVehicle->DettachEntityFromEntity(TempVec.x * PI / 180.0f, -TempVec.y * PI / 180.0f, TempVec.z,
                                                      false);
                }
            }
        }
        return 0;
    case COMMAND_IS_OBJECT_ATTACHED:
        CollectParameters(1);
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
        LatestCmpFlagResult = FALSE;
        if (pObj)
        {
            if (pObj->m_pAttachToEntity)
            {
                LatestCmpFlagResult = TRUE;
            }
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_IS_VEHICLE_ATTACHED:
        CollectParameters(1);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        LatestCmpFlagResult = FALSE;
        if (pVehicle)
        {
            if (pVehicle->m_pAttachToEntity)
            {
                LatestCmpFlagResult = TRUE;
            }
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_CLEAR_CHAR_TASKS:
    {
        CollectParameters(1);
        const int iPedID = ScriptParams[0];
        pPed = CPools::GetPedPool().GetAt(iPedID);
        pPed->GetPedIntelligence()->ClearTasks(true, true);
    }
        return 0;
    case COMMAND_TASK_TOGGLE_PED_THREAT_SCANNER:
        CollectParameters(4);
        {
            const int iPedID = ScriptParams[0];

            if (iPedID != -1)
            {
                pPed = CPools::GetPedPool().GetAt(iPedID);
                CTaskSimpleTogglePedThreatScanner task(ScriptParams[1], ScriptParams[2], ScriptParams[3]);
                task.ProcessPed(pPed);
            }
            else
            {
                pTask = new CTaskSimpleTogglePedThreatScanner(ScriptParams[1], ScriptParams[2], ScriptParams[3]);
                CTaskSequences::ms_taskSequence[CTaskSequences::ms_iActiveSequence].AddTask(pTask);
            }
        }
        return 0;
    case COMMAND_POP_CAR_DOOR:
        CollectParameters(3);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        {
            const eDoors iDoor = (eDoors)ScriptParams[1];
            const bool bState = (ScriptParams[2] != 0);

            int32 iDoorIndex = CDamageManager::GetCarNodeIndexFromDoor(iDoor);

            ((CAutomobile *)pVehicle)->PopDoor(iDoorIndex, iDoor, bState);
        }
        return 0;
    case COMMAND_FIX_CAR_DOOR:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        {
            const eDoors iDoor = (eDoors)ScriptParams[1];

            int32 iDoorIndex = CDamageManager::GetCarNodeIndexFromDoor(iDoor);

            ((CAutomobile *)pVehicle)->FixDoor(iDoorIndex, iDoor);
        }
        return 0;
    case COMMAND_TASK_EVERYONE_LEAVE_CAR:
        CollectParameters(1);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);

        if (pVehicle->pDriver)
        {
            pTask = new CTaskComplexLeaveAnyCar(0, true, false);
            const int iPedID = CPools::GetPedPool().GetIndex(pVehicle->pDriver);
            GivePedScriptedTask(iPedID, pTask, COMMAND_TASK_EVERYONE_LEAVE_CAR);
        }

        for (loop = 0; loop < pVehicle->m_nMaxPassengers; loop++)
        {
            if (pVehicle->pPassengers[loop])
            {
                // the DWARF has the random range as -250..250; arm64 adds it to (loop + 1) * 500 before the task is
                // allocated, so the sum is iDelay's initialiser (the factor is a guess)
                const int iDelay = (loop + 1) * 500 + CGeneral::GetRandomNumberInRange(-250, 250);
                pTask = new CTaskComplexLeaveAnyCar(iDelay, true, false);
                const int iPedID = CPools::GetPedPool().GetIndex(pVehicle->pPassengers[loop]);
                GivePedScriptedTask(iPedID, pTask, COMMAND_TASK_EVERYONE_LEAVE_CAR);
            }
        }
        return 0;
    case COMMAND_IS_PLAYER_TARGETTING_ANYTHING:
        CollectParameters(1);
        pPlayer = &CWorld::Players[ScriptParams[0]];
        LatestCmpFlagResult = FALSE;
        if (pPlayer->pPed->GetWeaponLockOnTarget())
        {
            LatestCmpFlagResult = TRUE;
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_GET_ACTIVE_CAMERA_COORDINATES:
        *(float *)&ScriptParams[0] = TheCamera.Cams[TheCamera.ActiveCam].Source.x;
        *(float *)&ScriptParams[1] = TheCamera.Cams[TheCamera.ActiveCam].Source.y;
        *(float *)&ScriptParams[2] = TheCamera.Cams[TheCamera.ActiveCam].Source.z;
        StoreParameters(3);
        return 0;
    case COMMAND_GET_ACTIVE_CAMERA_POINT_AT:
        temp_float = TheCamera.Cams[TheCamera.ActiveCam].Source.x + TheCamera.Cams[TheCamera.ActiveCam].Front.x;
        *(float *)&ScriptParams[0] = temp_float;
        temp_float = TheCamera.Cams[TheCamera.ActiveCam].Source.y + TheCamera.Cams[TheCamera.ActiveCam].Front.y;
        *(float *)&ScriptParams[1] = temp_float;
        temp_float = TheCamera.Cams[TheCamera.ActiveCam].Source.z + TheCamera.Cams[TheCamera.ActiveCam].Front.z;
        *(float *)&ScriptParams[2] = temp_float;
        StoreParameters(3);
        return 0;
    case COMMAND_GET_CLOSEST_BUYABLE_OBJECT_TO_PLAYER:
        return 0;
    case COMMAND_POP_CAR_PANEL:
        CollectParameters(3);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        {
            const ePanels iPanel = (ePanels)ScriptParams[1];
            const bool bState = (ScriptParams[2] != 0);

            int32 iPanelIndex = CDamageManager::GetCarNodeIndexFromPanel(iPanel);
            ((CAutomobile *)pVehicle)->PopPanel(iPanelIndex, iPanel, bState);
        }
        return 0;
    case COMMAND_FIX_CAR_PANEL:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        {
            const ePanels iPanel = (ePanels)ScriptParams[1];

            int32 iPanelIndex = CDamageManager::GetCarNodeIndexFromPanel(iPanel);
            ((CAutomobile *)pVehicle)->FixPanel(iPanelIndex, iPanel);
        }
        return 0;
    case COMMAND_FIX_CAR_TYRE:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        {
            const eWheels iWheel = (eWheels)ScriptParams[1];

            ((CAutomobile *)pVehicle)->FixTyre(iWheel);
        }
        return 0;
    case COMMAND_ATTACH_OBJECT_TO_OBJECT:
        CollectParameters(8);
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
        pSecondObj = CPools::GetObjectPool().GetAt(ScriptParams[1]);
        TempCoors.x = *(float *)&ScriptParams[2];
        TempCoors.y = *(float *)&ScriptParams[3];
        TempCoors.z = *(float *)&ScriptParams[4];
        TempVec.x = *(float *)&ScriptParams[5] * PI / 180.0f;
        TempVec.y = *(float *)&ScriptParams[6] * PI / 180.0f;
        TempVec.z = *(float *)&ScriptParams[7] * PI / 180.0f;
        pObj->AttachEntityToEntity(pSecondObj, TempCoors, TempVec);
        return 0;
    case COMMAND_ATTACH_OBJECT_TO_CHAR:
        CollectParameters(8);
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[1]);
        TempCoors.x = *(float *)&ScriptParams[2];
        TempCoors.y = *(float *)&ScriptParams[3];
        TempCoors.z = *(float *)&ScriptParams[4];
        TempVec.x = *(float *)&ScriptParams[5] * PI / 180.0f;
        TempVec.y = *(float *)&ScriptParams[6] * PI / 180.0f;
        TempVec.z = *(float *)&ScriptParams[7] * PI / 180.0f;
        pObj->AttachEntityToEntity(pPed, TempCoors, TempVec);
        return 0;
    case COMMAND_ATTACH_CAMERA_TO_OBJECT:
    case COMMAND_ATTACH_CAMERA_TO_OBJECT_LOOK_AT_VEHICLE:
    case COMMAND_ATTACH_CAMERA_TO_OBJECT_LOOK_AT_CHAR:
    case COMMAND_ATTACH_CAMERA_TO_OBJECT_LOOK_AT_OBJECT:
    case COMMAND_ATTACH_CAMERA_TO_CHAR_LOOK_AT_OBJECT:
    case COMMAND_ATTACH_CAMERA_TO_VEHICLE_LOOK_AT_OBJECT:
        return 0;
    case COMMAND_GET_CAR_SPEED_VECTOR:
        CollectParameters(1);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);

        NewCoors = pVehicle->m_vecMoveSpeed;
        NewCoors *= 50.0f;

        *(float *)&ScriptParams[0] = NewCoors.x;
        *(float *)&ScriptParams[1] = NewCoors.y;
        *(float *)&ScriptParams[2] = NewCoors.z;
        StoreParameters(3);
        return 0;
    case COMMAND_GET_CAR_MASS:
        CollectParameters(1);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        *(float *)&ScriptParams[0] = pVehicle->GetMass();
        StoreParameters(1);
        return 0;
        // [CASES 1651-1699 END]
    }
    return -1;
}

Int8 CRunningScript::ProcessCommands1700To1799(Int32 CurrCommand)
{
    Bool8 LatestCmpFlagResult;

    CPed *pPed, *pSecondPed;
    CVehicle *pVehicle;

    CVehicleModelInfo *pVehicleModelInfo;
    CAtomicModelInfo *pUpgradeInfo;
    uint32 UpgradeID;
    Int32 otherModelId;

    CPlayerInfo *pPlayer;

    CPedGroup *pPedGroup;

    CVector TempCoors;
    CVector TempVec;
    CVector NewCoors;
    CVector CharPos, Diff;

    float temp_float;

    Int32 SearchLightIndex, ActualIndex, CheckpointIndex;
    float SourceX, SourceY, SourceZ;
    float PointAtX, PointAtY, PointAtZ;
    float Radius, SourceRadius, RadiusSqr, fSize;

    Int32 BlipIndex;

    Char TextString16[18];

    float NewX, NewY, NewZ;

    float NewHeading;
    Int32 PedPoolIndex;

    Int32 *pGlobalVar;
    Int32 *pLocalVar;

    float MinX, MinY;
    float MaxX, MaxY;

    Int32 ModelIndex, ArrayIndex;

    float HeadingLimit, VerticalLimit;
    CTask *pTask;

    CTrain *pTrainEngine, *pTrainCaboose;

    CNodeAddress ResultNode;
    CRect TempRect;

    Int32 TempID;

    switch (CurrCommand)
    {
    // [CASES 1700-1750 BEGIN]
    case COMMAND_TASK_KILL_THREATS_ON_FOOT_WHILE_DUCKING:
        return 0;
    case COMMAND_TASK_DIVE_FROM_ATTACHMENT_AND_GET_UP:
    {
        CollectParameters(2);

        const int iPedID = ScriptParams[0];
        const int iDownTime = ScriptParams[1];

        pTask = new CTaskComplexDiveFromAttachedEntityAndGetUp(iDownTime);

        GivePedScriptedTask(iPedID, pTask, CurrCommand);
        return 0;
    }
    case COMMAND_TASK_PLAY_ANIM_WITH_VELOCITY_EXTRACTION:
        return 0;
    case COMMAND_ATTACH_CHAR_TO_BIKE:
        CollectParameters(9);

        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);

        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[1]);

        NewX = *(float *)&ScriptParams[2];
        NewY = *(float *)&ScriptParams[3];
        NewZ = *(float *)&ScriptParams[4];

        HeadingLimit = *(float *)&ScriptParams[6] * PI / 180.0f;
        VerticalLimit = *(float *)&ScriptParams[7] * PI / 180.0f;

        pPed->AttachPedToBike(pVehicle, CVector(NewX, NewY, NewZ), (UInt16)ScriptParams[5], HeadingLimit, VerticalLimit,
                              (eWeaponType)ScriptParams[8]);
        return 0;
    case COMMAND_TASK_GOTO_CHAR_OFFSET:
    {
        CollectParameters(5);
        const int iPedID = ScriptParams[0];
        const int iOtherPedID = ScriptParams[1];
        const int iMaxSeekTime = ScriptParams[2];
        const float fSeekRadius = *(float *)&ScriptParams[3];
        const float fSeekAngle = *(float *)&ScriptParams[4] * PI / 180.0f;

        CPed *pOtherPed = CPools::GetPedPool().GetAt(iOtherPedID);

        if (iMaxSeekTime < 0)
        {
            pTask = new TTaskComplexSeekEntityRadiusAngleOffset(pOtherPed, 50000, 1000, 1.0f, 2.0f, 2.0f, true, true);
        }
        else
        {
            pTask = new TTaskComplexSeekEntityRadiusAngleOffset(pOtherPed, iMaxSeekTime, 1000, 1.0f, 2.0f, 2.0f, true,
                                                                true);
        }

        CEntitySeekPosCalculatorRadiusAngleOffset seekPosCalculator(fSeekRadius, fSeekAngle);
        ((TTaskComplexSeekEntityRadiusAngleOffset *)pTask)->SetEntitySeekPosCalculator(seekPosCalculator);

        // the move state a SET_NEXT_DESIRED_MOVE_STATE chose for this task, then back to running for the next one
        ((TTaskComplexSeekEntityRadiusAngleOffset *)pTask)->SetMoveState(CPedIntelligence::ms_iDesiredMoveState);
        CPedIntelligence::ms_iDesiredMoveState = PEDMOVE_RUN;

        GivePedScriptedTask(iPedID, pTask, CurrCommand);
        return 0;
    }
    case COMMAND_TASK_LOOK_AT_COORD:
    {
        CollectParameters(5);
        const int iPedID = ScriptParams[0];
        NewX = *(float *)&ScriptParams[1];
        NewY = *(float *)&ScriptParams[2];
        NewZ = *(float *)&ScriptParams[3];
        int iLookTime = ScriptParams[4];

        if (iLookTime == -1)
            iLookTime = 20000;
        else if (iLookTime == -2)
            iLookTime = 999999;

        if (iPedID != -1)
        {
            pPed = CPools::GetPedPool().GetAt(iPedID);

            RwV3d offset = {NewX, NewY, NewZ};
            g_ikChainMan.LookAt("COMMAND_TASK_LOOK_AT_COORD", pPed, NULL, iLookTime, -1, &offset, false, 0.25f, 500, 6,
                                true);
        }
        else
        {
            RwV3d offset = {NewX, NewY, NewZ};
            pTask = new CTaskSimpleTriggerLookAt(NULL, iLookTime, -1, offset, true, 0.25f, 1000, 3);
            CTaskSequences::ms_taskSequence[CTaskSequences::ms_iActiveSequence].AddTask(pTask);
        }
        return 0;
    }
    case COMMAND_IS_RECORDING_GOING_ON_FOR_CAR:
        CollectParameters(1);

        UpdateCompareFlag(FALSE);
        return 0;
    case COMMAND_HIDE_CHAR_WEAPON_FOR_SCRIPTED_CUTSCENE:
    {
        CollectParameters(2);
        const int iPedID = ScriptParams[0];
        pPed = CPools::GetPedPool().GetAt(iPedID);

        if (ScriptParams[1])
        {
            pPed->RemoveWeaponForScriptedCutscene();
        }
        else
        {
            pPed->ReplaceWeaponForScriptedCutscene();
            if (pPed->m_nPedFlags.bInVehicle)
            {
                pPed->RemoveWeaponWhenEnteringVehicle(0);
            }
        }
        return 0;
    }
    case COMMAND_GET_CHAR_SPEED:
    {
        CollectParameters(1);

        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);

        if (pPed->m_nPedFlags.bInVehicle)
        {
            pVehicle = pPed->m_pMyVehicle;
        }
        else
        {
            pVehicle = NULL;
        }

        float CharSpeed;

        CharSpeed = (pVehicle == NULL ? (CPhysical *)pPed : (CPhysical *)pVehicle)->m_vecMoveSpeed.Magnitude();

        CharSpeed *= 50.0f;

        *(float *)&ScriptParams[0] = CharSpeed;
        StoreParameters(1);
        return 0;
    }
    case COMMAND_SET_GROUP_DECISION_MAKER:
    {
        CollectParameters(2);

        const int iGroupID = CTheScripts::GetActualScriptThingIndex(ScriptParams[0], SCRIPT_THING_PED_GROUP);

        if ((iGroupID >= 0) && (iGroupID < CPedGroups::MAX_NUM_GROUPS))
        {
            int iDecisionMakerIndex = -1;
            if (ScriptParams[1] != -1)
            {
                iDecisionMakerIndex =
                    CTheScripts::GetActualScriptThingIndex(ScriptParams[1], SCRIPT_THING_DECISION_MAKER);
            }
            CPedGroups::ms_groups[iGroupID].GetGroupIntelligence()->SetGroupDecisionMakerType(iDecisionMakerIndex);
        }
        return 0;
    }
    case COMMAND_LOAD_GROUP_DECISION_MAKER:
    {
        CollectParameters(1);
        const int index = ScriptParams[0];
        char dmName[256];
        CDecisionMakerTypesFileLoader::GetGrpDMName(index, dmName);

        TempID = CollectNextParameterWithoutIncreasingPC();
        ActualIndex = CTheScripts::GetActualScriptThingIndex(TempID, SCRIPT_THING_DECISION_MAKER);

        const int dm = CDecisionMakerTypesFileLoader::LoadDecisionMaker(dmName, 1, IsThisAMissionScript, -1);

        ScriptParams[0] = CTheScripts::GetNewUniqueScriptThingIndex(dm, SCRIPT_THING_DECISION_MAKER);

        StoreParameters(1);

        if (IsThisAMissionScript)
        {
            CTheScripts::MissionCleanUp.AddEntityToList(ScriptParams[0], CLEANUP_DECISION_MAKER);
        }
        return 0;
    }
    case COMMAND_DISABLE_PLAYER_SPRINT:
        CollectParameters(2);

        pPed = CWorld::Players[ScriptParams[0]].pPed;

        if (ScriptParams[1])
        {
            ((CPlayerPed *)pPed)->SetDisablePlayerSprint(true);
        }
        else
        {
            ((CPlayerPed *)pPed)->SetDisablePlayerSprint(false);
        }
        return 0;
    case COMMAND_TASK_SIT_DOWN:
    {
        CollectParameters(2);
        const int iPedID = ScriptParams[0];
        const int iSitTime = ScriptParams[1];

        if (iSitTime == -1)
        {
            pTask = new CTaskComplexSitDownThenIdleThenStandUp(CTaskComplexSitDownThenIdleThenStandUp::ms_iDuration,
                                                               false, false);
        }
        else
        {
            pTask = new CTaskComplexSitDownThenIdleThenStandUp(iSitTime, false, false);
        }

        GivePedScriptedTask(iPedID, pTask, CurrCommand);
        return 0;
    }
    case COMMAND_CREATE_SEARCHLIGHT:
        CollectParameters(8);

        SearchLightIndex = CollectNextParameterWithoutIncreasingPC();

        ActualIndex = CTheScripts::GetActualScriptThingIndex(SearchLightIndex, SCRIPT_THING_SEARCHLIGHT);

        SourceX = *(float *)&ScriptParams[0];
        SourceY = *(float *)&ScriptParams[1];
        SourceZ = *(float *)&ScriptParams[2];

        PointAtX = *(float *)&ScriptParams[3];
        PointAtY = *(float *)&ScriptParams[4];
        PointAtZ = *(float *)&ScriptParams[5];

        Radius = *(float *)&ScriptParams[6];
        SourceRadius = *(float *)&ScriptParams[7];

        ScriptParams[0] = CTheScripts::AddScriptSearchLight(SourceX, SourceY, SourceZ, NULL, PointAtX, PointAtY,
                                                            PointAtZ, Radius, SourceRadius);
        if (IsThisAMissionScript)
        {
            CTheScripts::MissionCleanUp.AddEntityToList(ScriptParams[0], CLEANUP_SEARCHLIGHT);
        }
        StoreParameters(1);
        return 0;
    case COMMAND_DELETE_SEARCHLIGHT:
        CollectParameters(1);

        ActualIndex = CTheScripts::GetActualScriptThingIndex(ScriptParams[0], SCRIPT_THING_SEARCHLIGHT);

        if (ActualIndex >= 0)
        {
            CTheScripts::RemoveScriptSearchLight(ScriptParams[0]);

            if (IsThisAMissionScript)
            {
                CTheScripts::MissionCleanUp.RemoveEntityFromList(ScriptParams[0], CLEANUP_SEARCHLIGHT);
            }
        }
        return 0;
    case COMMAND_DOES_SEARCHLIGHT_EXIST:
        CollectParameters(1);

        ActualIndex = CTheScripts::GetActualScriptThingIndex(ScriptParams[0], SCRIPT_THING_SEARCHLIGHT);

        if (ActualIndex >= 0)
        {
            LatestCmpFlagResult = TRUE;
        }
        else
        {
            LatestCmpFlagResult = FALSE;
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_MOVE_SEARCHLIGHT_BETWEEN_COORDS:
        CollectParameters(8);

        CTheScripts::MoveSearchLightBetweenTwoPoints(ScriptParams[0], *(float *)&ScriptParams[1],
                                                     *(float *)&ScriptParams[2], *(float *)&ScriptParams[3],
                                                     *(float *)&ScriptParams[4], *(float *)&ScriptParams[5],
                                                     *(float *)&ScriptParams[6], *(float *)&ScriptParams[7]);
        return 0;
    case COMMAND_POINT_SEARCHLIGHT_AT_COORD:
        CollectParameters(5);

        CTheScripts::MoveSearchLightToPointAndStop(ScriptParams[0], *(float *)&ScriptParams[1],
                                                   *(float *)&ScriptParams[2], *(float *)&ScriptParams[3],
                                                   *(float *)&ScriptParams[4]);
        return 0;
    case COMMAND_POINT_SEARCHLIGHT_AT_CHAR:
        CollectParameters(3);

        pPed = CPools::GetPedPool().GetAt(ScriptParams[1]);

        CTheScripts::MoveSearchLightToEntity(ScriptParams[0], pPed, *(float *)&ScriptParams[2]);
        return 0;
    case COMMAND_IS_CHAR_IN_SEARCHLIGHT:
        CollectParameters(2);

        pPed = CPools::GetPedPool().GetAt(ScriptParams[1]);

        if (CTheScripts::IsEntityWithinSearchLight(ScriptParams[0], pPed))
        {
            LatestCmpFlagResult = TRUE;
        }
        else
        {
            LatestCmpFlagResult = FALSE;
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_HAS_CUTSCENE_LOADED:
        UpdateCompareFlag(CCutsceneMgr::IsCutsceneLoaded());
        return 0;
    case COMMAND_TASK_TURN_CHAR_TO_FACE_COORD:
        CollectParameters(4);

        NewX = *(float *)&ScriptParams[1];
        NewY = *(float *)&ScriptParams[2];
        NewZ = *(float *)&ScriptParams[3];

        pTask = new CTaskComplexTurnToFaceEntityOrCoord(CVector(NewX, NewY, NewZ),
                                                        CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac,
                                                        CTaskSimpleAchieveHeading::ms_fHeadingTolerance);

        GivePedScriptedTask(ScriptParams[0], pTask, CurrCommand);
        return 0;
    case COMMAND_TASK_DRIVE_POINT_ROUTE:
    {
        CollectParameters(3);
        const int iPedID = ScriptParams[0];
        const int iVehicleID = ScriptParams[1];

        pVehicle = NULL;
        if (iVehicleID >= 0)
            pVehicle = CPools::GetVehiclePool().GetAt(iVehicleID);

        const float fCruiseSpeed = *(float *)&ScriptParams[2];

        pTask = new CTaskComplexDrivePointRoute(pVehicle, CTaskComplexFollowPointRoute::ms_pointRoute, fCruiseSpeed, 2,
                                                -1, -1.0f, 0);

        GivePedScriptedTask(iPedID, pTask, CurrCommand);
        return 0;
    }
    case COMMAND_FIRE_SINGLE_BULLET:
    {
        CollectParameters(7);

        TempCoors.x = *(float *)&ScriptParams[0];
        TempCoors.y = *(float *)&ScriptParams[1];
        TempCoors.z = *(float *)&ScriptParams[2];

        NewCoors.x = *(float *)&ScriptParams[3];
        NewCoors.y = *(float *)&ScriptParams[4];
        NewCoors.z = *(float *)&ScriptParams[5];

        int iDamage = ScriptParams[6];

        FireOneInstantHitRound(&TempCoors, &NewCoors, iDamage);
        return 0;
    }
    case COMMAND_IS_LINE_OF_SIGHT_CLEAR:
        CollectParameters(11);

        TempCoors.x = *(float *)&ScriptParams[0];
        TempCoors.y = *(float *)&ScriptParams[1];
        TempCoors.z = *(float *)&ScriptParams[2];

        NewCoors.x = *(float *)&ScriptParams[3];
        NewCoors.y = *(float *)&ScriptParams[4];
        NewCoors.z = *(float *)&ScriptParams[5];

        UpdateCompareFlag(CWorld::GetIsLineOfSightClear(TempCoors, NewCoors, ScriptParams[6], ScriptParams[7],
                                                        ScriptParams[8], ScriptParams[9], ScriptParams[10], false,
                                                        false));
        return 0;
    case COMMAND_GET_CAR_ROLL:
        CollectParameters(1);

        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);

        temp_float = ((CAutomobile *)pVehicle)->GetCarRoll();

        *(float *)&ScriptParams[0] = temp_float;
        StoreParameters(1);
        return 0;
    case COMMAND_POINT_SEARCHLIGHT_AT_VEHICLE:
        CollectParameters(3);

        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[1]);

        CTheScripts::MoveSearchLightToEntity(ScriptParams[0], pVehicle, *(float *)&ScriptParams[2]);
        return 0;
    case COMMAND_IS_VEHICLE_IN_SEARCHLIGHT:
        CollectParameters(2);

        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[1]);

        if (CTheScripts::IsEntityWithinSearchLight(ScriptParams[0], pVehicle))
        {
            LatestCmpFlagResult = TRUE;
        }
        else
        {
            LatestCmpFlagResult = FALSE;
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_CREATE_SEARCHLIGHT_ON_VEHICLE:
        CollectParameters(9);

        SearchLightIndex = CollectNextParameterWithoutIncreasingPC();

        ActualIndex = CTheScripts::GetActualScriptThingIndex(SearchLightIndex, SCRIPT_THING_SEARCHLIGHT);

        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);

        SourceX = *(float *)&ScriptParams[1];
        SourceY = *(float *)&ScriptParams[2];
        SourceZ = *(float *)&ScriptParams[3];

        PointAtX = *(float *)&ScriptParams[4];
        PointAtY = *(float *)&ScriptParams[5];
        PointAtZ = *(float *)&ScriptParams[6];

        Radius = *(float *)&ScriptParams[7];
        SourceRadius = *(float *)&ScriptParams[8];

        ScriptParams[0] = CTheScripts::AddScriptSearchLight(SourceX, SourceY, SourceZ, pVehicle, PointAtX, PointAtY,
                                                            PointAtZ, Radius, SourceRadius);
        if (IsThisAMissionScript)
        {
            CTheScripts::MissionCleanUp.AddEntityToList(ScriptParams[0], CLEANUP_SEARCHLIGHT);
        }
        StoreParameters(1);
        return 0;
    case COMMAND_TASK_GO_TO_COORD_WHILE_AIMING:
    {
        CollectParameters(11);

        const int iPedID = ScriptParams[0];
        const float TargetRadius = *(float *)&ScriptParams[5];
        const float SlowDistance = *(float *)&ScriptParams[6];
        const int iOtherPedID = ScriptParams[7];
        pSecondPed = NULL;
        if (iOtherPedID >= 0)
            pSecondPed = CPools::GetPedPool().GetAt(iOtherPedID);

        NewX = *(float *)&ScriptParams[1];
        NewY = *(float *)&ScriptParams[2];
        NewZ = *(float *)&ScriptParams[3];

        float TargetX = *(float *)&ScriptParams[8];
        float TargetY = *(float *)&ScriptParams[9];
        float TargetZ = *(float *)&ScriptParams[10];

        pTask = new CTaskComplexGoToPointAiming(ScriptParams[4], CVector(NewX, NewY, NewZ), pSecondPed,
                                                CVector(TargetX, TargetY, TargetZ), TargetRadius, SlowDistance);

        GivePedScriptedTask(iPedID, pTask, CurrCommand);
        return 0;
    }
    case COMMAND_GET_NUMBER_OF_FIRES_IN_RANGE:
        CollectParameters(4);

        TempCoors = CVector(*(float *)&ScriptParams[0], *(float *)&ScriptParams[1], *(float *)&ScriptParams[2]);

        temp_float = *(float *)&ScriptParams[3];

        ScriptParams[0] = gFireManager.GetNumFiresInRange(&TempCoors, temp_float);
        StoreParameters(1);
        return 0;
    case COMMAND_ADD_BLIP_FOR_SEARCHLIGHT:
    {
        CollectParameters(1);
        int32 ActualSearchlightIndex;

        ActualSearchlightIndex = CTheScripts::GetActualScriptThingIndex(ScriptParams[0], SCRIPT_THING_SEARCHLIGHT);

        TempID = CollectNextParameterWithoutIncreasingPC();

        BlipIndex = CRadar::GetActualBlipArrayIndex(TempID);

        BlipIndex = CRadar::SetEntityBlip(BLIPTYPE_SEARCHLIGHT, ScriptParams[0], 0, BLIPDISPLAY_BOTH, ScriptName);

        CRadar::ChangeBlipScale(BlipIndex, 3);

        ScriptParams[0] = BlipIndex;
        StoreParameters(1);
        return 0;
    }
    case COMMAND_SKIP_TO_END_AND_STOP_PLAYBACK_RECORDED_CAR:
        CollectParameters(1);

        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);

        CVehicleRecording::SkipToEndAndStopPlaybackRecordedCar(pVehicle);
        return 0;
    case COMMAND_TASK_OPEN_DRIVER_DOOR:
        return 0;
    case COMMAND_TASK_CAR_TEMP_ACTION:
    {
        CollectParameters(4);
        const int iPedID = ScriptParams[0];
        const int iVehicleID = ScriptParams[1];

        pVehicle = NULL;
        if (iVehicleID != -1)
        {
            pVehicle = CPools::GetVehiclePool().GetAt(iVehicleID);
        }

        const int iAction = ScriptParams[2];
        const int iTime = ScriptParams[3];

        pTask = new CTaskSimpleCarSetTempAction(pVehicle, iAction, iTime);
        GivePedScriptedTask(iPedID, pTask, CurrCommand);
        return 0;
    }
    case COMMAND_SET_LA_RIOTS:
        CollectParameters(1);

        gbLARiots = ScriptParams[0];
        return 0;
    case COMMAND_REMOVE_CHAR_FROM_GROUP:
        CollectParameters(1);

        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);

        pPedGroup = CPedGroups::GetPedsGroup(pPed);
        if (pPedGroup)
        {
            // a leader stays
            if (!pPedGroup->GetGroupMembership()->IsLeader(pPed))
            {
                pPedGroup->GetGroupMembership()->RemoveMember(pPed);
                pPedGroup->Process();
            }
        }
        return 0;
    case COMMAND_ATTACH_SEARCHLIGHT_TO_SEARCHLIGHT_OBJECT:
    {
        CObject *pSearchLightBaseObj, *pSearchLightHousingObj, *pSearchLightBulbObj;

        CollectParameters(7);

        pSearchLightBaseObj = CPools::GetObjectPool().GetAt(ScriptParams[1]);

        pSearchLightHousingObj = CPools::GetObjectPool().GetAt(ScriptParams[2]);

        pSearchLightBulbObj = CPools::GetObjectPool().GetAt(ScriptParams[3]);

        NewX = *(float *)&ScriptParams[4];
        NewY = *(float *)&ScriptParams[5];
        NewZ = *(float *)&ScriptParams[6];

        CTheScripts::AttachSearchlightToSearchlightObject(ScriptParams[0], pSearchLightBaseObj, pSearchLightHousingObj,
                                                          pSearchLightBulbObj, NewX, NewY, NewZ);
        return 0;
    }
    case COMMAND_SET_VEHICLE_RECORDS_COLLISIONS:
        return 0;
    case COMMAND_GET_CAR_LAST_ROUTE_COORDS:
        return 0;
    case COMMAND_DISPLAY_TIMER_BARS:
        CollectParameters(1);
        return 0;
    case COMMAND_SWITCH_EMERGENCY_SERVICES:
        CollectParameters(1);

        CCarCtrl::bAllowEmergencyServicesToBeCreated = ScriptParams[0];
        return 0;
    case COMMAND_SET_VAR_TEXT_LABEL16:
        pGlobalVar = GetPointerToScriptVariable(SCOPE_GLOBAL);
        ReadTextLabelFromScript(TextString16, 16);
        strncpy((char *)pGlobalVar, TextString16, 16);
        return 0;
    case COMMAND_SET_LVAR_TEXT_LABEL16:
        pLocalVar = GetPointerToScriptVariable(SCOPE_LOCAL);
        ReadTextLabelFromScript(TextString16, 16);
        strncpy((char *)pLocalVar, TextString16, 16);
        return 0;
    case COMMAND_CREATE_CHECKPOINT:
        CollectParameters(8);

        CheckpointIndex = CollectNextParameterWithoutIncreasingPC();

        ActualIndex = CTheScripts::GetActualScriptThingIndex(CheckpointIndex, SCRIPT_THING_CHECKPOINT);

        SourceX = *(float *)&ScriptParams[1];
        SourceY = *(float *)&ScriptParams[2];
        SourceZ = *(float *)&ScriptParams[3];

        PointAtX = *(float *)&ScriptParams[4];
        PointAtY = *(float *)&ScriptParams[5];
        PointAtZ = *(float *)&ScriptParams[6];

        fSize = *(float *)&ScriptParams[7];

        ScriptParams[0] = CTheScripts::AddScriptCheckpoint(SourceX, SourceY, SourceZ, PointAtX, PointAtY, PointAtZ,
                                                           fSize, ScriptParams[0]);
        if (IsThisAMissionScript)
        {
            CTheScripts::MissionCleanUp.AddEntityToList(ScriptParams[0], CLEANUP_CHECKPOINT);
        }
        StoreParameters(1);
        return 0;
    case COMMAND_DELETE_CHECKPOINT:
        CollectParameters(1);

        ActualIndex = CTheScripts::GetActualScriptThingIndex(ScriptParams[0], SCRIPT_THING_CHECKPOINT);

        if (ActualIndex >= 0)
        {
            CTheScripts::RemoveScriptCheckpoint(ScriptParams[0]);

            if (IsThisAMissionScript)
            {
                CTheScripts::MissionCleanUp.RemoveEntityFromList(ScriptParams[0], CLEANUP_CHECKPOINT);
            }
        }
        return 0;
    // [CASES 1700-1750 END]
    // [CASES 1751-1799 BEGIN]
    case COMMAND_SWITCH_RANDOM_TRAINS:
        CollectParameters(1);

        if (ScriptParams[0])
        {
            CTrain::DisableRandomTrains(false);
        }
        else
        {
            CTrain::DisableRandomTrains(true);
        }
        return 0;
    case COMMAND_CREATE_MISSION_TRAIN:
        CollectParameters(5);

        NewX = *(float *)&ScriptParams[1];
        NewY = *(float *)&ScriptParams[2];
        NewZ = *(float *)&ScriptParams[3];

        CTrain::CreateMissionTrain(CVector(NewX, NewY, NewZ), ScriptParams[4], ScriptParams[0], &pTrainEngine, NULL, -1,
                                   -1, true);

        ScriptParams[0] = CPools::GetVehiclePool().GetIndex(pTrainEngine);
        StoreParameters(1);
        return 0;
    case COMMAND_DELETE_MISSION_TRAINS:
        CTrain::RemoveMissionTrains();
        return 0;
    case COMMAND_MARK_MISSION_TRAINS_AS_NO_LONGER_NEEDED:
        CTrain::ReleaseMissionTrains();
        return 0;
    case COMMAND_DELETE_ALL_TRAINS:
        CTrain::RemoveAllTrains();
        return 0;
    case COMMAND_SET_TRAIN_SPEED:
        CollectParameters(2);

        pTrainEngine = (CTrain *)CPools::GetVehiclePool().GetAt(ScriptParams[0]);

        temp_float = *(float *)&ScriptParams[1];

        CTrain::SetTrainSpeed(pTrainEngine, temp_float);
        return 0;
    case COMMAND_SET_TRAIN_CRUISE_SPEED:
        CollectParameters(2);

        pTrainEngine = (CTrain *)CPools::GetVehiclePool().GetAt(ScriptParams[0]);

        temp_float = *(float *)&ScriptParams[1];

        CTrain::SetTrainCruiseSpeed(pTrainEngine, temp_float);
        return 0;
    case COMMAND_GET_TRAIN_CABOOSE:
        CollectParameters(1);

        pTrainEngine = (CTrain *)CPools::GetVehiclePool().GetAt(ScriptParams[0]);

        pTrainCaboose = CTrain::FindCaboose(pTrainEngine);

        ScriptParams[0] = CPools::GetVehiclePool().GetIndex(pTrainCaboose);
        StoreParameters(1);
        return 0;
    case COMMAND_DELETE_PLAYER:
        CollectParameters(1);

        CPlayerPed::RemovePlayerPed(ScriptParams[0]);
        return 0;
    case COMMAND_SET_TWO_PLAYER_CAMERA_MODE:
        CollectParameters(1);

        TheCamera.StartCooperativeCamMode();
        return 0;
    case COMMAND_TASK_CAR_MISSION:
        CollectParameters(6);
        {
            const int iPedID = ScriptParams[0];
            const int iVehicleID = ScriptParams[1];

            pVehicle = NULL;
            if (iVehicleID >= 0)
            {
                pVehicle = CPools::GetVehiclePool().GetAt(iVehicleID);
            }

            const int iTargetVehicleID = ScriptParams[2];

            CVehicle *pTargetVehicle = NULL;
            if (iTargetVehicleID >= 0)
            {
                pTargetVehicle = CPools::GetVehiclePool().GetAt(iTargetVehicleID);
            }

            const int iMission = ScriptParams[3];
            const float fCruiseSpeed = *(float *)&ScriptParams[4];
            const int iDrivingStyle = ScriptParams[5];
            pTask = new CTaskComplexCarDriveMission(pVehicle, pTargetVehicle, iMission, iDrivingStyle, fCruiseSpeed);
            GivePedScriptedTask(iPedID, pTask, COMMAND_TASK_CAR_MISSION);
        }
        return 0;
    case COMMAND_TASK_GO_TO_OBJECT:
        CollectParameters(4);
        {
            const int iPedID = ScriptParams[0];
            const int iObjectID = ScriptParams[1];

            CObject *pTargetObject = CPools::GetObjectPool().GetAt(iObjectID);

            const int iMaxSeekTime = ScriptParams[2];
            const float fSeekRadius = *(float *)&ScriptParams[3];
            pTask = new CTaskComplexSeekEntity<CEntitySeekPosCalculatorStandard>(pTargetObject, iMaxSeekTime, 1000,
                                                                                 fSeekRadius, 2.0f, 2.0f, true, true);
            GivePedScriptedTask(iPedID, pTask, COMMAND_TASK_GO_TO_OBJECT);
        }
        return 0;
    case COMMAND_TASK_WEAPON_ROLL:
        CollectParameters(2);
        {
            const int iPedID = ScriptParams[0];
            const Bool bRight = ScriptParams[1];
            if (bRight)
                pTask = new CTaskSimpleRunAnim(ANIM_STD_PED, ANIM_STD_WEAPON_CROUCH_RIGHT, 4.0f, false);
            else
                pTask = new CTaskSimpleRunAnim(ANIM_STD_PED, ANIM_STD_WEAPON_CROUCH_LEFT, 4.0f, false);
            GivePedScriptedTask(iPedID, pTask, COMMAND_TASK_WEAPON_ROLL);
        }
        return 0;
    case COMMAND_TASK_CHAR_ARREST_CHAR:
        CollectParameters(2);
        {
            const int iPedID = ScriptParams[0];
            const int iTargetPedID = ScriptParams[1];

            CPed *pTargetPed = CPools::GetPedPool().GetAt(iTargetPedID);

            pTask = new CTaskComplexArrestPed(pTargetPed);
            GivePedScriptedTask(iPedID, pTask, COMMAND_TASK_CHAR_ARREST_CHAR);
        }
        return 0;
    case COMMAND_GET_AVAILABLE_VEHICLE_MOD:
        CollectParameters(2);

        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        pVehicleModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(pVehicle->GetModelIndex());

        ScriptParams[0] = pVehicleModelInfo->GetVehicleUpgrade(ScriptParams[1]);
        StoreParameters(1);
        return 0;
    case COMMAND_GET_VEHICLE_MOD_TYPE:
        CollectParameters(1);

        ModelIndex = ScriptParams[0];

        if (ModelIndex < 0)
        {
            ArrayIndex = -ModelIndex;

            ModelIndex = CTheScripts::UsedObjectArray[ArrayIndex].Index;
        }

        pUpgradeInfo = (CAtomicModelInfo *)CModelInfo::GetModelInfo(ModelIndex);
        UpgradeID = pUpgradeInfo->GetUpgradeId();
        if (pUpgradeInfo->GetIsReplacementUpgrade())
        {
            switch (UpgradeID)
            {
            case CAR_CHASSIS:
                ScriptParams[0] = VEHICLE_REPLACEMENT_CHASSIS;
                break;
            case CAR_WHEEL_RF:
                ScriptParams[0] = VEHICLE_REPLACEMENT_WHEEL;
                break;
            case CAR_EXHAUST:
                ScriptParams[0] = VEHICLE_REPLACEMENT_EXHAUST;
                break;
            case CAR_BUMPFRONT:
                ScriptParams[0] = VEHICLE_REPLACEMENT_FRONT_BUMPER;
                break;
            case CAR_BUMPREAR:
                ScriptParams[0] = VEHICLE_REPLACEMENT_REAR_BUMPER;
                break;
            case CAR_MISC_A:
            case CAR_MISC_B:
            case CAR_MISC_C:
                ScriptParams[0] = VEHICLE_REPLACEMENT_MISC;
                break;
            default:
                break;
            }
        }
        else
        {
            switch (UpgradeID)
            {
            case VEH_UPGRADE_BONNET:
                ScriptParams[0] = VEHICLE_UPGRADE_BONNET;
                break;
            case VEH_UPGRADE_BONNET_LEFT:
            case VEH_UPGRADE_BONNET_RIGHT:
                ScriptParams[0] = VEHICLE_UPGRADE_BONNET_LEFT_RIGHT;
                break;
            case VEH_UPGRADE_SPOILER:
                ScriptParams[0] = VEHICLE_UPGRADE_SPOILER;
                break;
            case VEH_UPGRADE_WING_LEFT:
            case VEH_UPGRADE_WING_RIGHT:
                ScriptParams[0] = VEHICLE_UPGRADE_WING;
                break;
            case VEH_UPGRADE_FRONTBULLBAR:
                ScriptParams[0] = VEHICLE_UPGRADE_FRONT_BULLBAR;
                break;
            case VEH_UPGRADE_BACKBULLBAR:
                ScriptParams[0] = VEHICLE_UPGRADE_REAR_BULLBAR;
                break;
            case VEH_UPGRADE_FRONTLIGHTS:
                ScriptParams[0] = VEHICLE_UPGRADE_FRONT_LIGHTS;
                break;
            case VEH_UPGRADE_ROOF:
                ScriptParams[0] = VEHICLE_UPGRADE_ROOF;
                break;
            case VEH_UPGRADE_NITRO:
                ScriptParams[0] = VEHICLE_UPGRADE_NITRO;
                break;
            case VEH_UPGRADE_HYDRAULICS:
                ScriptParams[0] = VEHICLE_UPGRADE_HYDRAULICS;
                break;
            case VEH_UPGRADE_STEREO:
                ScriptParams[0] = VEHICLE_UPGRADE_STEREO;
                break;
            default:
                break;
            }
        }
        StoreParameters(1);
        return 0;
    case COMMAND_ADD_VEHICLE_MOD:
        CollectParameters(2);

        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);

        ModelIndex = ScriptParams[1];

        if (ModelIndex < 0)
        {
            ArrayIndex = -ModelIndex;

            ModelIndex = CTheScripts::UsedObjectArray[ArrayIndex].Index;
        }

        ScriptParams[0] = pVehicle->AddVehicleUpgrade(ModelIndex);
        StoreParameters(1);
        return 0;
    case COMMAND_REMOVE_VEHICLE_MOD:
        CollectParameters(2);

        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);

        ModelIndex = ScriptParams[1];

        if (ModelIndex < 0)
        {
            ArrayIndex = -ModelIndex;

            ModelIndex = CTheScripts::UsedObjectArray[ArrayIndex].Index;
        }

        pVehicle->RemoveVehicleUpgrade(ModelIndex);
        return 0;
    case COMMAND_REQUEST_VEHICLE_MOD:
        CollectParameters(1);

        ModelIndex = ScriptParams[0];

        if (ModelIndex < 0)
        {
            ArrayIndex = -ModelIndex;

            ModelIndex = CTheScripts::UsedObjectArray[ArrayIndex].Index;
        }

        CStreaming::RequestVehicleUpgrade(ModelIndex, STRFLAG_MISSION_REQUIRED | STRFLAG_FORCE_LOAD);
        return 0;
    case COMMAND_HAS_VEHICLE_MOD_LOADED:
        CollectParameters(1);

        ModelIndex = ScriptParams[0];

        if (ModelIndex < 0)
        {
            ArrayIndex = -ModelIndex;

            ModelIndex = CTheScripts::UsedObjectArray[ArrayIndex].Index;
        }

        UpdateCompareFlag(CStreaming::HasVehicleUpgradeLoaded(ModelIndex));
        return 0;
    case COMMAND_MARK_VEHICLE_MOD_AS_NO_LONGER_NEEDED:
        CollectParameters(1);

        ModelIndex = ScriptParams[0];

        if (ModelIndex < 0)
        {
            ArrayIndex = -ModelIndex;

            ModelIndex = CTheScripts::UsedObjectArray[ArrayIndex].Index;
        }

        CStreaming::SetMissionDoesntRequireModel(ModelIndex);

        otherModelId = CVehicleModelInfo::ms_linkedUpgrades.FindOtherUpgrade(ModelIndex);

        if (otherModelId != -1)
        {
            CStreaming::SetMissionDoesntRequireModel(otherModelId);
        }
        return 0;
    case COMMAND_GET_NUM_AVAILABLE_PAINTJOBS:
        CollectParameters(1);

        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        pVehicleModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(pVehicle->GetModelIndex());

        ScriptParams[0] = pVehicleModelInfo->GetNumRemaps();
        StoreParameters(1);
        return 0;
    case COMMAND_GIVE_VEHICLE_PAINTJOB:
        CollectParameters(2);

        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        // unused here, but reading the model info dereferences pVehicle, which drops GetAt's null check as in the
        // original (lines 7187-7193 have no code; unconfirmed: probably a check compiled out)
        pVehicleModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(pVehicle->GetModelIndex());

        pVehicle->SetRemap(ScriptParams[1]);
        return 0;
    case COMMAND_IS_GROUP_MEMBER:
        CollectParameters(2);

        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        {
            const int iGroupID = CTheScripts::GetActualScriptThingIndex(ScriptParams[1], SCRIPT_THING_PED_GROUP);

            LatestCmpFlagResult = FALSE;
            if (iGroupID >= 0 && iGroupID < CPedGroups::MAX_NUM_GROUPS)
            {
                if (CPedGroups::ms_activeGroups[iGroupID] &&
                    CPedGroups::ms_groups[iGroupID].GetGroupMembership()->IsMember(pPed))
                    LatestCmpFlagResult = TRUE;
            }
            UpdateCompareFlag(LatestCmpFlagResult);
        }
        return 0;
    case COMMAND_IS_GROUP_LEADER:
        CollectParameters(2);

        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        {
            const int iGroupID = CTheScripts::GetActualScriptThingIndex(ScriptParams[1], SCRIPT_THING_PED_GROUP);

            LatestCmpFlagResult = FALSE;
            if (iGroupID >= 0 && iGroupID < CPedGroups::MAX_NUM_GROUPS)
            {
                LatestCmpFlagResult = CPedGroups::ms_groups[iGroupID].GetGroupMembership()->IsLeader(pPed);
            }
            UpdateCompareFlag(LatestCmpFlagResult);
        }
        return 0;
    case COMMAND_SET_GROUP_SEPARATION_RANGE:
        CollectParameters(2);
        {
            const int iGroupID = CTheScripts::GetActualScriptThingIndex(ScriptParams[0], SCRIPT_THING_PED_GROUP);

            if (iGroupID >= 0 && iGroupID < CPedGroups::MAX_NUM_GROUPS)
            {
                CPedGroups::ms_groups[iGroupID].m_membership.SetMaxSeparation(*(float *)&ScriptParams[1]);
            }
        }
        return 0;
    case COMMAND_LIMIT_TWO_PLAYER_DISTANCE:
        CollectParameters(1);

        CGameLogic::bLimitPlayerDistance = true;
        CGameLogic::MaxPlayerDistance = *(float *)&ScriptParams[0];
        return 0;
    case COMMAND_RELEASE_TWO_PLAYER_DISTANCE:
        CGameLogic::bLimitPlayerDistance = false;
        return 0;
    case COMMAND_SET_PLAYER_PLAYER_TARGETTING:
        CollectParameters(1);

        if (ScriptParams[0])
            CGameLogic::bPlayersCannotTargetEachother = false;
        else
            CGameLogic::bPlayersCannotTargetEachother = true;
        return 0;
    case COMMAND_CREATE_SCRIPT_GANG_ROADBLOCK:
        return 0;
    case COMMAND_GET_SCRIPT_FIRE_COORDS:
        CollectParameters(1);

        ActualIndex = CTheScripts::GetActualScriptThingIndex(ScriptParams[0], SCRIPT_THING_FIRE);

        if (ActualIndex >= 0 && ActualIndex < 60)
        {
            TempCoors = gFireManager.GetScriptFireCoords(ActualIndex);

            *(float *)&ScriptParams[0] = TempCoors.x;
            *(float *)&ScriptParams[1] = TempCoors.y;
            *(float *)&ScriptParams[2] = TempCoors.z;
        }
        else
        {
            ScriptParams[0] = 0;
            ScriptParams[1] = 0;
            ScriptParams[2] = 0;
        }

        StoreParameters(3);
        return 0;
    case COMMAND_CLEAR_TWO_PLAYER_CAMERA_MODE:
    case COMMAND_SET_PLAYER_PASSENGER_CAN_SHOOT:
        return 0;
    case COMMAND_GET_NTH_CLOSEST_CAR_NODE_WITH_HEADING:
        CollectParameters(4);

        NewX = *(float *)&ScriptParams[0];
        NewY = *(float *)&ScriptParams[1];
        NewZ = *(float *)&ScriptParams[2];

        if (NewZ <= FIND_GROUND_Z_BELOW)
        {
            NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
        }

        // the script counts the nodes from 1
        ResultNode = ThePaths.FindNthNodeClosestToCoors(CVector(NewX, NewY, NewZ), 0, 999999.9f, false, true,
                                                        ScriptParams[3] - 1, false, false, NULL);
        {
            bool bSuccess;
            CVector Temp = ThePaths.FindNodeCoorsForScript(ResultNode, &bSuccess);
            if (bSuccess)
            {
                *(float *)&ScriptParams[0] = Temp.x;
                *(float *)&ScriptParams[1] = Temp.y;
                *(float *)&ScriptParams[2] = Temp.z;

                NewHeading = ThePaths.FindNodeOrientationForCarPlacement(ResultNode);
                LatestCmpFlagResult = TRUE;
            }
            else
            {
                *(float *)&ScriptParams[0] = 0.0f;
                *(float *)&ScriptParams[1] = 0.0f;
                *(float *)&ScriptParams[2] = 0.0f;
                NewHeading = 0.0f;
                LatestCmpFlagResult = FALSE;
            }
        }

        // the original stores the heading from a core register in both paths: an integer copy
        ScriptParams[3] = *(Int32 *)&NewHeading;
        StoreParameters(4);

        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_GET_HEIGHT_OF_CAR_WHEELS_FROM_GROUND:
        return 0;
    case COMMAND_SET_PLAYERS_CAN_BE_IN_SEPARATE_CARS:
        CollectParameters(1);

        CGameLogic::bPlayersCanBeInSeparateCars = ScriptParams[0];
        return 0;
    case COMMAND_SWITCH_PLAYER_CROSSHAIR:
        return 0;
    case COMMAND_DOES_CAR_HAVE_STUCK_CAR_CHECK:
        CollectParameters(1);

        if (CTheScripts::StuckCars.IsCarInStuckCarArray(ScriptParams[0]))
            LatestCmpFlagResult = TRUE;
        else
            LatestCmpFlagResult = FALSE;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_SET_PLAYBACK_SPEED:
        CollectParameters(2);

        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);

        temp_float = *(float *)&ScriptParams[1];
        CVehicleRecording::SetPlaybackSpeed(pVehicle, temp_float);
        return 0;
    case COMMAND_GET_CAR_VALUE:
        return 0;
    case COMMAND_ARE_ANY_CHARS_NEAR_CHAR:
        CollectParameters(2);

        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);

        LatestCmpFlagResult = FALSE;

        CharPos = pPed->GetPosition();

        RadiusSqr = *(float *)&ScriptParams[1];
        RadiusSqr = RadiusSqr * RadiusSqr;

        PedPoolIndex = CPools::GetPedPool().GetSize();
        while (PedPoolIndex--)
        {
            pSecondPed = CPools::GetPedPool().GetSlot(PedPoolIndex);
            if (pSecondPed && pSecondPed != pPed)
            {
                TempCoors = pSecondPed->GetPosition();
                Diff = TempCoors - CharPos;

                if (Diff.MagnitudeSqr() < RadiusSqr)
                {
                    LatestCmpFlagResult = TRUE;
                    break;
                }
            }
        }

        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_SKIP_CUTSCENE_START:
        return 0;
    case COMMAND_SKIP_CUTSCENE_END:
        EndOfScriptedCutscenePC = 0;
        return 0;
    case COMMAND_GET_PERCENTAGE_TAGGED_IN_AREA:
        CollectParameters(4);

        MinX = *(float *)&ScriptParams[0];
        MinY = *(float *)&ScriptParams[1];
        MaxX = *(float *)&ScriptParams[2];
        MaxY = *(float *)&ScriptParams[3];

        if (MinX > MaxX)
        {
            temp_float = MinX;
            MinX = MaxX;
            MaxX = temp_float;
        }

        if (MinY > MaxY)
        {
            temp_float = MinY;
            MinY = MaxY;
            MaxY = temp_float;
        }

        TempRect.left = MinX;
        TempRect.top = MaxY;
        TempRect.right = MaxX;
        TempRect.bottom = MinY;

        ScriptParams[0] = CTagManager::GetPercentageTaggedInArea(TempRect);
        StoreParameters(1);
        return 0;
    case COMMAND_SET_TAG_STATUS_IN_AREA:
        CollectParameters(5);

        MinX = *(float *)&ScriptParams[0];
        MinY = *(float *)&ScriptParams[1];
        MaxX = *(float *)&ScriptParams[2];
        MaxY = *(float *)&ScriptParams[3];

        if (MinX > MaxX)
        {
            temp_float = MinX;
            MinX = MaxX;
            MaxX = temp_float;
        }

        if (MinY > MaxY)
        {
            temp_float = MinY;
            MinY = MaxY;
            MaxY = temp_float;
        }

        TempRect.left = MinX;
        TempRect.top = MaxY;
        TempRect.right = MaxX;
        TempRect.bottom = MinY;

        if (ScriptParams[4])
        {
            CTagManager::SetAlphaInArea(TempRect, 255);
        }
        else
        {
            CTagManager::SetAlphaInArea(TempRect, 0);
        }
        return 0;
    case COMMAND_CAR_GOTO_COORDINATES_RACING:
        CollectParameters(4);

        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);

        NewX = *(float *)&ScriptParams[1];
        NewY = *(float *)&ScriptParams[2];
        NewZ = *(float *)&ScriptParams[3];

        if (NewZ <= FIND_GROUND_Z_BELOW)
            NewZ = CWorld::FindGroundZForCoord(NewX, NewY);

        NewZ += pVehicle->GetDistanceFromCentreOfMassToBaseOfModel();

        if (CCarCtrl::JoinCarWithRoadSystemGotoCoors(pVehicle, CVector(NewX, NewY, NewZ), false, false))
            pVehicle->AutoPilot.SetMission(CAutoPilot::MISSION_GOTOCOORDINATES_STRAIGHTLINE);
        else
            pVehicle->AutoPilot.SetMission(CAutoPilot::MISSION_GOTOCOORDINATES_RACING);
        pVehicle->SetStatus(STATUS_PHYSICS);
        pVehicle->SetEngineOn(true);
        pVehicle->AutoPilot.CruiseSpeed = MAX(pVehicle->AutoPilot.CruiseSpeed, 1);
        pVehicle->AutoPilot.LastTimeNotStuck = CTimer::GetTimeInMilliseconds();
        return 0;
    case COMMAND_START_PLAYBACK_RECORDED_CAR_USING_AI:
        CollectParameters(2);

        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);

        CVehicleRecording::StartPlaybackRecordedCar(pVehicle, ScriptParams[1], true, false);
        return 0;
    case COMMAND_SKIP_IN_PLAYBACK_RECORDED_CAR:
        CollectParameters(2);

        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);

        temp_float = *(float *)&ScriptParams[1];

        CVehicleRecording::SkipForwardInRecording(pVehicle, temp_float);
        return 0;
    case COMMAND_SKIP_CUTSCENE_START_INTERNAL:
        CollectParameters(1);

        EndOfScriptedCutscenePC = ScriptParams[0];
        return 0;
        // [CASES 1751-1799 END]
    }
    return -1;
}
