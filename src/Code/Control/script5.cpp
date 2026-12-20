#include "script.h"
#include "carctrl.h"
#include "record.h"
#include "../../RWMBR/SDK/src/plcore/baimmedi.h"
#include "../Animation/RpAnimBlend.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "../Collision/ColModel.h"
#include "../Collision/Collision.h"
#include "../Core/General.h"
#include "../Core/Pad.h"
#include "../Core/Pools.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Effects/fxSystem.h"
#include "../Event/Events.h"
#include "../Maths/Maths.h"
#include "../Maths/Vector2D.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Objects/CutsceneObject.h"
#include "../Objects/Object.h"
#include "../Peds/Ped.h"
#include "../Peds/PedGroup.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/copped.h"
#include "../Peds/population.h"
#include "../Renderer/Shadows.h"
#include "../RwStuff/handy.h"
#include "../Task/TaskBasic.h"
#include "../Task/TaskCar.h"
#include "../Task/TaskGoTo.h"
#include "../Text/messages.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/Planes.h"
#include "../Vehicles/Vehicle.h"
#include "../Weapons/ShotInfo.h"
#include <string.h>

// defined in GameState.cpp (no header declares it)
extern "C" int AllowMissionReplay;

extern "C"
{
    UInt16 DbgLineColour = 0xFFFF;
}

// AndOrState: 0 for a single condition; 1-8 while an AND of conditions runs (counting down the ones left),
// 21-28 while an OR does (the last one, 21, ends it)
void CRunningScript::UpdateCompareFlag(Bool8 LatestResult)
{
    if (NotForLatestExpression)
    {
        if (LatestResult == FALSE)
            LatestResult = TRUE;
        else
            LatestResult = FALSE;
    }

    if (AndOrState == 0)
    {
        CmpFlag = LatestResult;
    }
    else if (AndOrState <= 8)
    {
        CmpFlag &= LatestResult;
        AndOrState--;
    }
    else if (AndOrState >= 21 && AndOrState <= 28)
    {
        CmpFlag |= LatestResult;

        if (AndOrState == 21)
            AndOrState = 0;
        else
            AndOrState--;
    }
}

void CRunningScript::LocateCharCommand(Int32 CurrCommand)
{
    CPed *pPed;
    CVector CharPos;
    float TargetX, TargetY, TargetZ;
    float TargetWidth, TargetHeight, TargetDepth;
    Bool8 LatestCmpFlagResult = FALSE;
    Bool8 Do3dCheck;
    Bool8 IsWithinRange;
    Bool8 SkipRestOfCheck = FALSE;
    Int32 HighlightArea;

    switch (CurrCommand)
    {
    case 254:  // COMMAND_LOCATE_CHAR_ANY_MEANS_3D
    case 255:  // COMMAND_LOCATE_CHAR_ON_FOOT_3D
    case 256:  // COMMAND_LOCATE_CHAR_IN_CAR_3D
    case 257:  // COMMAND_LOCATE_STOPPED_CHAR_ANY_MEANS_3D
    case 258:  // COMMAND_LOCATE_STOPPED_CHAR_ON_FOOT_3D
    case 259:  // COMMAND_LOCATE_STOPPED_CHAR_IN_CAR_3D
        Do3dCheck = TRUE;
        break;
    default:
        Do3dCheck = FALSE;
        break;
    }

    if (Do3dCheck)
        CollectParameters(8);
    else
        CollectParameters(6);

    pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);

    if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
        CharPos = pPed->m_pMyVehicle->GetPosition();
    else
        CharPos = pPed->GetPosition();

    switch (CurrCommand)
    {
    case 239:  // COMMAND_LOCATE_STOPPED_CHAR_ANY_MEANS_2D
    case 240:  // COMMAND_LOCATE_STOPPED_CHAR_ON_FOOT_2D
    case 241:  // COMMAND_LOCATE_STOPPED_CHAR_IN_CAR_2D
    case 257:  // COMMAND_LOCATE_STOPPED_CHAR_ANY_MEANS_3D
    case 258:  // COMMAND_LOCATE_STOPPED_CHAR_ON_FOOT_3D
    case 259:  // COMMAND_LOCATE_STOPPED_CHAR_IN_CAR_3D
        if (CTheScripts::IsPedStopped(pPed) == FALSE)
            SkipRestOfCheck = TRUE;
        break;
    }

    TargetX = *(float *)&ScriptParams[1];
    TargetY = *(float *)&ScriptParams[2];

    if (Do3dCheck)
    {
        TargetZ = *(float *)&ScriptParams[3];
        TargetWidth = *(float *)&ScriptParams[4];
        TargetHeight = *(float *)&ScriptParams[5];
        TargetDepth = *(float *)&ScriptParams[6];
        HighlightArea = ScriptParams[7];
    }
    else
    {
        TargetWidth = *(float *)&ScriptParams[3];
        TargetHeight = *(float *)&ScriptParams[4];
        HighlightArea = ScriptParams[5];
    }

    if (strcmp(ScriptName, "desert5") == 0 && TargetWidth == 36.0f && TargetHeight == 36.0f && TargetDepth == 36.0f)
    {
        TargetWidth = TargetHeight = TargetDepth = TargetWidth * 1.2f;
    }

    if (SkipRestOfCheck == FALSE)
    {
        if (Do3dCheck)
        {
            if (CharPos.x >= TargetX - TargetWidth && CharPos.x <= TargetX + TargetWidth &&
                CharPos.y >= TargetY - TargetHeight && CharPos.y <= TargetY + TargetHeight &&
                CharPos.z >= TargetZ - TargetDepth && CharPos.z <= TargetZ + TargetDepth)
            {
                IsWithinRange = TRUE;

                if (strcmp(ScriptName, "desert5") == 0)
                    AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_SELECT, 0.0f, 1.0f);
            }
            else
                IsWithinRange = FALSE;
        }
        else
        {
            if (CharPos.x >= TargetX - TargetWidth && CharPos.x <= TargetX + TargetWidth &&
                CharPos.y >= TargetY - TargetHeight && CharPos.y <= TargetY + TargetHeight)
            {
                IsWithinRange = TRUE;
            }
            else
                IsWithinRange = FALSE;
        }
    }
    else
        IsWithinRange = FALSE;

    if (IsWithinRange)
    {
        switch (CurrCommand)
        {
        case 236:  // COMMAND_LOCATE_CHAR_ANY_MEANS_2D
        case 239:  // COMMAND_LOCATE_STOPPED_CHAR_ANY_MEANS_2D
        case 254:  // COMMAND_LOCATE_CHAR_ANY_MEANS_3D
        case 257:  // COMMAND_LOCATE_STOPPED_CHAR_ANY_MEANS_3D
            LatestCmpFlagResult = TRUE;
            break;
        case 237:  // COMMAND_LOCATE_CHAR_ON_FOOT_2D
        case 240:  // COMMAND_LOCATE_STOPPED_CHAR_ON_FOOT_2D
        case 255:  // COMMAND_LOCATE_CHAR_ON_FOOT_3D
        case 258:  // COMMAND_LOCATE_STOPPED_CHAR_ON_FOOT_3D
            if (!pPed->m_nPedFlags.bInVehicle)
                LatestCmpFlagResult = TRUE;
            break;
        case 238:  // COMMAND_LOCATE_CHAR_IN_CAR_2D
        case 241:  // COMMAND_LOCATE_STOPPED_CHAR_IN_CAR_2D
        case 256:  // COMMAND_LOCATE_CHAR_IN_CAR_3D
        case 259:  // COMMAND_LOCATE_STOPPED_CHAR_IN_CAR_3D
            if (pPed->m_nPedFlags.bInVehicle)
                LatestCmpFlagResult = TRUE;
            break;
        }
    }

    UpdateCompareFlag(LatestCmpFlagResult);

    // the script and its program counter give each highlighted area a unique id
    if (HighlightArea)
    {
        if (Do3dCheck)
            CTheScripts::HighlightImportantArea((u_native)this + (u_native)PCPointer, TargetX - TargetWidth,
                                                TargetY - TargetHeight, TargetX + TargetWidth, TargetY + TargetHeight,
                                                TargetZ);
        else
            CTheScripts::HighlightImportantArea((u_native)this + (u_native)PCPointer, TargetX - TargetWidth,
                                                TargetY - TargetHeight, TargetX + TargetWidth, TargetY + TargetHeight,
                                                -100.0f);
    }

    if (CTheScripts::DbgFlag)
    {
        if (Do3dCheck)
            CTheScripts::DrawDebugCube(TargetX - TargetWidth, TargetY - TargetHeight, TargetZ - TargetDepth,
                                       TargetX + TargetWidth, TargetY + TargetHeight, TargetZ + TargetDepth);
        else
            CTheScripts::DrawDebugSquare(TargetX - TargetWidth, TargetY - TargetHeight, TargetX + TargetWidth,
                                         TargetY + TargetHeight);
    }
}

void CRunningScript::LocateCharCharCommand(Int32 CurrCommand)
{
    CPed *pFirstPed;
    CVector FirstCharPos;
    CPed *pTargetPed;
    CVector TargetCharPos;
    float WidthFromTarget, HeightFromTarget, DepthFromTarget;
    Bool8 LatestCmpFlagResult = FALSE;
    Bool8 Do3dCheck;
    Bool8 IsWithinRange;
    Int32 HighlightArea;

    switch (CurrCommand)
    {
    case 260:  // COMMAND_LOCATE_CHAR_ANY_MEANS_CHAR_3D
    case 261:  // COMMAND_LOCATE_CHAR_ON_FOOT_CHAR_3D
    case 262:  // COMMAND_LOCATE_CHAR_IN_CAR_CHAR_3D
        Do3dCheck = TRUE;
        break;
    default:
        Do3dCheck = FALSE;
        break;
    }

    if (Do3dCheck)
        CollectParameters(6);
    else
        CollectParameters(5);

    pFirstPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
    pTargetPed = CPools::GetPedPool().GetAt(ScriptParams[1]);

    if (pFirstPed->m_nPedFlags.bInVehicle && pFirstPed->m_pMyVehicle)
        FirstCharPos = pFirstPed->m_pMyVehicle->GetPosition();
    else
        FirstCharPos = pFirstPed->GetPosition();

    if (pTargetPed->m_nPedFlags.bInVehicle && pTargetPed->m_pMyVehicle)
        TargetCharPos = pTargetPed->m_pMyVehicle->GetPosition();
    else
        TargetCharPos = pTargetPed->GetPosition();

    WidthFromTarget = *(float *)&ScriptParams[2];
    HeightFromTarget = *(float *)&ScriptParams[3];

    if (Do3dCheck)
    {
        DepthFromTarget = *(float *)&ScriptParams[4];
        HighlightArea = ScriptParams[5];
    }
    else
    {
        HighlightArea = ScriptParams[4];
    }

    if (Do3dCheck)
    {
        if (FirstCharPos.x >= TargetCharPos.x - WidthFromTarget &&
            FirstCharPos.x <= TargetCharPos.x + WidthFromTarget &&
            FirstCharPos.y >= TargetCharPos.y - HeightFromTarget &&
            FirstCharPos.y <= TargetCharPos.y + HeightFromTarget &&
            FirstCharPos.z >= TargetCharPos.z - DepthFromTarget && FirstCharPos.z <= TargetCharPos.z + DepthFromTarget)
        {
            IsWithinRange = TRUE;
        }
        else
            IsWithinRange = FALSE;
    }
    else
    {
        if (FirstCharPos.x >= TargetCharPos.x - WidthFromTarget &&
            FirstCharPos.x <= TargetCharPos.x + WidthFromTarget &&
            FirstCharPos.y >= TargetCharPos.y - HeightFromTarget &&
            FirstCharPos.y <= TargetCharPos.y + HeightFromTarget)
        {
            IsWithinRange = TRUE;
        }
        else
            IsWithinRange = FALSE;
    }

    if (IsWithinRange)
    {
        switch (CurrCommand)
        {
        case 242:  // COMMAND_LOCATE_CHAR_ANY_MEANS_CHAR_2D
        case 260:  // COMMAND_LOCATE_CHAR_ANY_MEANS_CHAR_3D
            LatestCmpFlagResult = TRUE;
            break;
        case 243:  // COMMAND_LOCATE_CHAR_ON_FOOT_CHAR_2D
        case 261:  // COMMAND_LOCATE_CHAR_ON_FOOT_CHAR_3D
            if (!pFirstPed->m_nPedFlags.bInVehicle)
                LatestCmpFlagResult = TRUE;
            break;
        case 244:  // COMMAND_LOCATE_CHAR_IN_CAR_CHAR_2D
        case 262:  // COMMAND_LOCATE_CHAR_IN_CAR_CHAR_3D
            if (pFirstPed->m_nPedFlags.bInVehicle)
                LatestCmpFlagResult = TRUE;
            break;
        }
    }

    UpdateCompareFlag(LatestCmpFlagResult);

    if (HighlightArea)
    {
        if (Do3dCheck)
            CTheScripts::HighlightImportantArea((u_native)this + (u_native)PCPointer, TargetCharPos.x - WidthFromTarget,
                                                TargetCharPos.y - HeightFromTarget, TargetCharPos.x + WidthFromTarget,
                                                TargetCharPos.y + HeightFromTarget, TargetCharPos.z);
        else
            CTheScripts::HighlightImportantArea((u_native)this + (u_native)PCPointer, TargetCharPos.x - WidthFromTarget,
                                                TargetCharPos.y - HeightFromTarget, TargetCharPos.x + WidthFromTarget,
                                                TargetCharPos.y + HeightFromTarget, -100.0f);
    }

    if (CTheScripts::DbgFlag)
    {
        if (Do3dCheck)
            CTheScripts::DrawDebugCube(TargetCharPos.x - WidthFromTarget, TargetCharPos.y - HeightFromTarget,
                                       TargetCharPos.z - DepthFromTarget, TargetCharPos.x + WidthFromTarget,
                                       TargetCharPos.y + HeightFromTarget, TargetCharPos.z + DepthFromTarget);
        else
            CTheScripts::DrawDebugSquare(TargetCharPos.x - WidthFromTarget, TargetCharPos.y - HeightFromTarget,
                                         TargetCharPos.x + WidthFromTarget, TargetCharPos.y + HeightFromTarget);
    }
}

void CRunningScript::LocateCharCarCommand(Int32 CurrCommand)
{
    CPed *pFirstPed;
    CVector FirstCharPos;
    CVehicle *pTargetVehicle;
    CVector TargetVehiclePos;
    float WidthFromTarget, HeightFromTarget, DepthFromTarget;
    Bool8 LatestCmpFlagResult = FALSE;
    Bool8 Do3dCheck;
    Bool8 IsWithinRange;
    Int32 HighlightArea;

    switch (CurrCommand)
    {
    case 517:  // COMMAND_LOCATE_CHAR_ANY_MEANS_CAR_3D
    case 518:  // COMMAND_LOCATE_CHAR_ON_FOOT_CAR_3D
    case 519:  // COMMAND_LOCATE_CHAR_IN_CAR_CAR_3D
        Do3dCheck = TRUE;
        break;
    default:
        Do3dCheck = FALSE;
        break;
    }

    if (Do3dCheck)
        CollectParameters(6);
    else
        CollectParameters(5);

    pFirstPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
    pTargetVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[1]);

    if (pFirstPed->m_nPedFlags.bInVehicle && pFirstPed->m_pMyVehicle)
        FirstCharPos = pFirstPed->m_pMyVehicle->GetPosition();
    else
        FirstCharPos = pFirstPed->GetPosition();

    TargetVehiclePos = pTargetVehicle->GetPosition();

    WidthFromTarget = *(float *)&ScriptParams[2];
    HeightFromTarget = *(float *)&ScriptParams[3];

    if (Do3dCheck)
    {
        DepthFromTarget = *(float *)&ScriptParams[4];
        HighlightArea = ScriptParams[5];
    }
    else
    {
        HighlightArea = ScriptParams[4];
    }

    if (Do3dCheck)
    {
        if (FirstCharPos.x >= TargetVehiclePos.x - WidthFromTarget &&
            FirstCharPos.x <= TargetVehiclePos.x + WidthFromTarget &&
            FirstCharPos.y >= TargetVehiclePos.y - HeightFromTarget &&
            FirstCharPos.y <= TargetVehiclePos.y + HeightFromTarget &&
            FirstCharPos.z >= TargetVehiclePos.z - DepthFromTarget &&
            FirstCharPos.z <= TargetVehiclePos.z + DepthFromTarget)
        {
            IsWithinRange = TRUE;
        }
        else
            IsWithinRange = FALSE;
    }
    else
    {
        if (FirstCharPos.x >= TargetVehiclePos.x - WidthFromTarget &&
            FirstCharPos.x <= TargetVehiclePos.x + WidthFromTarget &&
            FirstCharPos.y >= TargetVehiclePos.y - HeightFromTarget &&
            FirstCharPos.y <= TargetVehiclePos.y + HeightFromTarget)
        {
            IsWithinRange = TRUE;
        }
        else
            IsWithinRange = FALSE;
    }

    if (IsWithinRange)
    {
        switch (CurrCommand)
        {
        case 514:  // COMMAND_LOCATE_CHAR_ANY_MEANS_CAR_2D
        case 517:  // COMMAND_LOCATE_CHAR_ANY_MEANS_CAR_3D
            LatestCmpFlagResult = TRUE;
            break;
        case 515:  // COMMAND_LOCATE_CHAR_ON_FOOT_CAR_2D
        case 518:  // COMMAND_LOCATE_CHAR_ON_FOOT_CAR_3D
            if (!pFirstPed->m_nPedFlags.bInVehicle)
                LatestCmpFlagResult = TRUE;
            break;
        case 516:  // COMMAND_LOCATE_CHAR_IN_CAR_CAR_2D
        case 519:  // COMMAND_LOCATE_CHAR_IN_CAR_CAR_3D
            if (pFirstPed->m_nPedFlags.bInVehicle)
                LatestCmpFlagResult = TRUE;
            break;
        }
    }

    UpdateCompareFlag(LatestCmpFlagResult);

    if (HighlightArea)
    {
        if (Do3dCheck)
            CTheScripts::HighlightImportantArea(
                (u_native)this + (u_native)PCPointer, TargetVehiclePos.x - WidthFromTarget,
                TargetVehiclePos.y - HeightFromTarget, TargetVehiclePos.x + WidthFromTarget,
                TargetVehiclePos.y + HeightFromTarget, TargetVehiclePos.z);
        else
            CTheScripts::HighlightImportantArea(
                (u_native)this + (u_native)PCPointer, TargetVehiclePos.x - WidthFromTarget,
                TargetVehiclePos.y - HeightFromTarget, TargetVehiclePos.x + WidthFromTarget,
                TargetVehiclePos.y + HeightFromTarget, -100.0f);
    }

    if (CTheScripts::DbgFlag)
    {
        if (Do3dCheck)
            CTheScripts::DrawDebugCube(TargetVehiclePos.x - WidthFromTarget, TargetVehiclePos.y - HeightFromTarget,
                                       TargetVehiclePos.z - DepthFromTarget, TargetVehiclePos.x + WidthFromTarget,
                                       TargetVehiclePos.y + HeightFromTarget, TargetVehiclePos.z + DepthFromTarget);
        else
            CTheScripts::DrawDebugSquare(TargetVehiclePos.x - WidthFromTarget, TargetVehiclePos.y - HeightFromTarget,
                                         TargetVehiclePos.x + WidthFromTarget, TargetVehiclePos.y + HeightFromTarget);
    }
}

void CRunningScript::LocateCharObjectCommand(Int32 CurrCommand)
{
    CPed *pFirstPed;
    CVector FirstCharPos;
    CObject *pTargetObj;
    CVector TargetObjectPos;
    float WidthFromTarget, HeightFromTarget, DepthFromTarget;
    Bool8 LatestCmpFlagResult = FALSE;
    Bool8 Do3dCheck;
    Bool8 IsWithinRange;
    Int32 HighlightArea;

    switch (CurrCommand)
    {
    case 1140:  // COMMAND_LOCATE_CHAR_ANY_MEANS_OBJECT_3D
    case 1141:  // COMMAND_LOCATE_CHAR_ON_FOOT_OBJECT_3D
    case 1142:  // COMMAND_LOCATE_CHAR_IN_CAR_OBJECT_3D
        Do3dCheck = TRUE;
        break;
    default:
        Do3dCheck = FALSE;
        break;
    }

    if (Do3dCheck)
        CollectParameters(6);
    else
        CollectParameters(5);

    pFirstPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
    pTargetObj = CPools::GetObjectPool().GetAt(ScriptParams[1]);

    if (pFirstPed->m_nPedFlags.bInVehicle && pFirstPed->m_pMyVehicle)
        FirstCharPos = pFirstPed->m_pMyVehicle->GetPosition();
    else
        FirstCharPos = pFirstPed->GetPosition();

    TargetObjectPos = pTargetObj->GetPosition();

    WidthFromTarget = *(float *)&ScriptParams[2];
    HeightFromTarget = *(float *)&ScriptParams[3];

    if (Do3dCheck)
    {
        DepthFromTarget = *(float *)&ScriptParams[4];
        HighlightArea = ScriptParams[5];
    }
    else
    {
        HighlightArea = ScriptParams[4];
    }

    if (Do3dCheck)
    {
        if (FirstCharPos.x >= TargetObjectPos.x - WidthFromTarget &&
            FirstCharPos.x <= TargetObjectPos.x + WidthFromTarget &&
            FirstCharPos.y >= TargetObjectPos.y - HeightFromTarget &&
            FirstCharPos.y <= TargetObjectPos.y + HeightFromTarget &&
            FirstCharPos.z >= TargetObjectPos.z - DepthFromTarget &&
            FirstCharPos.z <= TargetObjectPos.z + DepthFromTarget)
        {
            IsWithinRange = TRUE;
        }
        else
            IsWithinRange = FALSE;
    }
    else
    {
        if (FirstCharPos.x >= TargetObjectPos.x - WidthFromTarget &&
            FirstCharPos.x <= TargetObjectPos.x + WidthFromTarget &&
            FirstCharPos.y >= TargetObjectPos.y - HeightFromTarget &&
            FirstCharPos.y <= TargetObjectPos.y + HeightFromTarget)
        {
            IsWithinRange = TRUE;
        }
        else
            IsWithinRange = FALSE;
    }

    if (IsWithinRange)
    {
        switch (CurrCommand)
        {
        case 1137:  // COMMAND_LOCATE_CHAR_ANY_MEANS_OBJECT_2D
        case 1140:  // COMMAND_LOCATE_CHAR_ANY_MEANS_OBJECT_3D
            LatestCmpFlagResult = TRUE;
            break;
        case 1138:  // COMMAND_LOCATE_CHAR_ON_FOOT_OBJECT_2D
        case 1141:  // COMMAND_LOCATE_CHAR_ON_FOOT_OBJECT_3D
            if (!pFirstPed->m_nPedFlags.bInVehicle)
                LatestCmpFlagResult = TRUE;
            break;
        case 1139:  // COMMAND_LOCATE_CHAR_IN_CAR_OBJECT_2D
        case 1142:  // COMMAND_LOCATE_CHAR_IN_CAR_OBJECT_3D
            if (pFirstPed->m_nPedFlags.bInVehicle)
                LatestCmpFlagResult = TRUE;
            break;
        }
    }

    UpdateCompareFlag(LatestCmpFlagResult);

    if (HighlightArea)
    {
        if (Do3dCheck)
            CTheScripts::HighlightImportantArea(
                (u_native)this + (u_native)PCPointer, TargetObjectPos.x - WidthFromTarget,
                TargetObjectPos.y - HeightFromTarget, TargetObjectPos.x + WidthFromTarget,
                TargetObjectPos.y + HeightFromTarget, TargetObjectPos.z);
        else
            CTheScripts::HighlightImportantArea(
                (u_native)this + (u_native)PCPointer, TargetObjectPos.x - WidthFromTarget,
                TargetObjectPos.y - HeightFromTarget, TargetObjectPos.x + WidthFromTarget,
                TargetObjectPos.y + HeightFromTarget, -100.0f);
    }

    if (CTheScripts::DbgFlag)
    {
        if (Do3dCheck)
            CTheScripts::DrawDebugCube(TargetObjectPos.x - WidthFromTarget, TargetObjectPos.y - HeightFromTarget,
                                       TargetObjectPos.z - DepthFromTarget, TargetObjectPos.x + WidthFromTarget,
                                       TargetObjectPos.y + HeightFromTarget, TargetObjectPos.z + DepthFromTarget);
        else
            CTheScripts::DrawDebugSquare(TargetObjectPos.x - WidthFromTarget, TargetObjectPos.y - HeightFromTarget,
                                         TargetObjectPos.x + WidthFromTarget, TargetObjectPos.y + HeightFromTarget);
    }
}

void CRunningScript::LocateCarCommand(Int32 CurrCommand)
{
    CVehicle *pVehicle;
    CVector VehiclePos;
    float TargetX, TargetY, TargetZ;
    float TargetWidth, TargetHeight, TargetDepth;
    Bool8 LatestCmpFlagResult = FALSE;
    Bool8 Do3dCheck;
    Bool8 SkipRestOfCheck = FALSE;
    Int32 HighlightArea;

    switch (CurrCommand)
    {
    case 431:  // COMMAND_LOCATE_CAR_3D
    case 432:  // COMMAND_LOCATE_STOPPED_CAR_3D
        Do3dCheck = TRUE;
        break;
    default:
        Do3dCheck = FALSE;
        break;
    }

    if (Do3dCheck)
        CollectParameters(8);
    else
        CollectParameters(6);

    pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);

    switch (CurrCommand)
    {
    case 430:  // COMMAND_LOCATE_STOPPED_CAR_2D
    case 432:  // COMMAND_LOCATE_STOPPED_CAR_3D
        if (CTheScripts::IsVehicleStopped(pVehicle) == FALSE)
            SkipRestOfCheck = TRUE;
        break;
    }

    TargetX = *(float *)&ScriptParams[1];
    TargetY = *(float *)&ScriptParams[2];

    if (Do3dCheck)
    {
        TargetZ = *(float *)&ScriptParams[3];
        TargetWidth = *(float *)&ScriptParams[4];
        TargetHeight = *(float *)&ScriptParams[5];
        TargetDepth = *(float *)&ScriptParams[6];
        HighlightArea = ScriptParams[7];
    }
    else
    {
        TargetWidth = *(float *)&ScriptParams[3];
        TargetHeight = *(float *)&ScriptParams[4];
        HighlightArea = ScriptParams[5];
    }

    if (SkipRestOfCheck == FALSE)
    {
        VehiclePos = pVehicle->GetPosition();

        if (Do3dCheck)
        {
            if (VehiclePos.x >= TargetX - TargetWidth && VehiclePos.x <= TargetX + TargetWidth &&
                VehiclePos.y >= TargetY - TargetHeight && VehiclePos.y <= TargetY + TargetHeight &&
                VehiclePos.z >= TargetZ - TargetDepth && VehiclePos.z <= TargetZ + TargetDepth)
            {
                LatestCmpFlagResult = TRUE;
            }
        }
        else
        {
            if (VehiclePos.x >= TargetX - TargetWidth && VehiclePos.x <= TargetX + TargetWidth &&
                VehiclePos.y >= TargetY - TargetHeight && VehiclePos.y <= TargetY + TargetHeight)
            {
                LatestCmpFlagResult = TRUE;
            }
        }
    }

    UpdateCompareFlag(LatestCmpFlagResult);

    if (HighlightArea)
    {
        if (Do3dCheck)
            CTheScripts::HighlightImportantArea((u_native)this + (u_native)PCPointer, TargetX - TargetWidth,
                                                TargetY - TargetHeight, TargetX + TargetWidth, TargetY + TargetHeight,
                                                TargetZ);
        else
            CTheScripts::HighlightImportantArea((u_native)this + (u_native)PCPointer, TargetX - TargetWidth,
                                                TargetY - TargetHeight, TargetX + TargetWidth, TargetY + TargetHeight,
                                                -100.0f);
    }

    if (CTheScripts::DbgFlag)
    {
        if (Do3dCheck)
            CTheScripts::DrawDebugCube(TargetX - TargetWidth, TargetY - TargetHeight, TargetZ - TargetDepth,
                                       TargetX + TargetWidth, TargetY + TargetHeight, TargetZ + TargetDepth);
        else
            CTheScripts::DrawDebugSquare(TargetX - TargetWidth, TargetY - TargetHeight, TargetX + TargetWidth,
                                         TargetY + TargetHeight);
    }
}

void CRunningScript::LocateObjectCommand(Int32 CurrCommand)
{
    CObject *pObj;
    CVector ObjectPos;
    float TargetX, TargetY, TargetZ;
    float TargetWidth, TargetHeight, TargetDepth;
    Bool8 LatestCmpFlagResult = FALSE;
    Bool8 Do3dCheck;
    Int32 HighlightArea;

    switch (CurrCommand)
    {
    case 1254:  // COMMAND_LOCATE_OBJECT_3D
        Do3dCheck = TRUE;
        break;
    default:
        Do3dCheck = FALSE;
        break;
    }

    if (Do3dCheck)
        CollectParameters(8);
    else
        CollectParameters(6);

    pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);

    TargetX = *(float *)&ScriptParams[1];
    TargetY = *(float *)&ScriptParams[2];

    if (Do3dCheck)
    {
        TargetZ = *(float *)&ScriptParams[3];
        TargetWidth = *(float *)&ScriptParams[4];
        TargetHeight = *(float *)&ScriptParams[5];
        TargetDepth = *(float *)&ScriptParams[6];
        HighlightArea = ScriptParams[7];
    }
    else
    {
        TargetWidth = *(float *)&ScriptParams[3];
        TargetHeight = *(float *)&ScriptParams[4];
        HighlightArea = ScriptParams[5];
    }

    ObjectPos = pObj->GetPosition();

    if (Do3dCheck)
    {
        if (ObjectPos.x >= TargetX - TargetWidth && ObjectPos.x <= TargetX + TargetWidth &&
            ObjectPos.y >= TargetY - TargetHeight && ObjectPos.y <= TargetY + TargetHeight &&
            ObjectPos.z >= TargetZ - TargetDepth && ObjectPos.z <= TargetZ + TargetDepth)
        {
            LatestCmpFlagResult = TRUE;
        }
    }
    else
    {
        if (ObjectPos.x >= TargetX - TargetWidth && ObjectPos.x <= TargetX + TargetWidth &&
            ObjectPos.y >= TargetY - TargetHeight && ObjectPos.y <= TargetY + TargetHeight)
        {
            LatestCmpFlagResult = TRUE;
        }
    }

    UpdateCompareFlag(LatestCmpFlagResult);

    if (HighlightArea)
    {
        if (Do3dCheck)
            CTheScripts::HighlightImportantArea((u_native)this + (u_native)PCPointer, TargetX - TargetWidth,
                                                TargetY - TargetHeight, TargetX + TargetWidth, TargetY + TargetHeight,
                                                TargetZ);
        else
            CTheScripts::HighlightImportantArea((u_native)this + (u_native)PCPointer, TargetX - TargetWidth,
                                                TargetY - TargetHeight, TargetX + TargetWidth, TargetY + TargetHeight,
                                                -100.0f);
    }

    if (CTheScripts::DbgFlag)
    {
        if (Do3dCheck)
            CTheScripts::DrawDebugCube(TargetX - TargetWidth, TargetY - TargetHeight, TargetZ - TargetDepth,
                                       TargetX + TargetWidth, TargetY + TargetHeight, TargetZ + TargetDepth);
        else
            CTheScripts::DrawDebugSquare(TargetX - TargetWidth, TargetY - TargetHeight, TargetX + TargetWidth,
                                         TargetY + TargetHeight);
    }
}

// An angled area is the rectangle on the side from point 1 to point 2, DistanceFrom1To4 deep (points 3 and 4 are
// derived); a position is inside when its projections onto both sides fall within them.
void CRunningScript::CharInAngledAreaCheckCommand(Int32 CurrCommand)
{
    CPed *pPed;
    CVector CharPos;

    float TargetX1, TargetY1, TargetZ1;
    float TargetX2, TargetY2, TargetZ2;
    float TargetX3, TargetY3;
    float TargetX4, TargetY4;

    float temp_float;

    Bool8 SkipRestOfCheck = FALSE;
    Bool8 Do3dCheck;
    Bool8 LatestCmpFlagResult = FALSE;
    Bool8 IsWithinRange = FALSE;

    Int32 HighlightArea;
    float CentreZ;

    float DistanceFrom1To4;
    float RadiansBetweenFirstTwoPoints;
    float RadiansBetweenPoints1and4;
    float TestDistance;

    CVector2D vec1To2, vec1To4, vec1ToPed;

    float DistanceFrom1To2, DistanceFrom1To4Test, DistanceFrom1ToPed;

    switch (CurrCommand)
    {
    case 1532:  // COMMAND_IS_CHAR_IN_ANGLED_AREA_3D
    case 1533:  // COMMAND_IS_CHAR_IN_ANGLED_AREA_ON_FOOT_3D
    case 1534:  // COMMAND_IS_CHAR_IN_ANGLED_AREA_IN_CAR_3D
    case 1535:  // COMMAND_IS_CHAR_STOPPED_IN_ANGLED_AREA_3D
    case 1536:  // COMMAND_IS_CHAR_STOPPED_IN_ANGLED_AREA_ON_FOOT_3D
    case 1537:  // COMMAND_IS_CHAR_STOPPED_IN_ANGLED_AREA_IN_CAR_3D
        Do3dCheck = TRUE;
        break;
    default:
        Do3dCheck = FALSE;
        break;
    }

    if (Do3dCheck)
        CollectParameters(9);
    else
        CollectParameters(7);

    pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);

    switch (CurrCommand)
    {
    case 1529:  // COMMAND_IS_CHAR_STOPPED_IN_ANGLED_AREA_2D
    case 1530:  // COMMAND_IS_CHAR_STOPPED_IN_ANGLED_AREA_ON_FOOT_2D
    case 1531:  // COMMAND_IS_CHAR_STOPPED_IN_ANGLED_AREA_IN_CAR_2D
    case 1535:  // COMMAND_IS_CHAR_STOPPED_IN_ANGLED_AREA_3D
    case 1536:  // COMMAND_IS_CHAR_STOPPED_IN_ANGLED_AREA_ON_FOOT_3D
    case 1537:  // COMMAND_IS_CHAR_STOPPED_IN_ANGLED_AREA_IN_CAR_3D
        if (CTheScripts::IsPedStopped(pPed) == FALSE)
            SkipRestOfCheck = TRUE;
        break;
    }

    TargetX1 = *(float *)&ScriptParams[1];
    TargetY1 = *(float *)&ScriptParams[2];

    if (Do3dCheck)
    {
        TargetZ1 = *(float *)&ScriptParams[3];
        TargetX2 = *(float *)&ScriptParams[4];
        TargetY2 = *(float *)&ScriptParams[5];
        TargetZ2 = *(float *)&ScriptParams[6];

        if (TargetZ1 > TargetZ2)
        {
            temp_float = TargetZ1;
            TargetZ1 = TargetZ2;
            TargetZ2 = temp_float;
        }

        DistanceFrom1To4 = *(float *)&ScriptParams[7];
        HighlightArea = ScriptParams[8];
    }
    else
    {
        TargetX2 = *(float *)&ScriptParams[3];
        TargetY2 = *(float *)&ScriptParams[4];
        DistanceFrom1To4 = *(float *)&ScriptParams[5];
        HighlightArea = ScriptParams[6];
    }

    RadiansBetweenFirstTwoPoints = CGeneral::GetRadianAngleBetweenPoints(TargetX1, TargetY1, TargetX2, TargetY2);
    RadiansBetweenPoints1and4 = RadiansBetweenFirstTwoPoints + HALFPI;

    while (RadiansBetweenPoints1and4 < 0.0f)
        RadiansBetweenPoints1and4 += TWOPI;

    while (RadiansBetweenPoints1and4 > TWOPI)
        RadiansBetweenPoints1and4 -= TWOPI;

    TargetX3 = TargetX2 + (DistanceFrom1To4 * CMaths::Sin(RadiansBetweenPoints1and4));
    TargetY3 = TargetY2 - (DistanceFrom1To4 * CMaths::Cos(RadiansBetweenPoints1and4));

    TargetX4 = TargetX1 + (DistanceFrom1To4 * CMaths::Sin(RadiansBetweenPoints1and4));
    TargetY4 = TargetY1 - (DistanceFrom1To4 * CMaths::Cos(RadiansBetweenPoints1and4));

    vec1To2 = CVector2D(TargetX2 - TargetX1, TargetY2 - TargetY1);
    vec1To4 = CVector2D(TargetX4 - TargetX1, TargetY4 - TargetY1);

    DistanceFrom1To2 = vec1To2.Magnitude();
    DistanceFrom1To4Test = vec1To4.Magnitude();

    if (SkipRestOfCheck == FALSE)
    {
        if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
            CharPos = pPed->m_pMyVehicle->GetPosition();
        else
            CharPos = pPed->GetPosition();

        vec1ToPed = CVector2D(CharPos.x - TargetX1, CharPos.y - TargetY1);

        vec1To2.Normalise();
        TestDistance = DotProduct(vec1ToPed, vec1To2);

        if (TestDistance >= 0.0f && TestDistance <= DistanceFrom1To2)
        {
            vec1To4.Normalise();
            TestDistance = DotProduct(vec1ToPed, vec1To4);

            if (TestDistance >= 0.0f && TestDistance <= DistanceFrom1To4Test)
            {
                if (Do3dCheck)
                {
                    if (CharPos.z >= TargetZ1 && CharPos.z <= TargetZ2)
                        IsWithinRange = TRUE;
                }
                else
                    IsWithinRange = TRUE;
            }
        }
    }

    if (IsWithinRange)
    {
        switch (CurrCommand)
        {
        case 1526:  // COMMAND_IS_CHAR_IN_ANGLED_AREA_2D
        case 1529:  // COMMAND_IS_CHAR_STOPPED_IN_ANGLED_AREA_2D
        case 1532:  // COMMAND_IS_CHAR_IN_ANGLED_AREA_3D
        case 1535:  // COMMAND_IS_CHAR_STOPPED_IN_ANGLED_AREA_3D
            LatestCmpFlagResult = TRUE;
            break;
        case 1527:  // COMMAND_IS_CHAR_IN_ANGLED_AREA_ON_FOOT_2D
        case 1530:  // COMMAND_IS_CHAR_STOPPED_IN_ANGLED_AREA_ON_FOOT_2D
        case 1533:  // COMMAND_IS_CHAR_IN_ANGLED_AREA_ON_FOOT_3D
        case 1536:  // COMMAND_IS_CHAR_STOPPED_IN_ANGLED_AREA_ON_FOOT_3D
            if (!pPed->m_nPedFlags.bInVehicle)
                LatestCmpFlagResult = TRUE;
            break;
        case 1528:  // COMMAND_IS_CHAR_IN_ANGLED_AREA_IN_CAR_2D
        case 1531:  // COMMAND_IS_CHAR_STOPPED_IN_ANGLED_AREA_IN_CAR_2D
        case 1534:  // COMMAND_IS_CHAR_IN_ANGLED_AREA_IN_CAR_3D
        case 1537:  // COMMAND_IS_CHAR_STOPPED_IN_ANGLED_AREA_IN_CAR_3D
            if (pPed->m_nPedFlags.bInVehicle)
                LatestCmpFlagResult = TRUE;
            break;
        }
    }

    UpdateCompareFlag(LatestCmpFlagResult);

    if (HighlightArea)
    {
        if (Do3dCheck)
        {
            CentreZ = (TargetZ1 + TargetZ2) * 0.5f;
            CTheScripts::HighlightImportantAngledArea((u_native)this + (u_native)PCPointer, TargetX1, TargetY1,
                                                      TargetX2, TargetY2, TargetX3, TargetY3, TargetX4, TargetY4,
                                                      CentreZ);
        }
        else
            CTheScripts::HighlightImportantAngledArea((u_native)this + (u_native)PCPointer, TargetX1, TargetY1,
                                                      TargetX2, TargetY2, TargetX3, TargetY3, TargetX4, TargetY4,
                                                      -100.0f);
    }

    if (CTheScripts::DbgFlag)
    {
        if (Do3dCheck)
            CTheScripts::DrawDebugAngledCube(TargetX1, TargetY1, TargetZ1, TargetX2, TargetY2, TargetZ2, TargetX3,
                                             TargetY3, TargetX4, TargetY4);
        else
            CTheScripts::DrawDebugAngledSquare(TargetX1, TargetY1, TargetX2, TargetY2, TargetX3, TargetY3, TargetX4,
                                               TargetY4);
    }
}

void CRunningScript::ObjectInAngledAreaCheckCommand(Int32 CurrCommand)
{
    CObject *pObject;
    CVector ObjectPos;

    float TargetX1, TargetY1, TargetZ1;
    float TargetX2, TargetY2, TargetZ2;
    float TargetX3, TargetY3;
    float TargetX4, TargetY4;

    float temp_float;

    Bool8 Do3dCheck;
    Bool8 LatestCmpFlagResult = FALSE;

    Int32 HighlightArea;
    float CentreZ;

    float DistanceFrom1To4;
    float RadiansBetweenFirstTwoPoints;
    float RadiansBetweenPoints1and4;
    float TestDistance;

    CVector2D vec1To2, vec1To4, vec1ToObject;

    float DistanceFrom1To2, DistanceFrom1To4Test, DistanceFrom1ToObject;

    switch (CurrCommand)
    {
    case 2276:  // COMMAND_IS_OBJECT_IN_ANGLED_AREA_3D
        Do3dCheck = TRUE;
        break;
    default:
        Do3dCheck = FALSE;
        break;
    }

    if (Do3dCheck)
        CollectParameters(9);
    else
        CollectParameters(7);

    pObject = CPools::GetObjectPool().GetAt(ScriptParams[0]);

    TargetX1 = *(float *)&ScriptParams[1];
    TargetY1 = *(float *)&ScriptParams[2];

    if (Do3dCheck)
    {
        TargetZ1 = *(float *)&ScriptParams[3];
        TargetX2 = *(float *)&ScriptParams[4];
        TargetY2 = *(float *)&ScriptParams[5];
        TargetZ2 = *(float *)&ScriptParams[6];

        if (TargetZ1 > TargetZ2)
        {
            temp_float = TargetZ1;
            TargetZ1 = TargetZ2;
            TargetZ2 = temp_float;
        }

        DistanceFrom1To4 = *(float *)&ScriptParams[7];
        HighlightArea = ScriptParams[8];
    }
    else
    {
        TargetX2 = *(float *)&ScriptParams[3];
        TargetY2 = *(float *)&ScriptParams[4];
        DistanceFrom1To4 = *(float *)&ScriptParams[5];
        HighlightArea = ScriptParams[6];
    }

    RadiansBetweenFirstTwoPoints = CGeneral::GetRadianAngleBetweenPoints(TargetX1, TargetY1, TargetX2, TargetY2);
    RadiansBetweenPoints1and4 = RadiansBetweenFirstTwoPoints + HALFPI;

    while (RadiansBetweenPoints1and4 < 0.0f)
        RadiansBetweenPoints1and4 += TWOPI;

    while (RadiansBetweenPoints1and4 > TWOPI)
        RadiansBetweenPoints1and4 -= TWOPI;

    TargetX3 = TargetX2 + (DistanceFrom1To4 * CMaths::Sin(RadiansBetweenPoints1and4));
    TargetY3 = TargetY2 - (DistanceFrom1To4 * CMaths::Cos(RadiansBetweenPoints1and4));

    TargetX4 = TargetX1 + (DistanceFrom1To4 * CMaths::Sin(RadiansBetweenPoints1and4));
    TargetY4 = TargetY1 - (DistanceFrom1To4 * CMaths::Cos(RadiansBetweenPoints1and4));

    vec1To2 = CVector2D(TargetX2 - TargetX1, TargetY2 - TargetY1);
    vec1To4 = CVector2D(TargetX4 - TargetX1, TargetY4 - TargetY1);

    DistanceFrom1To2 = vec1To2.Magnitude();
    DistanceFrom1To4Test = vec1To4.Magnitude();

    ObjectPos = pObject->GetPosition();

    vec1ToObject = CVector2D(ObjectPos.x - TargetX1, ObjectPos.y - TargetY1);

    vec1To2.Normalise();
    TestDistance = DotProduct(vec1ToObject, vec1To2);

    if (TestDistance >= 0.0f && TestDistance <= DistanceFrom1To2)
    {
        vec1To4.Normalise();
        TestDistance = DotProduct(vec1ToObject, vec1To4);

        if (TestDistance >= 0.0f && TestDistance <= DistanceFrom1To4Test)
        {
            if (Do3dCheck)
            {
                if (ObjectPos.z >= TargetZ1 && ObjectPos.z <= TargetZ2)
                    LatestCmpFlagResult = TRUE;
            }
            else
                LatestCmpFlagResult = TRUE;
        }
    }

    UpdateCompareFlag(LatestCmpFlagResult);

    if (HighlightArea)
    {
        if (Do3dCheck)
        {
            CentreZ = (TargetZ1 + TargetZ2) * 0.5f;
            CTheScripts::HighlightImportantAngledArea((u_native)this + (u_native)PCPointer, TargetX1, TargetY1,
                                                      TargetX2, TargetY2, TargetX3, TargetY3, TargetX4, TargetY4,
                                                      CentreZ);
        }
        else
            CTheScripts::HighlightImportantAngledArea((u_native)this + (u_native)PCPointer, TargetX1, TargetY1,
                                                      TargetX2, TargetY2, TargetX3, TargetY3, TargetX4, TargetY4,
                                                      -100.0f);
    }

    if (CTheScripts::DbgFlag)
    {
        if (Do3dCheck)
            CTheScripts::DrawDebugAngledCube(TargetX1, TargetY1, TargetZ1, TargetX2, TargetY2, TargetZ2, TargetX3,
                                             TargetY3, TargetX4, TargetY4);
        else
            CTheScripts::DrawDebugAngledSquare(TargetX1, TargetY1, TargetX2, TargetY2, TargetX3, TargetY3, TargetX4,
                                               TargetY4);
    }
}

void CRunningScript::FlameInAngledAreaCheckCommand(Int32 CurrCommand)
{
    CVector FlamePos;
    UInt16 FlameLoop;

    float TargetX1, TargetY1, TargetZ1;
    float TargetX2, TargetY2, TargetZ2;
    float TargetX3, TargetY3;
    float TargetX4, TargetY4;

    float temp_float;

    Bool8 Do3dCheck;
    Bool8 LatestCmpFlagResult = FALSE;

    Int32 HighlightArea;
    float CentreZ;

    float DistanceFrom1To4;
    float RadiansBetweenFirstTwoPoints;
    float RadiansBetweenPoints1and4;
    float TestDistance;

    CVector2D vec1To2, vec1To4, vec1ToFlame;

    float DistanceFrom1To2, DistanceFrom1To4Test, DistanceFrom1ToFlame;

    switch (CurrCommand)
    {
    case 1838:  // COMMAND_IS_FLAME_IN_ANGLED_AREA_3D
        Do3dCheck = TRUE;
        break;
    default:
        Do3dCheck = FALSE;
        break;
    }

    if (Do3dCheck)
        CollectParameters(8);
    else
        CollectParameters(6);

    TargetX1 = *(float *)&ScriptParams[0];
    TargetY1 = *(float *)&ScriptParams[1];

    if (Do3dCheck)
    {
        TargetZ1 = *(float *)&ScriptParams[2];
        TargetX2 = *(float *)&ScriptParams[3];
        TargetY2 = *(float *)&ScriptParams[4];
        TargetZ2 = *(float *)&ScriptParams[5];

        if (TargetZ1 > TargetZ2)
        {
            temp_float = TargetZ1;
            TargetZ1 = TargetZ2;
            TargetZ2 = temp_float;
        }

        DistanceFrom1To4 = *(float *)&ScriptParams[6];
        HighlightArea = ScriptParams[7];
    }
    else
    {
        TargetX2 = *(float *)&ScriptParams[2];
        TargetY2 = *(float *)&ScriptParams[3];
        DistanceFrom1To4 = *(float *)&ScriptParams[4];
        HighlightArea = ScriptParams[5];
    }

    RadiansBetweenFirstTwoPoints = CGeneral::GetRadianAngleBetweenPoints(TargetX1, TargetY1, TargetX2, TargetY2);
    RadiansBetweenPoints1and4 = RadiansBetweenFirstTwoPoints + HALFPI;

    while (RadiansBetweenPoints1and4 < 0.0f)
        RadiansBetweenPoints1and4 += TWOPI;

    while (RadiansBetweenPoints1and4 > TWOPI)
        RadiansBetweenPoints1and4 -= TWOPI;

    TargetX3 = TargetX2 + (DistanceFrom1To4 * CMaths::Sin(RadiansBetweenPoints1and4));
    TargetY3 = TargetY2 - (DistanceFrom1To4 * CMaths::Cos(RadiansBetweenPoints1and4));

    TargetX4 = TargetX1 + (DistanceFrom1To4 * CMaths::Sin(RadiansBetweenPoints1and4));
    TargetY4 = TargetY1 - (DistanceFrom1To4 * CMaths::Cos(RadiansBetweenPoints1and4));

    vec1To2 = CVector2D(TargetX2 - TargetX1, TargetY2 - TargetY1);
    vec1To4 = CVector2D(TargetX4 - TargetX1, TargetY4 - TargetY1);

    DistanceFrom1To2 = vec1To2.Magnitude();
    DistanceFrom1To4Test = vec1To4.Magnitude();

    // every shot in ShotInfo.cpp's gaShotInfo[100] that may be a flame
    FlameLoop = 0;
    while (FlameLoop < 100 && LatestCmpFlagResult == FALSE)
    {
        if (CShotInfo::GetPositionOfPossibleFlame(FlameLoop, FlamePos))
        {
            vec1ToFlame = CVector2D(FlamePos.x - TargetX1, FlamePos.y - TargetY1);

            vec1To2.Normalise();
            TestDistance = DotProduct(vec1ToFlame, vec1To2);

            if (TestDistance >= 0.0f && TestDistance <= DistanceFrom1To2)
            {
                vec1To4.Normalise();
                TestDistance = DotProduct(vec1ToFlame, vec1To4);

                if (TestDistance >= 0.0f && TestDistance <= DistanceFrom1To4Test)
                {
                    if (Do3dCheck)
                    {
                        if (FlamePos.z >= TargetZ1 && FlamePos.z <= TargetZ2)
                            LatestCmpFlagResult = TRUE;
                    }
                    else
                        LatestCmpFlagResult = TRUE;
                }
            }
        }

        FlameLoop++;
    }

    UpdateCompareFlag(LatestCmpFlagResult);

    if (HighlightArea)
    {
        if (Do3dCheck)
        {
            CentreZ = (TargetZ1 + TargetZ2) * 0.5f;
            CTheScripts::HighlightImportantAngledArea((u_native)this + (u_native)PCPointer, TargetX1, TargetY1,
                                                      TargetX2, TargetY2, TargetX3, TargetY3, TargetX4, TargetY4,
                                                      CentreZ);
        }
        else
            CTheScripts::HighlightImportantAngledArea((u_native)this + (u_native)PCPointer, TargetX1, TargetY1,
                                                      TargetX2, TargetY2, TargetX3, TargetY3, TargetX4, TargetY4,
                                                      -100.0f);
    }

    if (CTheScripts::DbgFlag)
    {
        if (Do3dCheck)
            CTheScripts::DrawDebugAngledCube(TargetX1, TargetY1, TargetZ1, TargetX2, TargetY2, TargetZ2, TargetX3,
                                             TargetY3, TargetX4, TargetY4);
        else
            CTheScripts::DrawDebugAngledSquare(TargetX1, TargetY1, TargetX2, TargetY2, TargetX3, TargetY3, TargetX4,
                                               TargetY4);
    }
}

void CRunningScript::CharInAreaCheckCommand(Int32 CurrCommand)
{
    CPed *pPed;
    CVector CharPos;

    float TargetX1, TargetY1, TargetZ1;
    float TargetX2, TargetY2, TargetZ2;
    float temp_float;

    Bool8 SkipRestOfCheck = FALSE;
    Bool8 Do3dCheck;
    Bool8 LatestCmpFlagResult = FALSE;
    Bool8 IsWithinRange;

    Int32 HighlightArea;
    float CentreZ;

    switch (CurrCommand)
    {
    case 164:  // COMMAND_IS_CHAR_IN_AREA_3D
    case 422:  // COMMAND_IS_CHAR_IN_AREA_ON_FOOT_3D
    case 423:  // COMMAND_IS_CHAR_IN_AREA_IN_CAR_3D
    case 424:  // COMMAND_IS_CHAR_STOPPED_IN_AREA_3D
    case 425:  // COMMAND_IS_CHAR_STOPPED_IN_AREA_ON_FOOT_3D
    case 426:  // COMMAND_IS_CHAR_STOPPED_IN_AREA_IN_CAR_3D
        Do3dCheck = TRUE;
        break;
    default:
        Do3dCheck = FALSE;
        break;
    }

    if (Do3dCheck)
        CollectParameters(8);
    else
        CollectParameters(6);

    pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);

    if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
        CharPos = pPed->m_pMyVehicle->GetPosition();
    else
        CharPos = pPed->GetPosition();

    switch (CurrCommand)
    {
    case 419:  // COMMAND_IS_CHAR_STOPPED_IN_AREA_2D
    case 420:  // COMMAND_IS_CHAR_STOPPED_IN_AREA_ON_FOOT_2D
    case 421:  // COMMAND_IS_CHAR_STOPPED_IN_AREA_IN_CAR_2D
    case 424:  // COMMAND_IS_CHAR_STOPPED_IN_AREA_3D
    case 425:  // COMMAND_IS_CHAR_STOPPED_IN_AREA_ON_FOOT_3D
    case 426:  // COMMAND_IS_CHAR_STOPPED_IN_AREA_IN_CAR_3D
        if (CTheScripts::IsPedStopped(pPed) == FALSE)
            SkipRestOfCheck = TRUE;
        break;
    }

    TargetX1 = *(float *)&ScriptParams[1];
    TargetY1 = *(float *)&ScriptParams[2];

    if (Do3dCheck)
    {
        TargetZ1 = *(float *)&ScriptParams[3];
        TargetX2 = *(float *)&ScriptParams[4];
        TargetY2 = *(float *)&ScriptParams[5];
        TargetZ2 = *(float *)&ScriptParams[6];

        if (TargetZ1 > TargetZ2)
        {
            temp_float = TargetZ1;
            TargetZ1 = TargetZ2;
            TargetZ2 = temp_float;
        }

        HighlightArea = ScriptParams[7];
    }
    else
    {
        TargetX2 = *(float *)&ScriptParams[3];
        TargetY2 = *(float *)&ScriptParams[4];
        HighlightArea = ScriptParams[5];
    }

    if (TargetX1 > TargetX2)
    {
        temp_float = TargetX1;
        TargetX1 = TargetX2;
        TargetX2 = temp_float;
    }

    if (TargetY1 > TargetY2)
    {
        temp_float = TargetY1;
        TargetY1 = TargetY2;
        TargetY2 = temp_float;
    }

    if (SkipRestOfCheck == FALSE)
    {
        if (Do3dCheck)
        {
            if (CharPos.x >= TargetX1 && CharPos.x <= TargetX2 && CharPos.y >= TargetY1 && CharPos.y <= TargetY2 &&
                CharPos.z >= TargetZ1 && CharPos.z <= TargetZ2)
                IsWithinRange = TRUE;
            else
                IsWithinRange = FALSE;
        }
        else
        {
            if (CharPos.x >= TargetX1 && CharPos.x <= TargetX2 && CharPos.y >= TargetY1 && CharPos.y <= TargetY2)
                IsWithinRange = TRUE;
            else
                IsWithinRange = FALSE;
        }
    }
    else
        IsWithinRange = FALSE;

    if (IsWithinRange)
    {
        switch (CurrCommand)
        {
        case 163:  // COMMAND_IS_CHAR_IN_AREA_2D
        case 164:  // COMMAND_IS_CHAR_IN_AREA_3D
        case 419:  // COMMAND_IS_CHAR_STOPPED_IN_AREA_2D
        case 424:  // COMMAND_IS_CHAR_STOPPED_IN_AREA_3D
            LatestCmpFlagResult = TRUE;
            break;
        case 417:  // COMMAND_IS_CHAR_IN_AREA_ON_FOOT_2D
        case 420:  // COMMAND_IS_CHAR_STOPPED_IN_AREA_ON_FOOT_2D
        case 422:  // COMMAND_IS_CHAR_IN_AREA_ON_FOOT_3D
        case 425:  // COMMAND_IS_CHAR_STOPPED_IN_AREA_ON_FOOT_3D
            if (!pPed->m_nPedFlags.bInVehicle)
                LatestCmpFlagResult = TRUE;
            break;
        case 418:  // COMMAND_IS_CHAR_IN_AREA_IN_CAR_2D
        case 421:  // COMMAND_IS_CHAR_STOPPED_IN_AREA_IN_CAR_2D
        case 423:  // COMMAND_IS_CHAR_IN_AREA_IN_CAR_3D
        case 426:  // COMMAND_IS_CHAR_STOPPED_IN_AREA_IN_CAR_3D
            if (pPed->m_nPedFlags.bInVehicle)
                LatestCmpFlagResult = TRUE;
            break;
        }
    }

    UpdateCompareFlag(LatestCmpFlagResult);

    if (HighlightArea)
    {
        if (Do3dCheck)
        {
            CentreZ = (TargetZ1 + TargetZ2) * 0.5f;
            CTheScripts::HighlightImportantArea((u_native)this + (u_native)PCPointer, TargetX1, TargetY1, TargetX2,
                                                TargetY2, CentreZ);
        }
        else
            CTheScripts::HighlightImportantArea((u_native)this + (u_native)PCPointer, TargetX1, TargetY1, TargetX2,
                                                TargetY2, -100.0f);
    }

    if (CTheScripts::DbgFlag)
    {
        if (Do3dCheck)
            CTheScripts::DrawDebugCube(TargetX1, TargetY1, TargetZ1, TargetX2, TargetY2, TargetZ2);
        else
            CTheScripts::DrawDebugSquare(TargetX1, TargetY1, TargetX2, TargetY2);
    }
}

void CRunningScript::CarInAreaCheckCommand(Int32 CurrCommand)
{
    CVehicle *pVehicle;
    CVector VehiclePos;

    float TargetX1, TargetY1, TargetZ1;
    float TargetX2, TargetY2, TargetZ2;
    float temp_float;

    Bool8 SkipRestOfCheck = FALSE;
    Bool8 Do3dCheck;
    Bool8 LatestCmpFlagResult = FALSE;

    Int32 HighlightArea;
    float CentreZ;

    switch (CurrCommand)
    {
    case 177:  // COMMAND_IS_CAR_IN_AREA_3D
    case 428:  // COMMAND_IS_CAR_STOPPED_IN_AREA_3D
        Do3dCheck = TRUE;
        break;
    default:
        Do3dCheck = FALSE;
        break;
    }

    if (Do3dCheck)
        CollectParameters(8);
    else
        CollectParameters(6);

    pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);

    switch (CurrCommand)
    {
    case 427:  // COMMAND_IS_CAR_STOPPED_IN_AREA_2D
    case 428:  // COMMAND_IS_CAR_STOPPED_IN_AREA_3D
        if (CTheScripts::IsVehicleStopped(pVehicle) == FALSE)
            SkipRestOfCheck = TRUE;
        break;
    }

    TargetX1 = *(float *)&ScriptParams[1];
    TargetY1 = *(float *)&ScriptParams[2];

    if (Do3dCheck)
    {
        TargetZ1 = *(float *)&ScriptParams[3];
        TargetX2 = *(float *)&ScriptParams[4];
        TargetY2 = *(float *)&ScriptParams[5];
        TargetZ2 = *(float *)&ScriptParams[6];

        if (TargetZ1 > TargetZ2)
        {
            temp_float = TargetZ1;
            TargetZ1 = TargetZ2;
            TargetZ2 = temp_float;
        }

        HighlightArea = ScriptParams[7];
    }
    else
    {
        TargetX2 = *(float *)&ScriptParams[3];
        TargetY2 = *(float *)&ScriptParams[4];
        HighlightArea = ScriptParams[5];
    }

    if (TargetX1 > TargetX2)
    {
        temp_float = TargetX1;
        TargetX1 = TargetX2;
        TargetX2 = temp_float;
    }

    if (TargetY1 > TargetY2)
    {
        temp_float = TargetY1;
        TargetY1 = TargetY2;
        TargetY2 = temp_float;
    }

    if (SkipRestOfCheck == FALSE)
    {
        VehiclePos = pVehicle->GetPosition();

        if (Do3dCheck)
        {
            if (VehiclePos.x >= TargetX1 && VehiclePos.x <= TargetX2 && VehiclePos.y >= TargetY1 &&
                VehiclePos.y <= TargetY2 && VehiclePos.z >= TargetZ1 && VehiclePos.z <= TargetZ2)
                LatestCmpFlagResult = TRUE;
        }
        else
        {
            if (VehiclePos.x >= TargetX1 && VehiclePos.x <= TargetX2 && VehiclePos.y >= TargetY1 &&
                VehiclePos.y <= TargetY2)
                LatestCmpFlagResult = TRUE;
        }
    }

    UpdateCompareFlag(LatestCmpFlagResult);

    if (HighlightArea)
    {
        if (Do3dCheck)
        {
            CentreZ = (TargetZ1 + TargetZ2) * 0.5f;
            CTheScripts::HighlightImportantArea((u_native)this + (u_native)PCPointer, TargetX1, TargetY1, TargetX2,
                                                TargetY2, CentreZ);
        }
        else
            CTheScripts::HighlightImportantArea((u_native)this + (u_native)PCPointer, TargetX1, TargetY1, TargetX2,
                                                TargetY2, -100.0f);
    }

    if (CTheScripts::DbgFlag)
    {
        if (Do3dCheck)
            CTheScripts::DrawDebugCube(TargetX1, TargetY1, TargetZ1, TargetX2, TargetY2, TargetZ2);
        else
            CTheScripts::DrawDebugSquare(TargetX1, TargetY1, TargetX2, TargetY2);
    }
}

void CRunningScript::ObjectInAreaCheckCommand(Int32 CurrCommand)
{
    CObject *pObj;
    CVector ObjectPos;

    float TargetX1, TargetY1, TargetZ1;
    float TargetX2, TargetY2, TargetZ2;
    float temp_float;

    Bool8 Do3dCheck;
    Bool8 LatestCmpFlagResult = FALSE;

    Int32 HighlightArea;
    float CentreZ;

    switch (CurrCommand)
    {
    case 1258:  // COMMAND_IS_OBJECT_IN_AREA_3D
        Do3dCheck = TRUE;
        break;
    default:
        Do3dCheck = FALSE;
        break;
    }

    if (Do3dCheck)
        CollectParameters(8);
    else
        CollectParameters(6);

    pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);

    TargetX1 = *(float *)&ScriptParams[1];
    TargetY1 = *(float *)&ScriptParams[2];

    if (Do3dCheck)
    {
        TargetZ1 = *(float *)&ScriptParams[3];
        TargetX2 = *(float *)&ScriptParams[4];
        TargetY2 = *(float *)&ScriptParams[5];
        TargetZ2 = *(float *)&ScriptParams[6];

        if (TargetZ1 > TargetZ2)
        {
            temp_float = TargetZ1;
            TargetZ1 = TargetZ2;
            TargetZ2 = temp_float;
        }

        HighlightArea = ScriptParams[7];
    }
    else
    {
        TargetX2 = *(float *)&ScriptParams[3];
        TargetY2 = *(float *)&ScriptParams[4];
        HighlightArea = ScriptParams[5];
    }

    if (TargetX1 > TargetX2)
    {
        temp_float = TargetX1;
        TargetX1 = TargetX2;
        TargetX2 = temp_float;
    }

    if (TargetY1 > TargetY2)
    {
        temp_float = TargetY1;
        TargetY1 = TargetY2;
        TargetY2 = temp_float;
    }

    ObjectPos = pObj->GetPosition();

    if (Do3dCheck)
    {
        if (ObjectPos.x >= TargetX1 && ObjectPos.x <= TargetX2 && ObjectPos.y >= TargetY1 && ObjectPos.y <= TargetY2 &&
            ObjectPos.z >= TargetZ1 && ObjectPos.z <= TargetZ2)
            LatestCmpFlagResult = TRUE;
    }
    else
    {
        if (ObjectPos.x >= TargetX1 && ObjectPos.x <= TargetX2 && ObjectPos.y >= TargetY1 && ObjectPos.y <= TargetY2)
            LatestCmpFlagResult = TRUE;
    }

    UpdateCompareFlag(LatestCmpFlagResult);

    if (HighlightArea)
    {
        if (Do3dCheck)
        {
            CentreZ = (TargetZ1 + TargetZ2) * 0.5f;
            CTheScripts::HighlightImportantArea((u_native)this + (u_native)PCPointer, TargetX1, TargetY1, TargetX2,
                                                TargetY2, CentreZ);
        }
        else
            CTheScripts::HighlightImportantArea((u_native)this + (u_native)PCPointer, TargetX1, TargetY1, TargetX2,
                                                TargetY2, -100.0f);
    }

    if (CTheScripts::DbgFlag)
    {
        if (Do3dCheck)
            CTheScripts::DrawDebugCube(TargetX1, TargetY1, TargetZ1, TargetX2, TargetY2, TargetZ2);
        else
            CTheScripts::DrawDebugSquare(TargetX1, TargetY1, TargetX2, TargetY2);
    }
}

void CRunningScript::DoDeatharrestCheck()
{
    if (DeatharrestCheckEnabled && CTheScripts::OnAMissionFlag &&
        *(Int32 *)&CTheScripts::ScriptSpace[CTheScripts::OnAMissionFlag] == 1)
    {
        if (CWorld::Players[CWorld::PlayerInFocus].IsRestartingAfterDeath() ||
            CWorld::Players[CWorld::PlayerInFocus].IsRestartingAfterArrest())
        {
            if (AllowMissionReplay == 7 || AllowMissionReplay == 0)
            {
                // return to where the outermost gosub was called from, and leave the mission
                while (StackDepth > 1)
                    StackDepth--;

                StackDepth--;
                PCPointer = PCStack[StackDepth];

                CMessages::ClearSmallMessagesOnly();

                *(Int32 *)&CTheScripts::ScriptSpace[CTheScripts::OnAMissionFlag] = 0;

                DoneDeatharrest = TRUE;

                ActivateTime = 0;
            }
        }
    }
}

Int16 CRunningScript::GetPadState(UInt16 PadNumber, UInt16 ButtonNumber)
{
    CPad *pPad;

    switch (PadNumber)
    {
    case 0:
        pPad = CPad::GetPad(0);
        break;
    default:
        return 0;
    }

    switch (ButtonNumber)
    {
    case 0:
        return pPad->GetLeftStickX();
    case 1:
        return pPad->GetLeftStickY();
    case 2:
        return pPad->GetRightStickX();
    case 3:
        return pPad->GetRightStickY();
    case 4:
        return pPad->GetLeftShoulder1();
    case 5:
        return pPad->GetLeftShoulder2();
    case 6:
        return pPad->GetRightShoulder1();
    case 7:
        return pPad->GetRightShoulder2();
    case 8:
        return pPad->GetDPadUp();
    case 9:
        return pPad->GetDPadDown();
    case 10:
        return pPad->GetDPadLeft();
    case 11:
        return pPad->GetDPadRight();
    case 12:
        return pPad->GetStart();
    case 13:
        return pPad->GetSelect();
    case 14:
        return pPad->GetButtonSquare();
    case 15:
        return pPad->GetButtonTriangle();
    case 16:
        return pPad->GetButtonCross();
    case 17:
        return pPad->GetButtonCircle();
    case 18:
        return pPad->GetShockButtonL();
    case 19:
        return pPad->GetShockButtonR();
    }

    return 0;
}

void CTheScripts::DrawDebugSquare(float X1, float Y1, float X2, float Y2)
{
    CVector LinePoint1;
    CVector LinePoint2;
    CVector LinePoint3;
    CVector LinePoint4;
    CColPoint TestColPoint;
    CEntity *TestEntity;

    LinePoint1.x = X1;
    LinePoint1.y = Y1;
    LinePoint1.z = -1000.0f;
    CWorld::ProcessVerticalLine(LinePoint1, 1000.0f, TestColPoint, TestEntity, true, false, false, false, true, false,
                                NULL);
    LinePoint1.z = TestColPoint.GetPosition().z + 2.0f;

    LinePoint2.x = X2;
    LinePoint2.y = Y1;
    LinePoint2.z = -1000.0f;
    CWorld::ProcessVerticalLine(LinePoint2, 1000.0f, TestColPoint, TestEntity, true, false, false, false, true, false,
                                NULL);
    LinePoint2.z = TestColPoint.GetPosition().z + 2.0f;

    LinePoint3.x = X2;
    LinePoint3.y = Y2;
    LinePoint3.z = -1000.0f;
    CWorld::ProcessVerticalLine(LinePoint3, 1000.0f, TestColPoint, TestEntity, true, false, false, false, true, false,
                                NULL);
    LinePoint3.z = TestColPoint.GetPosition().z + 2.0f;

    LinePoint4.x = X1;
    LinePoint4.y = Y2;
    LinePoint4.z = -1000.0f;
    CWorld::ProcessVerticalLine(LinePoint4, 1000.0f, TestColPoint, TestEntity, true, false, false, false, true, false,
                                NULL);
    LinePoint4.z = TestColPoint.GetPosition().z + 2.0f;

    ScriptDebugLine3D(LinePoint1.x, LinePoint1.y, LinePoint1.z, LinePoint2.x, LinePoint2.y, LinePoint2.z, DbgLineColour,
                      DbgLineColour);
    ScriptDebugLine3D(LinePoint2.x, LinePoint2.y, LinePoint2.z, LinePoint3.x, LinePoint3.y, LinePoint3.z, DbgLineColour,
                      DbgLineColour);
    ScriptDebugLine3D(LinePoint3.x, LinePoint3.y, LinePoint3.z, LinePoint4.x, LinePoint4.y, LinePoint4.z, DbgLineColour,
                      DbgLineColour);
    ScriptDebugLine3D(LinePoint4.x, LinePoint4.y, LinePoint4.z, LinePoint1.x, LinePoint1.y, LinePoint1.z, DbgLineColour,
                      DbgLineColour);
}

void CTheScripts::DrawDebugAngledSquare(float X1, float Y1, float X2, float Y2, float X3, float Y3, float X4, float Y4)
{
    CVector LinePoint1;
    CVector LinePoint2;
    CVector LinePoint3;
    CVector LinePoint4;
    CColPoint TestColPoint;
    CEntity *TestEntity;

    LinePoint1.x = X1;
    LinePoint1.y = Y1;
    LinePoint1.z = -1000.0f;
    CWorld::ProcessVerticalLine(LinePoint1, 1000.0f, TestColPoint, TestEntity, true, false, false, false, true, false,
                                NULL);
    LinePoint1.z = TestColPoint.GetPosition().z + 2.0f;

    LinePoint2.x = X2;
    LinePoint2.y = Y2;
    LinePoint2.z = -1000.0f;
    CWorld::ProcessVerticalLine(LinePoint2, 1000.0f, TestColPoint, TestEntity, true, false, false, false, true, false,
                                NULL);
    LinePoint2.z = TestColPoint.GetPosition().z + 2.0f;

    LinePoint3.x = X3;
    LinePoint3.y = Y3;
    LinePoint3.z = -1000.0f;
    CWorld::ProcessVerticalLine(LinePoint3, 1000.0f, TestColPoint, TestEntity, true, false, false, false, true, false,
                                NULL);
    LinePoint3.z = TestColPoint.GetPosition().z + 2.0f;

    LinePoint4.x = X4;
    LinePoint4.y = Y4;
    LinePoint4.z = -1000.0f;
    CWorld::ProcessVerticalLine(LinePoint4, 1000.0f, TestColPoint, TestEntity, true, false, false, false, true, false,
                                NULL);
    LinePoint4.z = TestColPoint.GetPosition().z + 2.0f;

    ScriptDebugLine3D(LinePoint1.x, LinePoint1.y, LinePoint1.z, LinePoint2.x, LinePoint2.y, LinePoint2.z, DbgLineColour,
                      DbgLineColour);
    ScriptDebugLine3D(LinePoint2.x, LinePoint2.y, LinePoint2.z, LinePoint3.x, LinePoint3.y, LinePoint3.z, DbgLineColour,
                      DbgLineColour);
    ScriptDebugLine3D(LinePoint3.x, LinePoint3.y, LinePoint3.z, LinePoint4.x, LinePoint4.y, LinePoint4.z, DbgLineColour,
                      DbgLineColour);
    ScriptDebugLine3D(LinePoint4.x, LinePoint4.y, LinePoint4.z, LinePoint1.x, LinePoint1.y, LinePoint1.z, DbgLineColour,
                      DbgLineColour);
}

// the drawing code left no code, only its locals in the DWARF
void CTheScripts::DrawDebugCube(float X1, float Y1, float Z1, float X2, float Y2, float Z2)
{
    CVector LinePointTop1;
    CVector LinePointTop2;
    CVector LinePointTop3;
    CVector LinePointTop4;

    CVector LinePointBottom1;
    CVector LinePointBottom2;
    CVector LinePointBottom3;
    CVector LinePointBottom4;
}

// the drawing code left no code, only its locals in the DWARF
void CTheScripts::DrawDebugAngledCube(float X1, float Y1, float Z1, float X2, float Y2, float Z2, float X3, float Y3,
                                      float X4, float Y4)
{
    CVector LinePointTop1;
    CVector LinePointTop2;
    CVector LinePointTop3;
    CVector LinePointTop4;

    CVector LinePointBottom1;
    CVector LinePointBottom2;
    CVector LinePointBottom3;
    CVector LinePointBottom4;
}

void CTheScripts::ScriptDebugCircle2D(float x, float y, float radiusX, float radiusY, int32 color)
{
    float x1, y1, x2, y2;
    Int16 DarkLine;

    RwIm2DVertex vertexbuffer[2];

    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)NULL);

    DarkLine = (CTimer::GetTimeInMilliseconds() / 64) % 16;

    for (int32 i = 0; i < 16; i++)
    {
        x1 = CMaths::Sin(i * (TWOPI / 16.0f)) * radiusX + x;
        y1 = CMaths::Cos(i * (TWOPI / 16.0f)) * radiusY + y;
        x2 = CMaths::Sin((i + 1) * (TWOPI / 16.0f)) * radiusX + x;
        y2 = CMaths::Cos((i + 1) * (TWOPI / 16.0f)) * radiusY + y;
        RwIm2DVertexSetScreenX(&vertexbuffer[0], x1);
        RwIm2DVertexSetScreenY(&vertexbuffer[0], y1);
        RwIm2DVertexSetScreenX(&vertexbuffer[1], x2);
        RwIm2DVertexSetScreenY(&vertexbuffer[1], y2);
        if (DarkLine == i)
        {
            RwIm2DVertexSetIntRGBA(&vertexbuffer[0], ((color >> 24) & 0xff) * 3 / 4, ((color >> 16) & 0xff) * 3 / 4,
                                   ((color >> 8) & 0xff) * 3 / 4, (color & 0xff) * 3 / 4);
            RwIm2DVertexSetIntRGBA(&vertexbuffer[1], ((color >> 24) & 0xff) * 3 / 4, ((color >> 16) & 0xff) * 3 / 4,
                                   ((color >> 8) & 0xff) * 3 / 4, (color & 0xff) * 3 / 4);
        }
        else
        {
            RwIm2DVertexSetIntRGBA(&vertexbuffer[0], (color >> 24) & 0xff, (color >> 16) & 0xff, (color >> 8) & 0xff,
                                   color & 0xff);
            RwIm2DVertexSetIntRGBA(&vertexbuffer[1], (color >> 24) & 0xff, (color >> 16) & 0xff, (color >> 8) & 0xff,
                                   color & 0xff);
        }

        RwIm2DRenderLine_BUGFIX(vertexbuffer, 2, 0, 1);
    }

    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
}

void CTheScripts::ScriptDebugLine3D(float x1, float y1, float z1, float x2, float y2, float z2, UInt32 Colour1,
                                    UInt32 Colour2)
{
}

void CTheScripts::RenderTheScriptDebugLines()
{
    // its body (a loop over the stored lines, with local C) left no code
    Int16 C;
}

void CTheScripts::ClearSpaceForMissionEntity(const CVector &Coors, CEntity *pEnt)
{
    static CColPoint aTempColPoints[32];

    float Range;
    Int16 NumberOfCollisions;
    Int32 NumOfCollisionsForCurrentEnt;
    CEntity *pCollidingEnts[16];
    CEntity *pCurrentEnt;

    CPed *pPed;
    CVehicle *pVehicle;
    UInt16 loop;

    CBaseModelInfo *pModelInfo;  // unused

    Range = pEnt->GetBoundRadius();

    NumberOfCollisions = 0;

    CWorld::FindObjectsKindaColliding(Coors, Range, false, &NumberOfCollisions, 16, pCollidingEnts, false, true, true,
                                      false, false);

    if (NumberOfCollisions > 0)
    {
        for (loop = 0; loop < NumberOfCollisions; loop++)
        {
            pCurrentEnt = pCollidingEnts[loop];

            if (pCurrentEnt != pEnt)
            {
                // 3 is ENTITY_TYPE_PED: the original spelled the entity types as numbers here (the unit's DWARF has
                // no entity type enum)
                if (pCurrentEnt->GetType() == 3)
                {
                    pPed = (CPed *)pCurrentEnt;

                    if (pPed->m_nPedFlags.bInVehicle)
                        pCollidingEnts[loop] = NULL;
                }
            }
        }

        for (loop = 0; loop < NumberOfCollisions; loop++)
        {
            pCurrentEnt = pCollidingEnts[loop];

            if (pCurrentEnt != pEnt && pCurrentEnt != NULL)
            {
                CColModel &colModel = pEnt->GetColModel();
                CCollisionData *pColData = colModel.GetCollisionData();

                NumOfCollisionsForCurrentEnt = 0;
                if (pColData)
                {
                    float nStoreLines = pColData->m_nNoOfLines;
                    if (nStoreLines > 0)
                        pColData->m_nNoOfLines = 0;

                    NumOfCollisionsForCurrentEnt =
                        CCollision::ProcessColModels(pEnt->GetMatrix(), colModel, pCurrentEnt->GetMatrix(),
                                                     pCurrentEnt->GetColModel(), aTempColPoints, NULL, NULL, false);

                    if (nStoreLines > 0)
                        pColData->m_nNoOfLines = nStoreLines;
                }

                if (NumOfCollisionsForCurrentEnt > 0)
                {
                    switch (pCurrentEnt->GetType())
                    {
                    case 2:  // ENTITY_TYPE_VEHICLE
                        pVehicle = (CVehicle *)pCurrentEnt;

                        if (!pVehicle->m_nVehicleFlags.bIsLocked && pVehicle->CanBeDeleted())
                        {
                            if (pVehicle->pDriver)
                            {
                                CPopulation::RemovePed(pVehicle->pDriver);
                                TIDYREF(pVehicle->pDriver, (CEntity **)&pVehicle->pDriver);
                                pVehicle->pDriver = NULL;
                            }

                            for (int i = 0; i < pVehicle->m_nMaxPassengers; i++)
                            {
                                if (pVehicle->pPassengers[i])
                                {
                                    CPed *pTempPed = pVehicle->pPassengers[i];

                                    pVehicle->RemovePassenger(pTempPed);
                                    CPopulation::RemovePed(pTempPed);
                                }
                            }

                            CCarCtrl::RemoveFromInterestingVehicleList(pVehicle);

                            CWorld::Remove(pVehicle);
                            delete pVehicle;
                        }
                        break;

                    case 3:  // ENTITY_TYPE_PED
                        pPed = (CPed *)pCurrentEnt;

                        if (!pPed->IsPlayer() && pPed->CanBeDeleted())
                            CPopulation::RemovePed(pPed);
                        break;
                    }
                }
            }
        }
    }
}

void CTheScripts::HighlightImportantArea(u_native AreaID, float X1, float Y1, float X2, float Y2, float CentreZ)
{
    float MinX, MaxX, MinY, MaxY;
    CVector Temp;

    MinX = X1;
    MaxX = X2;
    if (X1 > X2)
    {
        MinX = X2;
        MaxX = X1;
    }

    MinY = Y1;
    MaxY = Y2;
    if (Y1 > Y2)
    {
        MinY = Y2;
        MaxY = Y1;
    }

    Temp.x = (MinX + MaxX) * 0.5f;
    Temp.y = (MinY + MaxY) * 0.5f;

    if (CentreZ <= FIND_GROUND_Z_BELOW)
        CentreZ = CWorld::FindGroundZForCoord(Temp.x, Temp.y) + 2.0f;
    Temp.z = CentreZ;

    CShadows::RenderIndicatorShadow(AreaID, SHAD_TYPE_ADDITIVE, NULL, &Temp, MaxX - Temp.x, 0.0f, 0.0f, Temp.y - MaxY,
                                    0);
}

void CTheScripts::HighlightImportantAngledArea(u_native AreaID, float X1, float Y1, float X2, float Y2, float X3,
                                               float Y3, float X4, float Y4, float CentreZ)
{
    float MinX, MaxX, MinY, MaxY;
    CVector Temp;

    float Centre1X, Centre1Y;
    float Centre2X, Centre2Y;
    float Centre3X, Centre3Y;
    float Centre4X, Centre4Y;

    Centre1X = (X1 + X2) * 0.5f;
    Centre1Y = (Y1 + Y2) * 0.5f;

    MinX = Centre1X;
    MaxX = Centre1X;
    MinY = Centre1Y;
    MaxY = Centre1Y;

    Centre2X = (X2 + X3) * 0.5f;
    Centre2Y = (Y2 + Y3) * 0.5f;

    if (Centre2X < MinX)
    {
        MinX = Centre2X;
    }
    else
    {
        if (Centre2X > MaxX)
            MaxX = Centre2X;
    }

    if (Centre2Y < MinY)
    {
        MinY = Centre2Y;
    }
    else
    {
        if (Centre2Y > MaxY)
            MaxY = Centre2Y;
    }

    Centre3X = (X3 + X4) * 0.5f;
    Centre3Y = (Y3 + Y4) * 0.5f;

    if (Centre3X < MinX)
    {
        MinX = Centre3X;
    }
    else
    {
        if (Centre3X > MaxX)
            MaxX = Centre3X;
    }

    if (Centre3Y < MinY)
    {
        MinY = Centre3Y;
    }
    else
    {
        if (Centre3Y > MaxY)
            MaxY = Centre3Y;
    }

    Centre4X = (X1 + X4) * 0.5f;
    Centre4Y = (Y1 + Y4) * 0.5f;

    if (Centre4X < MinX)
    {
        MinX = Centre4X;
    }
    else
    {
        if (Centre4X > MaxX)
            MaxX = Centre4X;
    }

    if (Centre4Y < MinY)
    {
        MinY = Centre4Y;
    }
    else
    {
        if (Centre4Y > MaxY)
            MaxY = Centre4Y;
    }

    Temp.x = (MinX + MaxX) * 0.5f;
    Temp.y = (MinY + MaxY) * 0.5f;

    if (CentreZ <= FIND_GROUND_Z_BELOW)
        CentreZ = CWorld::FindGroundZForCoord(Temp.x, Temp.y);
    Temp.z = CentreZ;

    CShadows::RenderIndicatorShadow(AreaID, SHAD_TYPE_ADDITIVE, NULL, &Temp, MaxX - Temp.x, 0.0f, 0.0f, Temp.y - MaxY,
                                    0);
}

Bool8 CTheScripts::IsPedStopped(CPed *pPedToCheck)
{
    eMoveState PedMoveState;

    if (pPedToCheck->m_nPedFlags.bInVehicle && pPedToCheck->m_pMyVehicle)
    {
        if (pPedToCheck->m_pMyVehicle->GetDistanceTravelled() <= 0.01f * CTimer::GetTimeStep())
            return TRUE;
    }
    else
    {
        if (pPedToCheck->IsPlayer() == TRUE)
        {
            CAnimBlendAssociation *pTempAnim;

            pTempAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPedToCheck->m_pRwObject, ANIM_STD_RUNSTOP1);
            if (pTempAnim)
                return FALSE;
            pTempAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPedToCheck->m_pRwObject, ANIM_STD_RUNSTOP2);
            if (pTempAnim)
                return FALSE;
            pTempAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPedToCheck->m_pRwObject, ANIM_STD_JUMP_LAUNCH);
            if (pTempAnim)
                return FALSE;
            pTempAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPedToCheck->m_pRwObject, ANIM_STD_JUMP_GLIDE);
            if (pTempAnim)
                return FALSE;
        }

        PedMoveState = pPedToCheck->GetMoveState();

        if (PedMoveState > PEDMOVE_TURN_R)
            return FALSE;

        if (pPedToCheck->m_nPedFlags.bIsStanding && !pPedToCheck->m_nPedFlags.bIsInTheAir &&
            !pPedToCheck->m_nPedFlags.bIsLanding)
        {
            if (pPedToCheck->m_extractedVelocity.x == 0.0f && pPedToCheck->m_extractedVelocity.y == 0.0f)
                return TRUE;
        }
    }

    return FALSE;
}

Bool8 CTheScripts::IsVehicleStopped(CVehicle *pVehicleToCheck)
{
    if (pVehicleToCheck->GetDistanceTravelled() <= 0.01f * CMaths::Min(CTimer::GetTimeStep(), CTimer::GetOldTimeStep()))
        return TRUE;
    return FALSE;
}

void CTheScripts::RemoveThisPed(CPed *pPed)
{
    if (pPed)
    {
        bool bIsMissionPed = (pPed->GetCharCreatedBy() == MISSION_CHAR);

        if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
        {
            if (pPed->m_pMyVehicle->pDriver == pPed)
            {
                pPed->m_pMyVehicle->RemoveDriver(false);
                pPed->m_pMyVehicle->SetStatus(STATUS_ABANDONED);
                if (pPed->m_pMyVehicle->m_eDoorLockState == CARLOCK_LOCKED_INITIALLY)
                    pPed->m_pMyVehicle->m_eDoorLockState = CARLOCK_UNLOCKED;
                if (pPed->GetPedType() == PEDTYPE_COP && pPed->m_pMyVehicle->IsLawEnforcementVehicle())
                    pPed->m_pMyVehicle->ChangeLawEnforcerState(FALSE);
            }
            else
            {
                pPed->m_pMyVehicle->RemovePassenger(pPed);
            }
        }

        for (int i = 0; i < MAX_SCRIPT_EFFECT_SYSTEMS; i++)
        {
            if (ScriptEffectSystemArray[i].bUsed)
            {
                if (ScriptEffectSystemArray[i].pFXSystem->GetBoneEntity() == pPed)
                    ScriptEffectSystemArray[i].pFXSystem->ClearParentMat();
            }
        }

        CWorld::RemoveReferencesToDeletedObject(pPed);

        delete pPed;

        if (bIsMissionPed)
            CPopulation::ms_nTotalMissionPeds--;
    }
}

void CTheScripts::CleanUpThisPed(CPed *pPed)
{
    CPedGroup *pPedGroup;
    Bool8 bTellPedToWander = TRUE;

    if (pPed)
    {
        if (pPed->GetCharCreatedBy() == MISSION_CHAR)
        {
            pPed->SetCharCreatedBy(RANDOM_CHAR);

            if (!pPed->m_nPedFlags.bKeepTasksAfterCleanUp)
            {
                if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle && pPed->m_pMyVehicle->pDriver == pPed)
                {
                    bTellPedToWander = FALSE;

                    switch (pPed->m_pMyVehicle->GetVehicleType())
                    {
                    case VEHICLE_TYPE_HELI:
                    {
                        // send it away high over the edge of the map
                        CHeli *pHeli = (CHeli *)pPed->m_pMyVehicle;
                        pHeli->AutoPilot.SetMission(CAutoPilot::MISSION_HELI_FLYTOCOORS);
                        pHeli->AutoPilot.TargetCoors = CVector(10000.0f, -10000.0f, 1000.0f);
                        pHeli->m_LowestFlightHeight = pHeli->m_MinHeightAboveTerrain = 1000.0f;
                        break;
                    }
                    case VEHICLE_TYPE_PLANE:
                    {
                        CPlane *pPlane = (CPlane *)pPed->m_pMyVehicle;
                        pPlane->AutoPilot.SetMission(CAutoPilot::MISSION_PLANE_FLYTOCOORS);
                        pPlane->AutoPilot.TargetCoors = CVector(10000.0f, 10000.0f, 1000.0f);
                        pPlane->m_LowestFlightHeight = pPlane->m_MinHeightAboveTerrain = 1000.0f;
                        break;
                    }
                    default:
                        if (pPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR ||
                            pPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
                        {
                            CCarCtrl::JoinCarWithRoadSystem(pPed->m_pMyVehicle);
                            pPed->m_pMyVehicle->AutoPilot.SetMission(CAutoPilot::MISSION_CRUISE);
                        }
                        break;
                    }
                }

                pPed->SetStayInSamePlaceFlag(false);

                pPedGroup = CPedGroups::GetPedsGroup(pPed);
                if (pPedGroup)
                {
                    if (pPedGroup->GetGroupMembership()->IsFollower(pPed) == true)
                        pPedGroup->GetGroupMembership()->RemoveMember(pPed);
                }

                if (bTellPedToWander)
                {
                    if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
                    {
                        bool bAlreadyAdded = false;

                        if (!bAlreadyAdded)
                        {
                            CEvent *pEvent =
                                pPed->GetPedIntelligence()->GetEventOfType(CEventTypes::EVENT_SCRIPT_COMMAND);
                            if (pEvent)
                            {
                                CEventScriptCommand *pEventScript = (CEventScriptCommand *)pEvent;
                                CTask *pTask = pEventScript->GetTask();
                                if (pTask && pTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_SEQUENCE)
                                    bAlreadyAdded = true;
                            }
                        }

                        if (!bAlreadyAdded)
                        {
                            CTask *pTask = pPed->GetPedIntelligence()->GetTaskPrimary();
                            if (pTask && pTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_SEQUENCE)
                                bAlreadyAdded = true;
                        }

                        if (!bAlreadyAdded)
                        {
                            CTaskComplexSequence *pTaskSequence = new CTaskComplexSequence;
                            CTaskComplexLeaveAnyCar *pTaskLeaveAnyCar = new CTaskComplexLeaveAnyCar(0, true, false);
                            CTaskComplexWander *pTaskWander = CTaskComplexWander::GetWanderTaskByPedType(*pPed);
                            pTaskSequence->AddTask(pTaskLeaveAnyCar);
                            pTaskSequence->AddTask(pTaskWander);
                            CEventScriptCommand event(CTaskManager::TASK_PRIORITY_PRIMARY, pTaskSequence, false);
                            pPed->GetPedIntelligence()->AddEvent(event, false);
                        }
                    }
                    else
                    {
                        bool bAlreadyAdded = false;

                        if (!bAlreadyAdded)
                        {
                            CEvent *pEvent =
                                pPed->GetPedIntelligence()->GetEventOfType(CEventTypes::EVENT_SCRIPT_COMMAND);
                            if (pEvent)
                            {
                                CEventScriptCommand *pEventScript = (CEventScriptCommand *)pEvent;
                                CTask *pTask = pEventScript->GetTask();
                                if (pTask && pTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_WANDER)
                                    bAlreadyAdded = true;
                            }
                        }

                        if (!bAlreadyAdded)
                        {
                            CTask *pTask = pPed->GetPedIntelligence()->GetTaskPrimary();
                            if (pTask && pTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_WANDER)
                                bAlreadyAdded = true;
                        }

                        if (!bAlreadyAdded)
                        {
                            CTaskComplexWander *pTaskWander = CTaskComplexWander::GetWanderTaskByPedType(*pPed);
                            CEventScriptCommand event(CTaskManager::TASK_PRIORITY_PRIMARY, pTaskWander, false);
                            pPed->GetPedIntelligence()->AddEvent(event, false);
                        }
                    }
                }
            }

            CPopulation::ms_nTotalMissionPeds--;
        }
    }
}

void CTheScripts::CleanUpThisVehicle(CVehicle *pVehicle)
{
    if (pVehicle)
    {
        if (pVehicle->GetVehicleCreatedBy() == MISSION_VEHICLE)
        {
            pVehicle->m_nVehicleFlags.bIsLocked = FALSE;
            pVehicle->m_nPhysicalFlags.bInfiniteMass = FALSE;
            pVehicle->m_nPhysicalFlags.bCoorsFrozenByScript = FALSE;
            CCarCtrl::RemoveFromInterestingVehicleList(pVehicle);

            CVehicleRecording::StopPlaybackRecordedCar(pVehicle);

            pVehicle->SetVehicleCreatedBy(RANDOM_VEHICLE, false);
        }
    }
}

void CTheScripts::CleanUpThisObject(CObject *pObj)
{
    if (pObj)
    {
        if (pObj->ObjectCreatedBy == MISSION_OBJECT || pObj->ObjectCreatedBy == MISSION_BRAIN_OBJECT)
        {
            pObj->ObjectCreatedBy = TEMP_OBJECT;
            pObj->m_nEndOfLifeTime = CTimer::GetTimeInMilliseconds() + 20000000;  // about five and a half hours
            pObj->m_nParentModelIndex = -1;
            pObj->m_nObjectFlags.bParentIsACar = FALSE;
            CObject::nNoTempObjects++;
        }
    }
}

void CTheScripts::ReadObjectNamesFromScript()
{
    UInt8 *pCurrentProgramCounter;
    Int16 CurrentCommand;
    Int8 CurrentInt8;
    Int16 CurrentInt16;
    Int32 JumpTo;
    UInt16 ObjectLoop, CharLoop;

    // the main script opens with a GOTO (command, argument type, address) over each header segment: past the global
    // variables to the object names, which follow the second GOTO and a segment byte
    pCurrentProgramCounter = ScriptSpace;

    CurrentCommand = ReadInt16FromScript(pCurrentProgramCounter);
    CurrentInt8 = ReadInt8FromScript(pCurrentProgramCounter);
    JumpTo = ReadInt32FromScript(pCurrentProgramCounter);

    pCurrentProgramCounter = &ScriptSpace[JumpTo];

    CurrentCommand = ReadInt16FromScript(pCurrentProgramCounter);
    CurrentInt8 = ReadInt8FromScript(pCurrentProgramCounter);
    JumpTo = ReadInt32FromScript(pCurrentProgramCounter);
    CurrentInt8 = ReadInt8FromScript(pCurrentProgramCounter);

    NumberOfUsedObjects = ReadInt16FromScript(pCurrentProgramCounter);
    CurrentInt16 = ReadInt16FromScript(pCurrentProgramCounter);

    for (ObjectLoop = 0; ObjectLoop < NumberOfUsedObjects; ObjectLoop++)
    {
        for (CharLoop = 0; CharLoop < 24; CharLoop++)
            UsedObjectArray[ObjectLoop].Name[CharLoop] = ReadInt8FromScript(pCurrentProgramCounter);

        UsedObjectArray[ObjectLoop].Index = 0;
    }
}

void CTheScripts::UpdateObjectIndices()
{
    UInt16 ObjectLoop, ModelLoop = 0;  // ModelLoop unused
    Bool8 Found = false;  // unused

    for (ObjectLoop = 1; ObjectLoop < NumberOfUsedObjects; ObjectLoop++)
    {
        UsedObjectArray[ObjectLoop].Index = -1;
        CModelInfo::GetModelInfo(UsedObjectArray[ObjectLoop].Name, &UsedObjectArray[ObjectLoop].Index);
    }
}

void CTheScripts::ReadMultiScriptFileOffsetsFromScript()
{
    UInt8 *pCurrentProgramCounter;
    Int16 CurrentCommand;
    Int8 CurrentInt8;
    Int32 JumpTo;
    UInt16 loop;

    // follow the header's GOTOs past the global variables and the object names to the mission scripts' segment
    pCurrentProgramCounter = ScriptSpace;

    CurrentCommand = ReadInt16FromScript(pCurrentProgramCounter);
    CurrentInt8 = ReadInt8FromScript(pCurrentProgramCounter);
    JumpTo = ReadInt32FromScript(pCurrentProgramCounter);

    pCurrentProgramCounter = &ScriptSpace[JumpTo];

    CurrentCommand = ReadInt16FromScript(pCurrentProgramCounter);
    CurrentInt8 = ReadInt8FromScript(pCurrentProgramCounter);
    JumpTo = ReadInt32FromScript(pCurrentProgramCounter);

    pCurrentProgramCounter = &ScriptSpace[JumpTo];

    CurrentCommand = ReadInt16FromScript(pCurrentProgramCounter);
    CurrentInt8 = ReadInt8FromScript(pCurrentProgramCounter);
    JumpTo = ReadInt32FromScript(pCurrentProgramCounter);
    CurrentInt8 = ReadInt8FromScript(pCurrentProgramCounter);

    MainScriptSize = ReadInt32FromScript(pCurrentProgramCounter);
    LargestMissionScriptSize = ReadInt32FromScript(pCurrentProgramCounter);
    NumberOfMissionScripts = ReadInt16FromScript(pCurrentProgramCounter);
    NumberOfExclusiveMissionScripts = ReadInt16FromScript(pCurrentProgramCounter);
    LargestNumberOfMissionScriptLocalVariables = ReadInt32FromScript(pCurrentProgramCounter);

    for (loop = 0; loop < NumberOfMissionScripts; loop++)
        MultiScriptArray[loop].StartOfScriptIndex = ReadInt32FromScript(pCurrentProgramCounter);
}
