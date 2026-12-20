#include "script.h"
#include "commands.h"
#include "conversations.h"
#include "remote.h"
#include "../Core/Fire.h"
#include "../Renderer/font.h"
#include "record.h"
#include "../Core/Pad.h"
#include "tag.h"
#include "../Core/ropes.h"
#include "../Task/TaskJumpFall.h"
#include "../Vehicles/WaterLevel.h"
#include "../Core/Game.h"
#include "../Buildings/IplStore.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Maths/Quaternion.h"
#include "../Task/TaskSeekEntity.h"
#include "../Text/messages.h"
#include "../Vehicles/train.h"
#include "../Weapons/WeaponInfo.h"
#include "shopping.h"
#include "../Animation/AnimManager.h"
#include "../Animation/RpAnimBlend.h"
#include "../FrontEnd/Radar.h"
#include "../Task/TaskFlee.h"
#include "../Task/TaskGoTo.h"
#include "Route.h"
#include "../Core/ModelIndices.h"
#include "../Core/zones.h"
#include "../Peds/PedType.h"
#include "../Renderer/2DEffect.h"
#include "cheat.h"
#include "../Core/PS2Keyboard.h"
#include "../Core/Timer.h"
#include "../Task/TaskCarAccessories.h"
#include "../Task/TaskCarUtils.h"
#include "../Vehicles/Automobile.h"
#include "../Vehicles/DamageMgr.h"
#include "../Clothes/clothes.h"
#include "../Maths/Maths.h"
#include "../Objects/BreakObject.h"
#include "../Objects/ObjectData.h"
#include "../Renderer/glass.h"
#include "../Task/TaskAttack.h"
#include "../Event/EventSources.h"
#include "../Animation/AnimBlendAssociation.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/Planes.h"
#include "../Vehicles/Vehicle.h"
#include "../../OSWrapper/OS_BASE/OS/OSSystem.h"
#include "../Core/General.h"
#include "../Core/Pools.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Objects/CutsceneObject.h"
#include "../Objects/Object.h"
#include "../Peds/Ped.h"
#include "../Peds/copped.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/PedGroup.h"
#include "../Peds/population.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PedTaskRecord.h"
#include "../Renderer/Streaming.h"
#include "../Task/TaskBasic.h"
#include "../Task/TaskSecondary.h"
#include "../skeleton/skeleton.h"
#include <string.h>
#include <strings.h>
#include "../Audio/AudioEngine.h"
#include "../FrontEnd/Frontend.h"
#include "../Core/ModelIds.h"

// defined in the save game code (no header declares it)
extern "C" bool IsMissionLoad;
// defined in DamageMgr.cpp (no header declares it)
extern const float DAMAGE_THESHOLD;

void CorrectAspect(float &x, float &y, float &width, float &height)
{
    // f's values are never used (the DWARF lists it at the first line, with no location)
    float f = OS_ScreenGetWidth();
    f = OS_ScreenGetHeight();

    float widthAdjust = (4.0f / 3.0f) / ((float)OS_ScreenGetWidth() / (float)OS_ScreenGetHeight());
    width *= HUD_MULT_X * widthAdjust;
    height *= HUD_MULT_Y;
    x = x * widthAdjust * HUD_MULT_X + (OS_ScreenGetWidth() - OS_ScreenGetHeight() * 4 / 3) * 0.5f;
    y *= HUD_MULT_Y;
}

void CRunningScript::ScriptTaskPickUpObject(Int32 CurrCommand)
{
    CObject *pObj;
    CPed *pPed;
    float NewX, NewY, NewZ;
    CVector TempVec;
    Char AnimName[24], AnimGroupName[16];
    CTask *pTask, *pTaskSecond;

    CollectParameters(7);

    const int iPedID = ScriptParams[0];
    pObj = CPools::GetObjectPool().GetAt(ScriptParams[1]);
    NewX = *(float *)&ScriptParams[2];
    NewY = *(float *)&ScriptParams[3];
    NewZ = *(float *)&ScriptParams[4];
    TempVec = CVector(NewX, NewY, NewZ);
    const uint8 nBone = ScriptParams[5];
    const uint8 nOrientateFlags = ScriptParams[6];
    const AnimationId nAnimId = ANIM_STD_NUM;

    ReadTextLabelFromScript(AnimName, 24);
    ReadTextLabelFromScript(AnimGroupName, 16);

    bool bUseBlankId = false;
    if (strcmp(AnimName, "NULL") == 0)
        bUseBlankId = true;
    else if (strcmp(AnimGroupName, "NULL") == 0)
        bUseBlankId = true;

    Int32 flags;
    CollectParameters(1);
    if (ScriptParams[0])
        flags = ABA_FLAG_ISPARTIAL;
    else
        flags = ABA_FLAG_ISPARTIAL | ABA_FLAG_ISFINISHAUTOREMOVE;

    if (bUseBlankId == true)
        pTask = new CTaskSimpleHoldEntity(pObj, &TempVec, nBone, nOrientateFlags, nAnimId, ANIM_STD_PED, false);
    else
        pTask = new CTaskSimpleHoldEntity(pObj, &TempVec, nBone, nOrientateFlags, AnimName, AnimGroupName, flags);

    if (iPedID != -1)
    {
        pPed = CPools::GetPedPool().GetAt(iPedID);
        if (CurrCommand == 1802)
            pPed->GetPedIntelligence()->AddTaskSecondaryPartialAnim(pTask);
        else
            pPed->GetPedIntelligence()->AddTaskSecondaryAttack(pTask);
        {
            const int iVacantSlot = CPedScriptedTaskRecord::GetVacantSlot();
            CPedScriptedTaskRecord::ms_scriptedTasks[iVacantSlot].Set(pPed, CurrCommand, pTask);
        }
    }
    else
    {
        if (CurrCommand == 1802)
        {
            pTaskSecond =
                new CTaskSimpleAffectSecondaryBehaviour(true, CTaskManager::TASK_SECONDARY_PARTIAL_ANIM, pTask);
            CTaskSequences::ms_taskSequence[CTaskSequences::ms_iActiveSequence].AddTask(pTaskSecond);
        }
    }
}

void CTheScripts::ClearAllSuppressedCarModels()
{
    UInt8 loop;
    for (loop = 0; loop < MAX_SUPPRESSED_VEHICLE_MODELS; loop++)
        SuppressedVehicleModels[loop] = -1;
}

void CTheScripts::AddToSuppressedCarModelArray(Int32 NewCarModel)
{
    UInt8 loop = 0;
    Bool8 bFound = false;
    if (HasCarModelBeenSuppressed(NewCarModel))
        return;

    while ((loop < 40) && (!bFound))
    {
        if (SuppressedVehicleModels[loop] == -1)
        {
            bFound = true;
        }
        else
        {
            loop++;
        }
    }

    // no check of bFound: a full array writes past its end
    SuppressedVehicleModels[loop] = NewCarModel;
}

void CTheScripts::RemoveFromSuppressedCarModelArray(Int32 CarModelToRemove)
{
    UInt8 loop;
    for (loop = 0; loop < MAX_SUPPRESSED_VEHICLE_MODELS; loop++)
    {
        if (SuppressedVehicleModels[loop] == CarModelToRemove)
            SuppressedVehicleModels[loop] = -1;
    }
}

Bool8 CTheScripts::HasCarModelBeenSuppressed(Int32 CarModel)
{
    UInt8 loop;
    for (loop = 0; loop < MAX_SUPPRESSED_VEHICLE_MODELS; loop++)
    {
        if (SuppressedVehicleModels[loop] == CarModel)
            return true;
    }
    return false;
}

void CTheScripts::ClearAllVehicleModelsBlockedByScript()
{
    UInt8 loop;
    for (loop = 0; loop < MAX_VEHICLE_MODELS_BLOCKED; loop++)
        VehicleModelsBlockedByScript[loop] = -1;
}

void CTheScripts::AddToVehicleModelsBlockedByScript(Int32 NewVehicleModel)
{
    UInt8 loop = 0;
    Bool8 bFound = false;
    if (HasVehicleModelBeenBlockedByScript(NewVehicleModel))
        return;

    while ((loop < 20) && (!bFound))
    {
        if (VehicleModelsBlockedByScript[loop] == -1)
        {
            bFound = true;
        }
        else
        {
            loop++;
        }
    }

    // no check of bFound: a full array writes past its end
    VehicleModelsBlockedByScript[loop] = NewVehicleModel;
}

void CTheScripts::RemoveFromVehicleModelsBlockedByScript(Int32 VehicleModelToRemove)
{
    UInt8 loop;
    for (loop = 0; loop < MAX_VEHICLE_MODELS_BLOCKED; loop++)
    {
        if (VehicleModelsBlockedByScript[loop] == VehicleModelToRemove)
            VehicleModelsBlockedByScript[loop] = -1;
    }
}

Bool8 CTheScripts::HasVehicleModelBeenBlockedByScript(Int32 VehicleModel)
{
    UInt8 loop;
    for (loop = 0; loop < MAX_VEHICLE_MODELS_BLOCKED; loop++)
    {
        if (VehicleModelsBlockedByScript[loop] == VehicleModel)
            return true;
    }
    return false;
}

CScriptsForBrains::CScriptsForBrains()
{
    Init();
}

const float default_object_activation_range = 5.0f;

void CScriptsForBrains::Init()
{
    UInt8 loop;

    for (loop = 0; loop < MAX_SCRIPT_BRAINS; loop++)
    {
        ScriptBrainArray[loop].StreamedScriptIndex = -1;

        memset(ScriptBrainArray[loop].ScriptName, 0, 8);

        ScriptBrainArray[loop].TypeOfBrain = -1;
        ScriptBrainArray[loop].ObjectGroupingID = -1;
        ScriptBrainArray[loop].bBrainActive = true;
        ScriptBrainArray[loop].ObjectBrainActivationRange = default_object_activation_range;
    }
}

void CScriptsForBrains::SwitchAllObjectBrainsWithThisID(Int8 object_grouping_id, bool bBrainOn)
{
    if (object_grouping_id < 0)
        return;

    UInt8 loop;
    for (loop = 0; loop < MAX_SCRIPT_BRAINS; loop++)
    {
        if (ScriptBrainArray[loop].ObjectGroupingID == object_grouping_id)
            ScriptBrainArray[loop].bBrainActive = bBrainOn;
    }
}

void CScriptsForBrains::AddNewScriptBrain(Int16 StreamedScriptIndex, Int16 PedModelOrPedGeneratorIndex,
                                          UInt16 Percentage, Int8 BrainType, Int8 object_grouping_id,
                                          float ObjectActivationRange)
{
    Bool8 bFound;
    UInt8 loop;
    UInt8 TotalPercentage = 0;  // unused

    bFound = false;
    loop = 0;
    while (loop < 70 && !bFound)
    {
        if (ScriptBrainArray[loop].StreamedScriptIndex == -1)
            bFound = true;
        else
            loop++;
    }

    if (bFound)
    {
        ScriptBrainArray[loop].StreamedScriptIndex = StreamedScriptIndex;
        ScriptBrainArray[loop].RandomPedData.PedModelOrPedGeneratorIndex = PedModelOrPedGeneratorIndex;
        ScriptBrainArray[loop].RandomPedData.PercentageChance = Percentage;
        ScriptBrainArray[loop].TypeOfBrain = BrainType;

        ScriptBrainArray[loop].ObjectGroupingID = object_grouping_id;
        ScriptBrainArray[loop].bBrainActive = true;
        if (ObjectActivationRange <= 0.0f)
            ScriptBrainArray[loop].ObjectBrainActivationRange = default_object_activation_range;
        else
            ScriptBrainArray[loop].ObjectBrainActivationRange = ObjectActivationRange;
    }
}

void CScriptsForBrains::AddNewStreamedScriptBrainForCodeUse(Int16 StreamedScriptIndex, Char *pScriptName,
                                                            Int8 BrainType)
{
    Bool8 bFound;
    UInt8 loop;

    bFound = false;
    loop = 0;
    while (loop < 70 && !bFound)
    {
        if (ScriptBrainArray[loop].StreamedScriptIndex == -1)
            bFound = true;
        else
            loop++;
    }

    if (bFound)
    {
        ScriptBrainArray[loop].StreamedScriptIndex = StreamedScriptIndex;
        strcpy(ScriptBrainArray[loop].ScriptName, pScriptName);
        ScriptBrainArray[loop].TypeOfBrain = BrainType;
        ScriptBrainArray[loop].ObjectGroupingID = -1;
        ScriptBrainArray[loop].bBrainActive = true;
        ScriptBrainArray[loop].ObjectBrainActivationRange = default_object_activation_range;
    }
}

void CScriptsForBrains::CheckIfNewEntityNeedsScript(CEntity *pNewEntity, Int8 BrainType, CPedGenerator *pPedGen)
{
    UInt8 loop = 0;
    Bool8 bFound = false;
    Bool8 bMatch = false;
    int32 RandomInt;
    Int32 PedGeneratorIndex = -1;
    if (BrainType == PED_STREAMED)
    {
        if (((CPed *)pNewEntity)->m_nPedFlags.bHasAScriptBrain ||
            ((CPed *)pNewEntity)->m_nPedFlags.bWaitingForScriptBrainToLoad)
            return;
    }
    else
    {
        if (((CObject *)pNewEntity)->m_nObjectFlags.ScriptBrainStatus != CObject::OBJECT_DOESNT_USE_SCRIPT_BRAIN)
            return;
    }

    while ((loop < 70) && (!bFound))
    {
        bMatch = false;
        if ((ScriptBrainArray[loop].TypeOfBrain == BrainType) &&
            (ScriptBrainArray[loop].RandomPedData.PedModelOrPedGeneratorIndex == pNewEntity->GetModelIndex()))
        {
            bMatch = true;
        }

        if (bMatch)
        {
            RandomInt = CGeneral::GetRandomNumberInRange(0, 100);
            if (RandomInt < ScriptBrainArray[loop].RandomPedData.PercentageChance)
            {
                StartOrRequestNewStreamedScriptBrain(loop, pNewEntity, BrainType, true);
                bFound = true;
            }
        }
        loop++;
    }
}

void CScriptsForBrains::StartOrRequestNewStreamedScriptBrain(UInt8 ScriptBrainIndex, CEntity *pEntity, Int8 BrainType,
                                                             Bool8 bFirstTime)
{
    if (bFirstTime)
    {
        if (!ScriptBrainArray[ScriptBrainIndex].bBrainActive)
            return;

        switch (BrainType)
        {
        case PED_STREAMED:
        case CODE_PED:
            if (((CPed *)pEntity)->m_nPedFlags.bHasAScriptBrain ||
                ((CPed *)pEntity)->m_nPedFlags.bWaitingForScriptBrainToLoad)
                return;
            break;
        case OBJECT_STREAMED:
        case CODE_OBJECT:
            if (((CObject *)pEntity)->m_nObjectFlags.ScriptBrainStatus != CObject::OBJECT_DOESNT_USE_SCRIPT_BRAIN)
                return;
            break;
        }
    }

    if (BrainType == OBJECT_STREAMED)
    {
        if (bFirstTime)
        {
            ((CObject *)pEntity)->StreamedScriptBrainToLoad = ScriptBrainIndex;
            ((CObject *)pEntity)->m_nObjectFlags.ScriptBrainStatus = CObject::OBJECT_SCRIPT_BRAIN_NOT_LOADED;
            CTheScripts::AddToWaitingForScriptBrainArray(pEntity, ScriptBrainIndex);
        }
        else
        {
            ((CObject *)pEntity)->m_nObjectFlags.ScriptBrainStatus = CObject::OBJECT_WAITING_FOR_SCRIPT_BRAIN_TO_LOAD;
        }
    }

    if (CStreaming::HasScriptLoaded(ScriptBrainArray[ScriptBrainIndex].StreamedScriptIndex))
    {
        StartNewStreamedScriptBrain(ScriptBrainIndex, pEntity, false);
    }
    else
    {
        CStreaming::RequestScript(ScriptBrainArray[ScriptBrainIndex].StreamedScriptIndex, STRFLAG_MISSION_REQUIRED);

        switch (BrainType)
        {
        case PED_STREAMED:
        case CODE_PED:
        case CODE_OBJECT:  // original bug: an object brain written to as a ped (the switch above treats it as an object)
            if (bFirstTime)
            {
                ((CPed *)pEntity)->StreamedScriptBrainToLoad = ScriptBrainIndex;
                ((CPed *)pEntity)->m_nPedFlags.bWaitingForScriptBrainToLoad = true;
                CTheScripts::AddToWaitingForScriptBrainArray(pEntity, ScriptBrainIndex);
            }
            break;
        }
    }
}

void CScriptsForBrains::StartNewStreamedScriptBrain(UInt8 ScriptBrainIndex, CEntity *pEntity,
                                                    Bool8 bPedCreatedAtAttractor)
{
    CRunningScript *pNewOne =
        CTheScripts::StreamedScripts.StartNewStreamedScript(ScriptBrainArray[ScriptBrainIndex].StreamedScriptIndex);
    pNewOne->ScriptBrainType = ScriptBrainArray[ScriptBrainIndex].TypeOfBrain;

    switch (ScriptBrainArray[ScriptBrainIndex].TypeOfBrain)
    {
    case PED_STREAMED:
    case CODE_PED:
    case CODE_ATTRACTOR_PED:
        pNewOne->Locals[0] = CPools::GetPedPool().GetIndex((CPed *)pEntity);
        ((CPed *)pEntity)->m_nPedFlags.bHasAScriptBrain = true;
        if (ScriptBrainArray[ScriptBrainIndex].TypeOfBrain == CODE_ATTRACTOR_PED)
            pNewOne->Locals[1] = bPedCreatedAtAttractor;
        ((CPed *)pEntity)->m_nPedFlags.bWaitingForScriptBrainToLoad = false;
        CTheScripts::RemoveFromWaitingForScriptBrainArray(pEntity, ((CPed *)pEntity)->StreamedScriptBrainToLoad);
        ((CPed *)pEntity)->StreamedScriptBrainToLoad = -1;
        break;
    case OBJECT_STREAMED:
    case CODE_OBJECT:
        pNewOne->Locals[0] = CPools::GetObjectPool().GetIndex((CObject *)pEntity);
        ((CObject *)pEntity)->m_nObjectFlags.ScriptBrainStatus = CObject::OBJECT_RUNNING_SCRIPT_BRAIN;
        break;
    }
}

Int16 CScriptsForBrains::GetIndexOfScriptBrainWithThisName(const Char *pScriptName, const Int8 BrainType)
{
    UInt16 loop;
    for (loop = 0; loop < MAX_SCRIPT_BRAINS; loop++)
    {
        if (ScriptBrainArray[loop].TypeOfBrain == BrainType &&
            strcasecmp(ScriptBrainArray[loop].ScriptName, pScriptName) == 0)
            return loop;
    }
    return -1;
}
void CScriptsForBrains::StartOrRequestNewStreamedScriptBrainWithThisName(const Char *pScriptName, CEntity *pEntity,
                                                                         Int8 BrainType)
{
    Int16 ScriptBrainIndex;

    ScriptBrainIndex = GetIndexOfScriptBrainWithThisName(pScriptName, BrainType);
    if (ScriptBrainIndex >= 0)
        StartOrRequestNewStreamedScriptBrain(ScriptBrainIndex, pEntity, BrainType, true);
}

void CScriptsForBrains::RequestAttractorScriptBrainWithThisName(const Char *pScriptName)
{
    Int16 ScriptBrainIndex;

    ScriptBrainIndex = GetIndexOfScriptBrainWithThisName(pScriptName, CODE_ATTRACTOR_PED);
    if (ScriptBrainIndex < 0)
        return;

    if (!CStreaming::HasScriptLoaded(ScriptBrainArray[ScriptBrainIndex].StreamedScriptIndex))
        CStreaming::RequestScript(ScriptBrainArray[ScriptBrainIndex].StreamedScriptIndex, STRFLAG_PRIORITY_LOAD);

    CTheScripts::StreamedScripts.SetNumUsersOfStreamedScript(
        ScriptBrainArray[ScriptBrainIndex].StreamedScriptIndex,
        CTheScripts::StreamedScripts.GetNumUsersOfStreamedScript(
            ScriptBrainArray[ScriptBrainIndex].StreamedScriptIndex) +
            1);
}

void CScriptsForBrains::MarkAttractorScriptBrainWithThisNameAsNoLongerNeeded(const Char *pScriptName)
{
    UInt8 CurrentNumberOfUsers;

    Int16 ScriptBrainIndex;

    ScriptBrainIndex = GetIndexOfScriptBrainWithThisName(pScriptName, CODE_ATTRACTOR_PED);
    if (ScriptBrainIndex < 0)
        return;

    CurrentNumberOfUsers = CTheScripts::StreamedScripts.GetNumUsersOfStreamedScript(
        ScriptBrainArray[ScriptBrainIndex].StreamedScriptIndex);
    if (CurrentNumberOfUsers > 0)
        CTheScripts::StreamedScripts.SetNumUsersOfStreamedScript(ScriptBrainArray[ScriptBrainIndex].StreamedScriptIndex,
                                                                 CurrentNumberOfUsers - 1);
}

Bool8 CScriptsForBrains::HasAttractorScriptBrainWithThisNameLoaded(const Char *pScriptName)
{
    Int16 ScriptBrainIndex;

    ScriptBrainIndex = GetIndexOfScriptBrainWithThisName(pScriptName, CODE_ATTRACTOR_PED);
    if (ScriptBrainIndex >= 0)
    {
        if (CStreaming::HasScriptLoaded(ScriptBrainArray[ScriptBrainIndex].StreamedScriptIndex))
            return true;
    }
    return false;
}

void CScriptsForBrains::StartAttractorScriptBrainWithThisName(const Char *pScriptName, CEntity *pEntity,
                                                              Bool8 bPedCreatedAtAttractor)
{
    Int16 loop = 0;
    if (((CPed *)pEntity)->m_nPedFlags.bHasAScriptBrain || ((CPed *)pEntity)->m_nPedFlags.bWaitingForScriptBrainToLoad)
        return;

    loop = GetIndexOfScriptBrainWithThisName(pScriptName, CODE_ATTRACTOR_PED);
    if (loop >= 0)
        StartNewStreamedScriptBrain(loop, pEntity, bPedCreatedAtAttractor);
}

Bool8 CScriptsForBrains::IsObjectWithinBrainActivationRange(CObject *pObject, const CVector &vecCentrePoint)
{
    Int16 ScriptBrainIndex = pObject->StreamedScriptBrainToLoad;

    if (ScriptBrainArray[ScriptBrainIndex].TypeOfBrain == OBJECT_STREAMED)
    {
        const CVector ObjectPos = pObject->GetPosition();

        float distance_to_player = (vecCentrePoint - ObjectPos).Magnitude();

        if (distance_to_player < ScriptBrainArray[ScriptBrainIndex].ObjectBrainActivationRange)
        {
            return true;
        }
    }
    return false;
}

void CTheScripts::AddToWaitingForScriptBrainArray(CEntity *pEntity, Int16 ScriptBrainToLoad)
{
    Int16 loop, free_index = -1;

    for (loop = 0; loop < MAX_ENTITIES_WAITING_FOR_BRAIN; loop++)
    {
        if (EntitiesWaitingForScriptBrain[loop].pEntity == NULL)
            free_index = loop;
        else if (EntitiesWaitingForScriptBrain[loop].pEntity == pEntity)
            return;
    }

    if (free_index > -1)
    {
        EntitiesWaitingForScriptBrain[free_index].pEntity = pEntity;
        REGREF(pEntity, &EntitiesWaitingForScriptBrain[free_index].pEntity);
        EntitiesWaitingForScriptBrain[free_index].ScriptBrainIndex = ScriptBrainToLoad;
    }
}

void CTheScripts::RemoveFromWaitingForScriptBrainArray(CEntity *pEntity, Int16 ScriptBrainIndex)
{
    Int16 loop;
    for (loop = 0; loop < MAX_ENTITIES_WAITING_FOR_BRAIN; loop++)
    {
        if (EntitiesWaitingForScriptBrain[loop].pEntity == pEntity)
        {
            if (IsMissionLoad || EntitiesWaitingForScriptBrain[loop].ScriptBrainIndex == ScriptBrainIndex)
            {
                if (pEntity)
                    pEntity->CleanUpOldReference(&EntitiesWaitingForScriptBrain[loop].pEntity);
                EntitiesWaitingForScriptBrain[loop].pEntity = NULL;
                EntitiesWaitingForScriptBrain[loop].ScriptBrainIndex = -1;
            }
        }
    }
}

void CTheScripts::ProcessWaitingForScriptBrainArray()
{
    Int16 loop;
    Int8 BrainType;
    CEntity *pEntity;
    CPed *pPed;
    CObject *pObject;

    if (CWorld::Players[CWorld::PlayerInFocus].pPed == NULL)
        return;

    const CVector PlayerPos = FindPlayerCentreOfWorld(CWorld::PlayerInFocus);

    for (loop = 0; loop < MAX_ENTITIES_WAITING_FOR_BRAIN; loop++)
    {
        pEntity = EntitiesWaitingForScriptBrain[loop].pEntity;
        if (pEntity)
        {
            BrainType =
                ScriptsForBrains.ScriptBrainArray[EntitiesWaitingForScriptBrain[loop].ScriptBrainIndex].TypeOfBrain;
            switch (BrainType)
            {
            case 0:
            case 3:
                pPed = (CPed *)pEntity;
                ScriptsForBrains.StartOrRequestNewStreamedScriptBrain(pPed->StreamedScriptBrainToLoad, pEntity,
                                                                      BrainType, false);
                break;
            case 1:
            case 4:
                pObject = (CObject *)pEntity;
                if (pObject->m_nObjectFlags.ScriptBrainStatus == CObject::OBJECT_SCRIPT_BRAIN_NOT_LOADED)
                {
                    if (ScriptsForBrains.IsObjectWithinBrainActivationRange(pObject, PlayerPos))
                        ScriptsForBrains.StartOrRequestNewStreamedScriptBrain(pObject->StreamedScriptBrainToLoad,
                                                                              pEntity, BrainType, false);
                }
                else if (pObject->m_nObjectFlags.ScriptBrainStatus == CObject::OBJECT_WAITING_FOR_SCRIPT_BRAIN_TO_LOAD)
                {
                    ScriptsForBrains.StartOrRequestNewStreamedScriptBrain(pObject->StreamedScriptBrainToLoad, pEntity,
                                                                          BrainType, false);
                }
                break;
            }
        }
    }
}
Int8 CRunningScript::ProcessCommands1800To1899(Int32 CurrCommand)
{
    Bool8 LatestCmpFlagResult;
    CPed *pPed, *pSecondPed;
    CVehicle *pVehicle, *pSecondVehicle;
    CEntity *pTargetEntity;
    CEntity *pEntityBeingHeld;
    CObject *pObj;
    CVector TempVec, CentreVec, VecDiff;
    CPlayerInfo *pPlayer;
    float temp_float, fDirection, Radius;
    Int32 ActualIndex;
    float NewX, NewY, NewZ;
    Int32 PedPoolIndex;
    Int16 ZoneIndex;
    Char ZoneLabel[10];
    Int32 RandomPedIndex;
    float CentreX, CentreY;
    float Width, Height, Rotation;
    float MinX, MinY;
    float MaxX, MaxY;
    Int32 RandomCarIndex, CarPoolIndex;
    float fHeading;
    Int32 loop, test_total = 0;  // test_total unused
    Int32 ModelIndex, ArrayIndex;
    CTask *pTask;
    float fMinHeightAboveTerrain, fLowestFlightHeight;
    float ClosestDistance, Distance;
    UInt32 ItemID;
    Char AnimName[24], AnimGroupName[16];

    switch (CurrCommand)
    {
    case COMMAND_CLEAR_CHAR_DECISION_MAKER_EVENT_RESPONSE:
    {
        CollectParameters(2);
        const int iDecisionMakerIndex =
            CTheScripts::GetActualScriptThingIndex(ScriptParams[0], SCRIPT_THING_DECISION_MAKER);
        const int iEventType = ScriptParams[1];
        if (iDecisionMakerIndex >= 0 && iDecisionMakerIndex < CDecisionMakerTypes::MAX_NUM_DECISION_MAKER_TYPES)
            CDecisionMakerTypes::GetDecisionMakerTypes()->FlushDecisionMakerEventResponse(iDecisionMakerIndex,
                                                                                          iEventType);
        return 0;
    }
    case COMMAND_ADD_CHAR_DECISION_MAKER_EVENT_RESPONSE:
    {
        CollectParameters(9);
        const int iDecisionMakerIndex =
            CTheScripts::GetActualScriptThingIndex(ScriptParams[0], SCRIPT_THING_DECISION_MAKER);
        const int iEventType = ScriptParams[1];
        const int iTaskType = ScriptParams[2];
        // the response's chance per event source, in the script's order: friend, threat, player, undefined
        float probs[CEventSource::MAX_NUM_EVENT_SOURCES];
        probs[CEventSource::EVENT_SOURCE_FRIEND] = *(float *)&ScriptParams[3];
        probs[CEventSource::EVENT_SOURCE_THREAT] = *(float *)&ScriptParams[4];
        probs[CEventSource::EVENT_SOURCE_PLAYER] = *(float *)&ScriptParams[5];
        probs[CEventSource::EVENT_SOURCE_UNDEFINED] = *(float *)&ScriptParams[6];
        int bools[2];
        bools[0] = ScriptParams[8];
        bools[1] = ScriptParams[7];
        if (iDecisionMakerIndex >= 0 && iDecisionMakerIndex < CDecisionMakerTypes::MAX_NUM_DECISION_MAKER_TYPES)
            CDecisionMakerTypes::GetDecisionMakerTypes()->AddEventResponse(iDecisionMakerIndex, iEventType, iTaskType,
                                                                           probs, bools);
        return 0;
    }
    case COMMAND_TASK_PICK_UP_OBJECT:
        ScriptTaskPickUpObject(CurrCommand);
        return 0;
    case COMMAND_DROP_OBJECT:
    {
        CollectParameters(2);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        bool bAtSpeed = ScriptParams[1] != 0;
        if (pPed->GetPedIntelligence()->GetTaskHold(false))
            pPed->GetPedIntelligence()->GetTaskHold(false)->DropEntity(pPed, bAtSpeed);
        return 0;
    }
    case COMMAND_EXPLODE_CAR_IN_CUTSCENE:
        CollectParameters(1);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        pVehicle->SetCanBeDamaged(true);
        pVehicle->BlowUpCar(NULL, true);
        return 0;
    case COMMAND_BUILD_PLAYER_MODEL:
        CollectParameters(1);
        CClothes::RebuildPlayer(CWorld::Players[ScriptParams[0]].pPed, false);
        return 0;
    case COMMAND_PLANE_ATTACK_PLAYER:
        CollectParameters(3);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        fMinHeightAboveTerrain = *(float *)&ScriptParams[2];
        pVehicle->AutoPilot.SetMission(CAutoPilot::MISSION_PLANE_ATTACK_PLAYER);
        ((CHeli *)pVehicle)->m_MinHeightAboveTerrain = fMinHeightAboveTerrain;
        return 0;
    case COMMAND_PLANE_FLY_IN_DIRECTION:
        CollectParameters(4);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        fDirection = *(float *)&ScriptParams[1];
        fDirection = fDirection * PI / 180.0f;
        fMinHeightAboveTerrain = *(float *)&ScriptParams[2];
        fLowestFlightHeight = *(float *)&ScriptParams[3];
        pVehicle->AutoPilot.SetMission(CAutoPilot::MISSION_PLANE_FLYINDIRECTION);
        ((CPlane *)pVehicle)->m_FlightDirection = fDirection;
        ((CPlane *)pVehicle)->m_FlightDirectionAvoidingTerrain = fDirection;
        ((CPlane *)pVehicle)->m_MinHeightAboveTerrain = fMinHeightAboveTerrain;
        ((CPlane *)pVehicle)->m_LowestFlightHeight = fLowestFlightHeight;
        return 0;
    case COMMAND_PLANE_FOLLOW_ENTITY:
        CollectParameters(4);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        if (ScriptParams[1] >= 0)
            pTargetEntity = CPools::GetPedPool().GetAt(ScriptParams[1]);
        else
            pTargetEntity = NULL;
        if (ScriptParams[2] >= 0)
            pTargetEntity = CPools::GetVehiclePool().GetAt(ScriptParams[2]);
        fMinHeightAboveTerrain = *(float *)&ScriptParams[3];
        pVehicle->AutoPilot.SetMission(CAutoPilot::MISSION_PLANE_FOLLOW_ENTITY);
        TIDYREF(pVehicle->AutoPilot.pTargetEntity, &pVehicle->AutoPilot.pTargetEntity);
        pVehicle->AutoPilot.pTargetEntity = pTargetEntity;
        REGREF(pTargetEntity, &pVehicle->AutoPilot.pTargetEntity);
        ((CHeli *)pVehicle)->m_MinHeightAboveTerrain = fMinHeightAboveTerrain;
        pVehicle->SetEngineOn(true);
        return 0;
    case COMMAND_ALLOCATE_SCRIPT_TO_PED_GENERATOR:
    case COMMAND_ALLOCATE_SCRIPT_TO_RANDOM_PED:
        return 0;
    case COMMAND_TASK_DRIVE_BY:
    {
        CollectParameters(10);
        const int iPedID = ScriptParams[0];
        const int iOtherPedID = ScriptParams[1];
        const int iTargetVehicleID = ScriptParams[2];
        NewX = *(float *)&ScriptParams[3];
        NewY = *(float *)&ScriptParams[4];
        NewZ = *(float *)&ScriptParams[5];
        TempVec = CVector(NewX, NewY, NewZ);
        const float fAbortRange = *(float *)&ScriptParams[6];
        const int8 DrivebyStyle = ScriptParams[7];
        bool bSeatRHS = ScriptParams[8] != 0;
        const int iFrequencyPercentage = ScriptParams[9];
        CEntity *pTargetEntity = NULL;
        pSecondPed = NULL;
        if (iOtherPedID >= 0)
            pTargetEntity = pSecondPed = CPools::GetPedPool().GetAt(iOtherPedID);
        if (iTargetVehicleID >= 0)
            pTargetEntity = CPools::GetVehiclePool().GetAt(iTargetVehicleID);
        bool bAlreadydoingDriveBy = false;
        if (iPedID != -1)
        {
            pPed = CPools::GetPedPool().GetAt(iPedID);
            CTask *pCurrent = pPed->GetPedIntelligence()->GetTaskPrimary();
            if (pCurrent && pCurrent->GetTaskType() == CTaskTypes::TASK_SIMPLE_GANG_DRIVEBY)
            {
                CTaskSimpleGangDriveBy *pTaskDriveBy = (CTaskSimpleGangDriveBy *)pCurrent;
                if (pTaskDriveBy->GetTargetEntity() == pSecondPed)
                    bAlreadydoingDriveBy = true;
            }
        }
        if (!bAlreadydoingDriveBy)
        {
            pTask = new CTaskSimpleGangDriveBy(pTargetEntity, &TempVec, fAbortRange, iFrequencyPercentage, DrivebyStyle,
                                               bSeatRHS);
            ((CTaskSimpleGangDriveBy *)pTask)->SetFromScriptCommand(true);
            GivePedScriptedTask(iPedID, pTask, COMMAND_TASK_DRIVE_BY);
        }
        return 0;
    }
    case COMMAND_SET_CAR_STAY_IN_SLOW_LANE:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        if (ScriptParams[1])
            pVehicle->AutoPilot.bAlwaysInSlowLane = true;
        else
            pVehicle->AutoPilot.bAlwaysInSlowLane = false;
        return 0;
    case COMMAND_TAKE_REMOTE_CONTROL_OF_CAR:
        CollectParameters(2);
        CRemote::TakeRemoteControlOfCar(CPools::GetVehiclePool().GetAt(ScriptParams[1]));
        return 0;
    case COMMAND_IS_CLOSEST_OBJECT_OF_TYPE_SMASHED_OR_DAMAGED:
        CollectParameters(7);
        NewX = *(float *)&ScriptParams[0];
        NewY = *(float *)&ScriptParams[1];
        NewZ = *(float *)&ScriptParams[2];
        if (NewZ <= FIND_GROUND_Z_BELOW)
            NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
        Radius = *(float *)&ScriptParams[3];
        ModelIndex = ScriptParams[4];
        if (ModelIndex < 0)
            ModelIndex = CTheScripts::UsedObjectArray[-ModelIndex].Index;
        LatestCmpFlagResult = false;
        pObj = (CObject *)CWorld::FindNearestObjectOfType(ModelIndex, CVector(NewX, NewY, NewZ), Radius, false, false,
                                                          false, false, true, true);
        if (pObj && pObj->GetIsTypeObject())
        {
            if (pObj->m_nObjectFlags.bHasBeenShattered && ScriptParams[5])
                LatestCmpFlagResult = true;
            if (pObj->IsObjectDamaged() && ScriptParams[6])
                LatestCmpFlagResult = true;
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_START_SETTING_UP_CONVERSATION:
        CollectParameters(1);
        CConversations::StartSettingUpConversation(CPools::GetPedPool().GetAt(ScriptParams[0]));
        return 0;
    case COMMAND_SET_UP_CONVERSATION_NODE:
        return 0;
    case COMMAND_FINISH_SETTING_UP_CONVERSATION:
        CConversations::DoneSettingUpConversation(false);
        return 0;
    case COMMAND_IS_CONVERSATION_AT_NODE:
    {
        CollectParameters(1);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        char TestNode[8];
        ReadTextLabelFromScript(TestNode, 8);
        UpdateCompareFlag(CConversations::IsConversationAtNode(TestNode, pPed));
        return 0;
    }
    case COMMAND_CLEAR_ALL_CONVERSATIONS:
    case COMMAND_GET_CHAR_LIGHTING:
    case COMMAND_SET_CLOSEST_OBJECT_OF_TYPE_RENDER_SCORCHED:
        return 0;
    case COMMAND_GET_OBJECT_HEALTH:
        CollectParameters(1);
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
        ScriptParams[0] = pObj->m_fHealth;
        StoreParameters(1);
        return 0;
    case COMMAND_SET_OBJECT_HEALTH:
        CollectParameters(2);
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
        pObj->m_fHealth = ScriptParams[1];
        return 0;
    case COMMAND_GET_VEHICLE_WHEEL_UPGRADE_CLASS:
    case COMMAND_GET_NUM_WHEELS_IN_UPGRADE_CLASS:
    case COMMAND_GET_WHEEL_IN_UPGRADE_CLASS:
        return 0;
    case COMMAND_BREAK_OBJECT:
        CollectParameters(2);
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
        if (CGlass::IsObjectGlass(pObj))
        {
            CGlass::WindowRespondsToCollision(pObj, 99999.9f, CVector(0.0f, 0.0f, 0.0f), pObj->GetPosition(), false);
            pObj->m_nObjectFlags.bHasBeenShattered = true;
        }
        else
        {
            TempVec.x = pObj->m_pObjectInfo->m_breakVelX;
            TempVec.y = pObj->m_pObjectInfo->m_breakVelY;
            TempVec.z = pObj->m_pObjectInfo->m_breakVelZ;
            if (ScriptParams[1])
                g_breakMan.Add(pObj, (RwV3d *)&TempVec, pObj->m_pObjectInfo->m_breakVelRand, 1);
            else
                g_breakMan.Add(pObj, (RwV3d *)&TempVec, pObj->m_pObjectInfo->m_breakVelRand, 0);
            pObj->m_nFlags.bUsesCollision = false;
            pObj->m_nFlags.bIsVisible = false;
            if (!pObj->GetIsStatic())
                pObj->RemoveFromMovingList();
            pObj->m_nFlags.bIsStatic = true;
            pObj->SetIgnoresExplosions(true);
            pObj->m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
            pObj->m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);
            pObj->m_nObjectFlags.bHasBeenShattered = true;
            pObj->DeleteRwObject();
        }
        return 0;
    case COMMAND_HELI_ATTACK_PLAYER:
        CollectParameters(3);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        fMinHeightAboveTerrain = *(float *)&ScriptParams[2];
        pVehicle->AutoPilot.SetMission(CAutoPilot::MISSION_HELI_ATTACK_PLAYER);
        ((CHeli *)pVehicle)->m_MinHeightAboveTerrain = fMinHeightAboveTerrain;
        pVehicle->AutoPilot.CruiseSpeed = 100;
        return 0;
    case COMMAND_HELI_FLY_IN_DIRECTION:
        return 0;
    case COMMAND_HELI_FOLLOW_ENTITY:
        CollectParameters(4);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        if (ScriptParams[1] >= 0)
            pTargetEntity = CPools::GetPedPool().GetAt(ScriptParams[1]);
        else
            pTargetEntity = NULL;
        if (ScriptParams[2] >= 0)
            pTargetEntity = CPools::GetVehiclePool().GetAt(ScriptParams[2]);
        fMinHeightAboveTerrain = *(float *)&ScriptParams[3];
        pVehicle->AutoPilot.SetMission(CAutoPilot::MISSION_HELI_FOLLOW_ENTITY);
        TIDYREF(pVehicle->AutoPilot.pTargetEntity, &pVehicle->AutoPilot.pTargetEntity);
        pVehicle->AutoPilot.pTargetEntity = pTargetEntity;
        REGREF(pTargetEntity, &pVehicle->AutoPilot.pTargetEntity);
        ((CHeli *)pVehicle)->m_MinHeightAboveTerrain = fMinHeightAboveTerrain;
        pVehicle->AutoPilot.CruiseSpeed = 100;
        return 0;
    case COMMAND_POLICE_HELI_CHASE_ENTITY:
        CollectParameters(4);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        if (ScriptParams[1] >= 0)
            pTargetEntity = CPools::GetPedPool().GetAt(ScriptParams[1]);
        else
            pTargetEntity = NULL;
        if (ScriptParams[2] >= 0)
            pTargetEntity = CPools::GetVehiclePool().GetAt(ScriptParams[2]);
        fMinHeightAboveTerrain = *(float *)&ScriptParams[3];
        pVehicle->AutoPilot.SetMission(CAutoPilot::MISSION_HELI_POLICE_BEHAVIOUR);
        TIDYREF(pVehicle->AutoPilot.pTargetEntity, &pVehicle->AutoPilot.pTargetEntity);
        pVehicle->AutoPilot.pTargetEntity = pTargetEntity;
        REGREF(pTargetEntity, &pVehicle->AutoPilot.pTargetEntity);
        ((CHeli *)pVehicle)->m_MinHeightAboveTerrain = fMinHeightAboveTerrain;
        pVehicle->AutoPilot.CruiseSpeed = 100;
        return 0;
    case COMMAND_SET_UP_CONVERSATION_END_NODE:
        return 0;
    case COMMAND_TASK_USE_MOBILE_PHONE:
    {
        CollectParameters(2);
        const int iPedID = ScriptParams[0];
        const int state = ScriptParams[1];
        if (state >= 1)
        {
            pTask = new CTaskComplexUseMobilePhone(-1);
            GivePedScriptedTask(iPedID, pTask, COMMAND_TASK_USE_MOBILE_PHONE);
        }
        else
        {
            pPed = CPools::GetPedPool().GetAt(iPedID);
            CTask *pTaskPrimary =
                pPed->GetPedIntelligence()->FindTaskPrimaryByType(CTaskTypes::TASK_COMPLEX_USE_MOBILE_PHONE);
            if (pTaskPrimary && pTaskPrimary->GetTaskType() == CTaskTypes::TASK_COMPLEX_USE_MOBILE_PHONE)
            {
                CTaskComplexUseMobilePhone *pTaskPhone = (CTaskComplexUseMobilePhone *)pTaskPrimary;
                pTaskPhone->Stop(pPed);
            }
        }
        return 0;
    }
    case COMMAND_TASK_WARP_CHAR_INTO_CAR_AS_DRIVER:
    {
        CollectParameters(2);
        const int iPedID = ScriptParams[0];
        const int iVehicleID = ScriptParams[1];
        pVehicle = CPools::GetVehiclePool().GetAt(iVehicleID);
        CTaskSimpleCarSetPedInAsDriver *pTask = new CTaskSimpleCarSetPedInAsDriver(pVehicle, NULL);
        pTask->SetIsWarpingPedIntoCar();
        GivePedScriptedTask(iPedID, pTask, COMMAND_TASK_WARP_CHAR_INTO_CAR_AS_DRIVER);
        return 0;
    }
    case COMMAND_TASK_WARP_CHAR_INTO_CAR_AS_PASSENGER:
    {
        CollectParameters(3);
        const int iPedID = ScriptParams[0];
        const int iVehicleID = ScriptParams[1];
        pVehicle = CPools::GetVehiclePool().GetAt(iVehicleID);
        int iTargetDoor = 0;
        const int iSeat = ScriptParams[2];
        if (iSeat >= 0)
            iTargetDoor = CCarEnterExit::ComputeTargetDoorToEnterAsPassenger(*pVehicle, iSeat);
        CTaskSimpleCarSetPedInAsPassenger *pTask = new CTaskSimpleCarSetPedInAsPassenger(pVehicle, iTargetDoor, NULL);
        pTask->SetIsWarpingPedIntoCar();
        GivePedScriptedTask(iPedID, pTask, COMMAND_TASK_WARP_CHAR_INTO_CAR_AS_PASSENGER);
        return 0;
    }
    case COMMAND_SWITCH_COPS_ON_BIKES:
        CollectParameters(1);
        if (ScriptParams[0])
            CStreaming::DisableCopBikes(false);
        else
            CStreaming::DisableCopBikes(true);
        return 0;
    case COMMAND_IS_FLAME_IN_ANGLED_AREA_2D:
    case COMMAND_IS_FLAME_IN_ANGLED_AREA_3D:
        FlameInAngledAreaCheckCommand(CurrCommand);
        return 0;
    case COMMAND_ADD_STUCK_CAR_CHECK_WITH_WARP:
    {
        CollectParameters(7);

        Bool8 bStuckFlag = FALSE, bUpsideDownFlag = FALSE, bInWaterFlag = FALSE;
        Int32 NumberOfNodesToCheck;

        if (ScriptParams[3])
            bStuckFlag = TRUE;
        if (ScriptParams[4])
            bUpsideDownFlag = TRUE;
        if (ScriptParams[5])
            bInWaterFlag = TRUE;

        NumberOfNodesToCheck = ScriptParams[6];

        CTheScripts::StuckCars.AddCarToCheck(ScriptParams[0], *(float *)&ScriptParams[1], ScriptParams[2], TRUE,
                                             bStuckFlag, bUpsideDownFlag, bInWaterFlag, NumberOfNodesToCheck);
        return 0;
    }
    case COMMAND_DAMAGE_CAR_PANEL:
    {
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        const ePanels iPanel = (ePanels)ScriptParams[1];
        // 11 is CT_PANEL_FRONT_LEFT, the first of the components in ePanels's order
        ((CAutomobile *)pVehicle)
            ->Damage.ApplyDamage((CAutomobile *)pVehicle, (tComponent)(iPanel + 11), DAMAGE_THESHOLD, 1.0f);
        return 0;
    }
    case COMMAND_SET_CAR_ROLL:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        temp_float = *(float *)&ScriptParams[1];
        TempVec = pVehicle->GetPosition();
        fHeading = pVehicle->GetHeading();
        pVehicle->GetMatrix().SetRotateZ(fHeading);
        pVehicle->GetMatrix().RotateY(temp_float * PI / 180.0f);
        pVehicle->GetMatrix().Translate(TempVec);
        return 0;
    case COMMAND_SUPPRESS_CAR_MODEL:
        CollectParameters(1);
        CTheScripts::AddToSuppressedCarModelArray(ScriptParams[0]);
        return 0;
    case COMMAND_DONT_SUPPRESS_CAR_MODEL:
        CollectParameters(1);
        CTheScripts::RemoveFromSuppressedCarModelArray(ScriptParams[0]);
        return 0;
    case COMMAND_DONT_SUPPRESS_ANY_CAR_MODELS:
        CTheScripts::ClearAllSuppressedCarModels();
        return 0;
    case COMMAND_IS_PS2_KEYBOARD_KEY_PRESSED:
        CollectParameters(1);
        LatestCmpFlagResult = false;
        // the mobile version's script bypass cheat holds key 83 down for five seconds
        if (ScriptParams[0] == 83 && CCheat::m_nLastScriptBypasstime &&
            CTimer::GetTimeInMilliseconds() - CCheat::m_nLastScriptBypasstime < 5000)
            LatestCmpFlagResult = true;
        if (PS2Keyboard.GetKeyDown(ScriptParams[0], KEYBOARD_MODE_LEVELS, "Used in script"))
            LatestCmpFlagResult = true;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_IS_PS2_KEYBOARD_KEY_JUST_PRESSED:
        CollectParameters(1);
        LatestCmpFlagResult = false;
        if (ScriptParams[0] == 83 && CCheat::m_nLastScriptBypasstime &&
            CTimer::GetTimeInMilliseconds() - CCheat::m_nLastScriptBypasstime < 5000)
            LatestCmpFlagResult = true;
        if (PS2Keyboard.GetKeyJustDown(ScriptParams[0], KEYBOARD_MODE_LEVELS, "Used in script"))
            LatestCmpFlagResult = true;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_IS_CHAR_HOLDING_OBJECT:
        CollectParameters(2);
        if (ScriptParams[0] >= 0)
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        else
            pPed = NULL;
        if (ScriptParams[1] >= 0)
            pObj = CPools::GetObjectPool().GetAt(ScriptParams[1]);
        else
            pObj = NULL;
        LatestCmpFlagResult = false;
        if (pPed)
        {
            pEntityBeingHeld = NULL;
            if (pPed->GetPedIntelligence()->GetTaskHold(false) &&
                pPed->GetPedIntelligence()->GetTaskHold(false)->SetPedPosition(pPed) == true)
                pEntityBeingHeld = pPed->GetPedIntelligence()->GetTaskHold(false)->GetEntityBeingHeld();
            if (pObj)
                LatestCmpFlagResult = (pEntityBeingHeld == pObj);
            else
                LatestCmpFlagResult = (pEntityBeingHeld != NULL);
        }
        else
        {
            loop = CPools::GetPedPool().GetSize();
            while (loop-- && !LatestCmpFlagResult)
            {
                pPed = CPools::GetPedPool().GetSlot(loop);
                if (pPed)
                {
                    pEntityBeingHeld = NULL;
                    if (pPed->GetPedIntelligence()->GetTaskHold(false) &&
                        pPed->GetPedIntelligence()->GetTaskHold(false)->SetPedPosition(pPed) == true)
                        pEntityBeingHeld = pPed->GetPedIntelligence()->GetTaskHold(false)->GetEntityBeingHeld();
                    if (pObj)
                        LatestCmpFlagResult = (pEntityBeingHeld == pObj);
                    else
                        LatestCmpFlagResult = (pEntityBeingHeld != NULL);
                }
            }
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_SET_ZONE_RADAR_COLOURS:
    case COMMAND_GIVE_LOWRIDER_SUSPENSION_TO_CAR:
    case COMMAND_DOES_CAR_HAVE_LOWRIDER_SUSPENSION:
        return 0;
    case COMMAND_SET_CAR_CAN_GO_AGAINST_TRAFFIC:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        if (ScriptParams[1])
            pVehicle->AutoPilot.bDontGoAgainstTraffic = false;
        else
            pVehicle->AutoPilot.bDontGoAgainstTraffic = true;
        return 0;
    case COMMAND_DAMAGE_CAR_DOOR:
    {
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        const eDoors iDoor = (eDoors)ScriptParams[1];
        // 5 is CT_DOOR_BONNET, the first of the components in eDoors's order
        ((CAutomobile *)pVehicle)
            ->Damage.ApplyDamage((CAutomobile *)pVehicle, (tComponent)(iDoor + 5), DAMAGE_THESHOLD, 1.0f);
        return 0;
    }
    case COMMAND_GET_RANDOM_CAR_IN_SPHERE:
        return 0;
    case COMMAND_GET_RANDOM_CAR_IN_SPHERE_NO_SAVE:
        CollectParameters(5);
        CentreVec.x = *(float *)&ScriptParams[0];
        CentreVec.y = *(float *)&ScriptParams[1];
        CentreVec.z = *(float *)&ScriptParams[2];
        Radius = *(float *)&ScriptParams[3];
        ClosestDistance = 9999.9f;
        RandomCarIndex = -1;
        CarPoolIndex = CPools::GetVehiclePool().GetSize();
        while (CarPoolIndex--)
        {
            pVehicle = CPools::GetVehiclePool().GetSlot(CarPoolIndex);
            if (pVehicle)
            {
                if (pVehicle->GetVehicleAppearance() == APR_CAR || pVehicle->GetVehicleAppearance() == APR_BIKE)
                {
                    if (!pVehicle->GetIsLawEnforcer())
                    {
                        if ((pVehicle->GetModelIndex() == ScriptParams[4] || ScriptParams[4] < 0) &&
                            pVehicle->CanBeDeleted())
                        {
                            TempVec = pVehicle->GetPosition();
                            Distance = (TempVec - CentreVec).Magnitude();
                            if (Distance < Radius && Distance < ClosestDistance)
                            {
                                ClosestDistance = Distance;
                                RandomCarIndex = CPools::GetVehiclePool().GetIndex(pVehicle);
                            }
                        }
                    }
                }
            }
        }
        ScriptParams[0] = RandomCarIndex;
        StoreParameters(1);
        return 0;
    case COMMAND_GET_RANDOM_CHAR_IN_SPHERE:
        CollectParameters(7);
        CentreVec.x = *(float *)&ScriptParams[0];
        CentreVec.y = *(float *)&ScriptParams[1];
        CentreVec.z = *(float *)&ScriptParams[2];
        Radius = *(float *)&ScriptParams[3];
        ClosestDistance = 9999.9f;
        RandomPedIndex = -1;
        PedPoolIndex = CPools::GetPedPool().GetSize();
        while (PedPoolIndex--)
        {
            pPed = CPools::GetPedPool().GetSlot(PedPoolIndex);
            if (pPed == NULL)
                continue;
            if (pPed->GetCharCreatedBy() != RANDOM_CHAR)
                continue;
            if (pPed->m_nFlags.bRemoveFromWorld || pPed->m_nPedFlags.bFadeOut || IsPedDead(pPed))
                continue;
            if (!ThisIsAValidRandomPed(pPed->GetPedType(), ScriptParams[4], ScriptParams[5], ScriptParams[6]))
                continue;
            if (CPedGroups::GetPedsGroup(pPed))
                continue;
            TempVec = pPed->GetPosition();
            Distance = (TempVec - CentreVec).Magnitude();
            if (Distance < Radius && Distance < ClosestDistance)
            {
                ClosestDistance = Distance;
                RandomPedIndex = CPools::GetPedPool().GetIndex(pPed);
            }
        }
        if (RandomPedIndex >= 0)
        {
            pPed = CPools::GetPedPool().GetAt(RandomPedIndex);
            pPed->SetCharCreatedBy(MISSION_CHAR);
            CPopulation::ms_nTotalMissionPeds++;
            if (IsThisAMissionScript)
                CTheScripts::MissionCleanUp.AddEntityToList(RandomPedIndex, CLEANUP_CHAR);
        }
        ScriptParams[0] = RandomPedIndex;
        StoreParameters(1);
        return 0;
    case COMMAND_GET_COORDS_OF_CLOSEST_COLLECTABLE1:
        return 0;
    case COMMAND_HAS_CHAR_BEEN_ARRESTED:
        CollectParameters(1);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        if (pPed->GetPedState() == PED_ARRESTED)
            LatestCmpFlagResult = true;
        else
            LatestCmpFlagResult = false;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_SET_PLANE_THROTTLE:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        ((CPlane *)pVehicle)->m_fScriptThrottleControl = *(float *)&ScriptParams[1];
        return 0;
    case COMMAND_HELI_LAND_AT_COORDS:
        CollectParameters(6);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        ((CAutomobile *)pVehicle)
            ->TellHeliToGoToCoors(*(float *)&ScriptParams[1], *(float *)&ScriptParams[2], *(float *)&ScriptParams[3],
                                  *(float *)&ScriptParams[4], *(float *)&ScriptParams[5]);
        pVehicle->AutoPilot.SetMission(CAutoPilot::MISSION_HELI_LAND);
        return 0;
    case COMMAND_GET_STAT_CHANGE_AMOUNT:
        return 0;
    case COMMAND_PLANE_STARTS_IN_AIR:
        CollectParameters(1);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        ((CPlane *)pVehicle)->IsAlreadyFlying();
        if (pVehicle->GetModelIndex() == MODEL_HYDRA)
            ((CAutomobile *)pVehicle)->m_nSuspensionHydraulics = 0;
        return 0;
    case COMMAND_SET_RELATIONSHIP:
    {
        CollectParameters(3);
        const int iRelationshipType = ScriptParams[0];
        const int iPedType = ScriptParams[1];
        const int iAcquaintancePedType = ScriptParams[2];
        CPedType::SetPedTypeAsAcquaintance(iRelationshipType, iPedType, CPedType::GetPedFlag(iAcquaintancePedType));
        return 0;
    }
    case COMMAND_CLEAR_RELATIONSHIP:
    {
        CollectParameters(3);
        const int iRelationshipType = ScriptParams[0];
        const int iPedType = ScriptParams[1];
        const int iAcquaintancePedType = ScriptParams[2];
        CPedType::ClearPedTypeAsAcquaintance(iRelationshipType, iPedType, CPedType::GetPedFlag(iAcquaintancePedType));
        return 0;
    }
    case COMMAND_CLEAR_ALL_RELATIONSHIPS:
        return 0;
    case COMMAND_CLEAR_GROUP_DECISION_MAKER_EVENT_RESPONSE:
    {
        CollectParameters(2);
        const int iDecisionMakerIndex =
            CTheScripts::GetActualScriptThingIndex(ScriptParams[0], SCRIPT_THING_DECISION_MAKER);
        const int iEventType = ScriptParams[1];
        if (iDecisionMakerIndex >= 0 && iDecisionMakerIndex < CDecisionMakerTypes::MAX_NUM_DECISION_MAKER_TYPES)
            CDecisionMakerTypes::GetDecisionMakerTypes()->FlushDecisionMakerEventResponse(iDecisionMakerIndex,
                                                                                          iEventType);
        return 0;
    }
    case COMMAND_ADD_GROUP_DECISION_MAKER_EVENT_RESPONSE:
    {
        CollectParameters(9);
        const int iDecisionMakerIndex =
            CTheScripts::GetActualScriptThingIndex(ScriptParams[0], SCRIPT_THING_DECISION_MAKER);
        const int iEventType = ScriptParams[1];
        const int iTaskType = ScriptParams[2];
        // the response's chance per event source, in the script's order: friend, threat, player, undefined
        float probs[CEventSource::MAX_NUM_EVENT_SOURCES];
        probs[CEventSource::EVENT_SOURCE_FRIEND] = *(float *)&ScriptParams[3];
        probs[CEventSource::EVENT_SOURCE_THREAT] = *(float *)&ScriptParams[4];
        probs[CEventSource::EVENT_SOURCE_PLAYER] = *(float *)&ScriptParams[5];
        probs[CEventSource::EVENT_SOURCE_UNDEFINED] = *(float *)&ScriptParams[6];
        int bools[2];
        bools[0] = ScriptParams[8];
        bools[1] = ScriptParams[7];
        if (iDecisionMakerIndex >= 0 && iDecisionMakerIndex < CDecisionMakerTypes::MAX_NUM_DECISION_MAKER_TYPES)
            CDecisionMakerTypes::GetDecisionMakerTypes()->AddEventResponse(iDecisionMakerIndex, iEventType, iTaskType,
                                                                           probs, bools);
        return 0;
    }
    case COMMAND_DRAW_SPRITE_WITH_ROTATION:
        CollectParameters(10);
        CentreX = *(float *)&ScriptParams[1];
        CentreY = *(float *)&ScriptParams[2];
        Width = *(float *)&ScriptParams[3] * 0.5f;
        Height = *(float *)&ScriptParams[4] * 0.5f;
        CorrectAspect(CentreX, CentreY, Width, Height);
        MinX = CentreX - Width;
        MaxX = CentreX + Width;
        MinY = CentreY - Height;
        MaxY = CentreY + Height;
        Rotation = *(float *)&ScriptParams[5];
        CTheScripts::IntroRectangles[CTheScripts::NumberOfIntroRectanglesThisFrame].eWindowType =
            WINDOW_SPRITE_WITH_ROTATION;
        CTheScripts::IntroRectangles[CTheScripts::NumberOfIntroRectanglesThisFrame].ScriptSpriteIndex =
            ScriptParams[0] - 1;
        CTheScripts::IntroRectangles[CTheScripts::NumberOfIntroRectanglesThisFrame].ScriptRectMinX = MinX;
        CTheScripts::IntroRectangles[CTheScripts::NumberOfIntroRectanglesThisFrame].ScriptRectMinY = MinY;
        CTheScripts::IntroRectangles[CTheScripts::NumberOfIntroRectanglesThisFrame].ScriptRectMaxX = MaxX;
        CTheScripts::IntroRectangles[CTheScripts::NumberOfIntroRectanglesThisFrame].ScriptRectMaxY = MaxY;
        CTheScripts::IntroRectangles[CTheScripts::NumberOfIntroRectanglesThisFrame].ScriptRectRotation =
            Rotation * PI / 180.0f;
        CTheScripts::IntroRectangles[CTheScripts::NumberOfIntroRectanglesThisFrame].ScriptRectColour =
            CRGBA(ScriptParams[6], ScriptParams[7], ScriptParams[8], ScriptParams[9]);
        CTheScripts::IntroRectangles[CTheScripts::NumberOfIntroRectanglesThisFrame].pTitle[0] = 0;
        CTheScripts::NumberOfIntroRectanglesThisFrame++;
        return 0;
    case COMMAND_TASK_USE_ATTRACTOR:
    {
        CollectParameters(2);
        const int iPedID = ScriptParams[0];
        ActualIndex = CTheScripts::GetActualScriptThingIndex(ScriptParams[1], SCRIPT_THING_2D_EFFECT);
        if (ActualIndex >= 0 && ActualIndex < CScripted2dEffects::MAX_NUM_SCRIPTED_EFFECTS)
        {
            pTask = new CTaskComplexUseEffect(&CScripted2dEffects::ms_effects[ActualIndex], NULL);
            GivePedScriptedTask(iPedID, pTask, COMMAND_TASK_USE_ATTRACTOR);
        }
        return 0;
    }
    case COMMAND_TASK_SHOOT_AT_CHAR:
    {
        CollectParameters(3);
        const int iPedID = ScriptParams[0];
        const int iOtherPedID = ScriptParams[1];
        const int iTime = ScriptParams[2];
        pPed = CPools::GetPedPool().GetAt(iOtherPedID);
        pTask = new CTaskSimpleGunControl(pPed, NULL, NULL, FTASK_FIRE_RANDOM_BURSTS, 1, iTime);
        GivePedScriptedTask(iPedID, pTask, COMMAND_TASK_SHOOT_AT_CHAR);
        return 0;
    }
    case COMMAND_SET_INFORM_RESPECTED_FRIENDS:
        CollectParameters(3);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        pPed->GetPedIntelligence()->SetInformRespectedFriends(*(float *)&ScriptParams[1], ScriptParams[2]);
        return 0;
    case COMMAND_IS_CHAR_RESPONDING_TO_EVENT:
        CollectParameters(2);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        UpdateCompareFlag(pPed->GetPedIntelligence()->IsRespondingToEvent(ScriptParams[1]));
        return 0;
    case COMMAND_SET_OBJECT_VISIBLE:
        CollectParameters(2);
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
        if (ScriptParams[1])
            pObj->m_nFlags.bIsVisible = true;
        else
            pObj->m_nFlags.bIsVisible = false;
        return 0;
    case COMMAND_TASK_FLEE_CHAR_ANY_MEANS:
    {
        CollectParameters(8);
        const int iPedID = ScriptParams[0];
        const int iOtherPedID = ScriptParams[1];
        const float fSafeDistance = *(float *)&ScriptParams[2];
        const int iTime = ScriptParams[3];
        const int iAttack = ScriptParams[4];
        const int iShootTime = ScriptParams[5];
        const int iShootRecoverTime = ScriptParams[6];
        const float fStealCarDist = *(float *)&ScriptParams[7];
        pPed = CPools::GetPedPool().GetAt(iOtherPedID);
        pTask = new CTaskComplexFleeAnyMeans(pPed, iAttack != 0, fSafeDistance, iTime, iShootTime, iShootRecoverTime,
                                             fStealCarDist, CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod,
                                             CTaskComplexSmartFleeEntity::ms_fEntityPosChangeThreshold);
        GivePedScriptedTask(iPedID, pTask, COMMAND_TASK_FLEE_CHAR_ANY_MEANS);
        return 0;
    }
    case COMMAND_STOP_RECORDING_CAR:
        CollectParameters(1);
        return 0;
    case COMMAND_FLUSH_PATROL_ROUTE:
        CTaskComplexFollowPatrolRoute::ms_patrolRoute.Clear();
        return 0;
    case COMMAND_EXTEND_PATROL_ROUTE:
    {
        CollectParameters(3);
        const float x = *(float *)&ScriptParams[0];
        const float y = *(float *)&ScriptParams[1];
        const float z = *(float *)&ScriptParams[2];
        CVector vTarget(x, y, z);
        ReadTextLabelFromScript(AnimName, 24);
        ReadTextLabelFromScript(AnimGroupName, 16);
        if (strcmp(AnimName, "NONE") != 0)
        {
            CAnimNameDescriptor animNameDescriptor(AnimName, AnimGroupName);
            CTaskComplexFollowPatrolRoute::ms_patrolRoute.Add(vTarget, animNameDescriptor);
        }
        else
        {
            CAnimNameDescriptor animNameDescriptor;
            CTaskComplexFollowPatrolRoute::ms_patrolRoute.Add(vTarget, animNameDescriptor);
        }
        return 0;
    }
    case COMMAND_SET_CHAR_SPECIAL_EVENT:
    case COMMAND_SET_ATTRACTOR_AS_COVER_NODE:
        return 0;
    case COMMAND_PLAY_OBJECT_ANIM:
    {
        CollectParameters(1);
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
        ReadTextLabelFromScript(AnimName, 24);
        ReadTextLabelFromScript(AnimGroupName, 16);
        CollectParameters(3);
        float fBlendDelta = *(float *)&ScriptParams[0];
        CAnimBlock *pAnimBlock = CAnimManager::GetAnimationBlock(AnimGroupName);
        CAnimBlendHierarchy *pAnimHierarchy = CAnimManager::GetAnimation(AnimName, pAnimBlock);
        Int32 Flags = 0;
        if (ScriptParams[1])
            Flags |= ABA_FLAG_ISLOOPED;
        if (ScriptParams[2] == 0)
            Flags |= ABA_FLAG_ISFINISHAUTOREMOVE;
        if (pObj->GetRwObject())
        {
            if (!RpAnimBlendClumpIsInitialized((RpClump *)pObj->m_pRwObject))
                RpAnimBlendClumpInit((RpClump *)pObj->m_pRwObject);
            CAnimManager::BlendAnimation((RpClump *)pObj->m_pRwObject, pAnimHierarchy, Flags, fBlendDelta);
            LatestCmpFlagResult = true;
        }
        else
            LatestCmpFlagResult = false;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    }
    case COMMAND_SET_RADAR_ZOOM:
        CollectParameters(1);
        CTheScripts::RadarZoomValue = ScriptParams[0];
        return 0;
    case COMMAND_DOES_BLIP_EXIST:
        CollectParameters(1);
        if (CRadar::GetActualBlipArrayIndex(ScriptParams[0]) != -1)
            LatestCmpFlagResult = true;
        else
            LatestCmpFlagResult = false;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_LOAD_PRICES:
    {
        Char PriceSectionName[16];
        ReadTextLabelFromScript(PriceSectionName, 16);
        CShopping::LoadPrices(PriceSectionName);
        return 0;
    }
    case COMMAND_LOAD_SHOP:
    {
        Char ShopName[16];
        ReadTextLabelFromScript(ShopName, 16);
        CShopping::LoadShop(ShopName);
        return 0;
    }
    case COMMAND_GET_NUMBER_OF_ITEMS_IN_SHOP:
        ScriptParams[0] = CShopping::GetNumItemsInShop();
        StoreParameters(1);
        return 0;
    case COMMAND_GET_ITEM_IN_SHOP:
        CollectParameters(1);
        ScriptParams[0] = CShopping::GetItemInShop(ScriptParams[0]);
        StoreParameters(1);
        return 0;
    case COMMAND_GET_PRICE_OF_ITEM:
        CollectParameters(1);
        ItemID = ScriptParams[0];
        ScriptParams[0] = CShopping::GetPrice(ItemID);
        StoreParameters(1);
        return 0;
    case COMMAND_TASK_DEAD:
        CollectParameters(1);
        pTask = new CTaskComplexDie(WEAPONTYPE_UNARMED, ANIM_STD_PED, ANIM_STD_KO_FRONT, 4.0f, 0.0f, false, false, 0,
                                    false);
        GivePedScriptedTask(ScriptParams[0], pTask, COMMAND_TASK_DEAD);
        return 0;
    case COMMAND_SET_CAR_AS_MISSION_CAR:
        CollectParameters(1);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        CarPoolIndex = CPools::GetVehiclePool().GetIndex(pVehicle);
        if (IsThisAMissionScript)
        {
            // created-by values have no enum in the DWARF: 1 random, 2 mission, 3 parked
            if (pVehicle->GetVehicleCreatedBy() == RANDOM_VEHICLE || pVehicle->GetVehicleCreatedBy() == PARKED_VEHICLE)
            {
                pVehicle->SetVehicleCreatedBy(MISSION_VEHICLE, false);

                CTheScripts::MissionCleanUp.AddEntityToList(CarPoolIndex, CLEANUP_CAR);
            }
        }
        return 0;
    case COMMAND_IS_SEARCHLIGHT_IN_ANGLED_AREA_2D:
    case COMMAND_IS_SEARCHLIGHT_IN_ANGLED_AREA_3D:
    case COMMAND_SWITCH_SEARCHLIGHT_BULB:
        return 0;
    case COMMAND_SET_ZONE_POPULATION_TYPE:
        ReadTextLabelFromScript(ZoneLabel, 8);
        CollectParameters(1);
        ZoneIndex = CTheZones::FindZoneByLabelAndReturnIndex(ZoneLabel, ZONE_INFORMATION);
        if (ZoneIndex < 0)
            return 0;
        CTheZones::ZoneInfoArray[CTheZones::NavigationZoneArray[ZoneIndex].ZoneInfoIndex].ZonePopulationType =
            ScriptParams[0];
        return 0;
    // 1896 and 1897 go to the default in the original's table: empty cases that SimplifyCFG drops, moving the last
    // case (1899) into their slot of the case list, which gives the original's literal pool order for 1898/1899
    // (either label alone does it; the no-op labels are in numeric order, as in script7.cpp, so that 1899 is last)
    case COMMAND_SET_ZONE_GANG_CAP:
    case COMMAND_GET_ZONE_GANG_CAP:
        break;
    case COMMAND_SET_ZONE_DEALER_STRENGTH:
        ReadTextLabelFromScript(ZoneLabel, 8);
        CollectParameters(1);
        ZoneIndex = CTheZones::FindZoneByLabelAndReturnIndex(ZoneLabel, ZONE_INFORMATION);
        if (ZoneIndex < 0)
            return 0;
        CTheZones::ZoneInfoArray[CTheZones::NavigationZoneArray[ZoneIndex].ZoneInfoIndex].DealerStrength =
            ScriptParams[0];
        return 0;
    case COMMAND_GET_ZONE_DEALER_STRENGTH:
        ReadTextLabelFromScript(ZoneLabel, 8);
        ZoneIndex = CTheZones::FindZoneByLabelAndReturnIndex(ZoneLabel, ZONE_INFORMATION);
        ScriptParams[0] =
            CTheZones::ZoneInfoArray[CTheZones::NavigationZoneArray[ZoneIndex].ZoneInfoIndex].DealerStrength;
        StoreParameters(1);
        return 0;
    }
    return -1;
}

Int8 CRunningScript::ProcessCommands1900To1999(Int32 CurrCommand)
{
    Bool8 LatestCmpFlagResult;
    Int16 ZoneIndex;
    Char ZoneLabel[10];
    CPed *pPed;
    CVehicle *pVehicle, *pTrailer, *pSecondVehicle;
    CObject *pObj;
    CEntity *pTargetEntity;
    CEntity *pTagEntity;
    CPhysical *pPhysical;
    CBaseModelInfo *pModelInfo;
    CVehicleModelInfo *pVehicleModelInfo;
    CPlayerInfo *pPlayer;
    CTask *pTask;
    float NewX, NewY, NewZ, NewW;
    float tempfloat;
    Int32 ActualIndex;
    CVector TempCoors;
    Int32 IPLSlotIndex;
    Char IPLName[18];
    float temp_float, fDistance, fMinHeightAboveTerrain;
    UInt32 ItemID;
    CTrain *pTrainEngine, *pTrainCarriage;
    Int32 *pGlobalVar;
    float fRopeHeight;
    Int32 SearchLightIndex;
    tBeatInfo *pBeatInfo;
    Int32 TimeTillNextBeat, TimeSinceLastBeat;
    float MinX, MinY, MinZ;
    float MaxX, MaxY, MaxZ;
    CQuaternion temp_quat(0.0f, 0.0f, 0.0f, 0.0f);
    RwMatrix *pRwMatrix;
    RwMatrix temp_matrix;

    bool bFoundBeatInfo = false;

    switch (CurrCommand)
    {
    case COMMAND_SET_ZONE_GANG_STRENGTH:
        ReadTextLabelFromScript(ZoneLabel, 8);
        CollectParameters(2);
        ZoneIndex = CTheZones::FindZoneByLabelAndReturnIndex(ZoneLabel, ZONE_INFORMATION);
        if (ZoneIndex >= 0)
        {
            CTheZones::ZoneInfoArray[CTheZones::NavigationZoneArray[ZoneIndex].ZoneInfoIndex]
                .aGangStrengths[ScriptParams[0]] = ScriptParams[1];
        }
        return 0;
    case COMMAND_GET_ZONE_GANG_STRENGTH:
        ReadTextLabelFromScript(ZoneLabel, 8);
        CollectParameters(1);
        ZoneIndex = CTheZones::FindZoneByLabelAndReturnIndex(ZoneLabel, ZONE_INFORMATION);
        ScriptParams[0] = CTheZones::ZoneInfoArray[CTheZones::NavigationZoneArray[ZoneIndex].ZoneInfoIndex]
                              .aGangStrengths[ScriptParams[0]];
        StoreParameters(1);
        return 0;
    case COMMAND_IS_MESSAGE_BEING_DISPLAYED:
        if (CMessages::BriefMessages[0].pMessage)
            LatestCmpFlagResult = true;
        else
            LatestCmpFlagResult = false;
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_SET_CHAR_IS_TARGET_PRIORITY:
        CollectParameters(2);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        if (ScriptParams[1])
            pPed->m_nPedFlags.bThisPedIsATargetPriority = true;
        else
            pPed->m_nPedFlags.bThisPedIsATargetPriority = false;
        return 0;
    case COMMAND_CUSTOM_PLATE_DESIGN_FOR_NEXT_CAR:
        CollectParameters(2);
        pModelInfo = CModelInfo::GetModelInfo(ScriptParams[0]);
        if (pModelInfo && pModelInfo->GetModelType() == MI_TYPE_VEHICLE)
        {
            pVehicleModelInfo = (CVehicleModelInfo *)pModelInfo;
            if (pVehicleModelInfo->CustomCarPlatingAvailable())
                pVehicleModelInfo->SetCustomCarPlateDesign(ScriptParams[1]);
        }
        return 0;
    case COMMAND_TASK_GOTO_CAR:
    {
        CollectParameters(4);
        const int iPedID = ScriptParams[0];

        int iMaxSeekTime = ScriptParams[2];
        const float fSeekRadius = *(float *)&ScriptParams[3];

        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[1]);

        if (iMaxSeekTime < 0)
            iMaxSeekTime = 50000;
        pTask = new CTaskComplexSeekEntity<CEntitySeekPosCalculatorStandard>(pVehicle, iMaxSeekTime, 1000, fSeekRadius,
                                                                             2.0f, 2.0f, true, true);
        GivePedScriptedTask(iPedID, pTask, COMMAND_TASK_GOTO_CAR);
        return 0;
    }
    case COMMAND_REQUEST_IPL:
        ReadTextLabelFromScript(IPLName, 18);
        IPLSlotIndex = CIplStore::FindIplSlot(IPLName);
        CIplStore::RequestIplAndIgnore(IPLSlotIndex);
        return 0;
    case COMMAND_REMOVE_IPL:
        ReadTextLabelFromScript(IPLName, 18);
        IPLSlotIndex = CIplStore::FindIplSlot(IPLName);
        CIplStore::RemoveIplAndIgnore(IPLSlotIndex);
        return 0;
    case COMMAND_REMOVE_IPL_DISCREETLY:
        ReadTextLabelFromScript(IPLName, 18);
        IPLSlotIndex = CIplStore::FindIplSlot(IPLName);
        CIplStore::RemoveIplWhenFarAway(IPLSlotIndex);
        return 0;
    case COMMAND_SET_CHAR_RELATIONSHIP:
    {
        CollectParameters(3);
        const int iPedID = ScriptParams[0];
        const int iRelationshipType = ScriptParams[1];
        const int iAcquaintancePedType = ScriptParams[2];
        CPed *pPed = CPools::GetPedPool().GetAt(iPedID);
        pPed->m_acquaintances.SetAsAcquaintance(iRelationshipType, CPedType::GetPedFlag(iAcquaintancePedType));
        return 0;
    }
    case COMMAND_CLEAR_CHAR_RELATIONSHIP:
    {
        CollectParameters(3);
        const int iPedID = ScriptParams[0];
        const int iRelationshipType = ScriptParams[1];
        const int iAcquaintancePedType = ScriptParams[2];
        CPed *pPed = CPools::GetPedPool().GetAt(iPedID);
        pPed->m_acquaintances.ClearAsAcquaintance(iRelationshipType, CPedType::GetPedFlag(iAcquaintancePedType));
        return 0;
    }
    case COMMAND_CLEAR_ALL_CHAR_RELATIONSHIPS:
    {
        CollectParameters(2);
        const int iRelationshipType = ScriptParams[1];
        CPools::GetPedPool().GetAt(ScriptParams[0])->m_acquaintances.ClearAcquaintances(iRelationshipType);
        return 0;
    }
    case COMMAND_GET_CAR_PITCH:
        CollectParameters(1);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        temp_float = ((CAutomobile *)pVehicle)->GetCarPitch() * 180.0f / PI;
        if (temp_float < 0.0f)
            temp_float += 360.0f;
        if (temp_float > 360.0f)
            temp_float -= 360.0f;
        *(float *)&ScriptParams[0] = temp_float;
        StoreParameters(1);
        return 0;
    case COMMAND_GET_AREA_VISIBLE:
        ScriptParams[0] = CGame::currArea;
        StoreParameters(1);
        return 0;
    case COMMAND_HELI_KEEP_ENTITY_IN_VIEW:
        CollectParameters(5);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        if (ScriptParams[1] >= 0)
            pTargetEntity = CPools::GetPedPool().GetAt(ScriptParams[1]);
        else
            pTargetEntity = NULL;
        if (ScriptParams[2] >= 0)
            pTargetEntity = CPools::GetVehiclePool().GetAt(ScriptParams[2]);
        temp_float = *(float *)&ScriptParams[3];
        fMinHeightAboveTerrain = *(float *)&ScriptParams[4];
        pVehicle->AutoPilot.SetMission(CAutoPilot::MISSION_HELI_KEEP_ENTITY_IN_VIEW);
        TIDYREF(pVehicle->AutoPilot.pTargetEntity, &pVehicle->AutoPilot.pTargetEntity);
        pVehicle->AutoPilot.pTargetEntity = pTargetEntity;
        REGREF(pTargetEntity, &pVehicle->AutoPilot.pTargetEntity);
        ((CHeli *)pVehicle)->m_MinHeightAboveTerrain = fMinHeightAboveTerrain;
        pVehicle->AutoPilot.CruiseSpeed = 100;
        pVehicle->AutoPilot.HooverDistFromTarget = temp_float;
        return 0;
    case COMMAND_GET_WEAPONTYPE_MODEL:
        CollectParameters(1);
        ScriptParams[0] = CWeaponInfo::GetWeaponInfo((eWeaponType)ScriptParams[0], 1)->GetModelId();
        StoreParameters(1);
        return 0;
    case COMMAND_GET_WEAPONTYPE_SLOT:
        CollectParameters(1);
        ScriptParams[0] = CWeaponInfo::GetWeaponInfo((eWeaponType)ScriptParams[0], 1)->m_nWeaponSlot;
        StoreParameters(1);
        return 0;
    case COMMAND_GET_SHOPPING_EXTRA_INFO:
        CollectParameters(2);
        ItemID = ScriptParams[0];
        ScriptParams[0] = CShopping::GetExtraInfo(ItemID, ScriptParams[1]);
        StoreParameters(1);
        return 0;
    case COMMAND_GIVE_PLAYER_CLOTHES:
        CollectParameters(4);
        CWorld::Players[ScriptParams[0]].PlayerPedData.m_pClothes->SetTextureAndModel(ScriptParams[1], ScriptParams[2],
                                                                                      ScriptParams[3]);
        return 0;
    case COMMAND_GET_NUMBER_OF_FIRES_IN_AREA:
        CollectParameters(6);
        MinX = *(float *)&ScriptParams[0];
        MinY = *(float *)&ScriptParams[1];
        MinZ = *(float *)&ScriptParams[2];

        MaxX = *(float *)&ScriptParams[3];
        MaxY = *(float *)&ScriptParams[4];
        MaxZ = *(float *)&ScriptParams[5];

        if (MinX > MaxX)
        {
            tempfloat = MinX;
            MinX = MaxX;
            MaxX = tempfloat;
        }

        if (MinY > MaxY)
        {
            tempfloat = MinY;
            MinY = MaxY;
            MaxY = tempfloat;
        }

        if (MinZ > MaxZ)
        {
            tempfloat = MinZ;
            MinZ = MaxZ;
            MaxZ = tempfloat;
        }

        ScriptParams[0] = gFireManager.GetNumFiresInArea(MinX, MinY, MinZ, MaxX, MaxY, MaxZ);
        StoreParameters(1);
        return 0;
    case COMMAND_ATTACH_WINCH_TO_HELI:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        pVehicle->InitWinch(ScriptParams[1]);
        return 0;
    case COMMAND_RELEASE_ENTITY_FROM_WINCH:
        CollectParameters(1);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        pVehicle->ReleasePickedUpEntityWithWinch();
        return 0;
    case COMMAND_GET_TRAIN_CARRIAGE:
        CollectParameters(2);
        pTrainEngine = (CTrain *)CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        pTrainCarriage = CTrain::FindCarriage(pTrainEngine, ScriptParams[1]);
        if (pTrainCarriage)
            ScriptParams[0] = CPools::GetVehiclePool().GetIndex(pTrainCarriage);
        else
            ScriptParams[0] = -1;
        StoreParameters(1);
        return 0;
    case COMMAND_GRAB_ENTITY_ON_WINCH:
        CollectParameters(1);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        ScriptParams[0] = -1;
        ScriptParams[1] = -1;
        ScriptParams[2] = -1;
        pPhysical = pVehicle->QueryPickedUpEntityWithWinch();
        if (pPhysical)
        {
            switch (pPhysical->GetType())
            {
            case ENTITY_TYPE_VEHICLE:
                ScriptParams[0] = CPools::GetVehiclePool().GetIndex((CVehicle *)pPhysical);
                break;
            case ENTITY_TYPE_PED:
                ScriptParams[1] = CPools::GetPedPool().GetIndex((CPed *)pPhysical);
                break;
            case ENTITY_TYPE_OBJECT:
                ScriptParams[2] = CPools::GetObjectPool().GetIndex((CObject *)pPhysical);
                break;
            }
        }
        StoreParameters(3);
        return 0;
    case COMMAND_GET_NAME_OF_ITEM:
    {
        CollectParameters(1);
        ItemID = ScriptParams[0];
        const char *pItemName = CShopping::GetNameTag(ItemID);
        strncpy((char *)GetPointerToScriptVariable(SCOPE_GLOBAL), pItemName, 8);
        return 0;
    }
    case COMMAND_TASK_CLIMB:
    {
        CollectParameters(2);
        const int iPedID = ScriptParams[0];
        const bool bUsePlayerLaunchForce = ScriptParams[1] != 0;
        pTask = new CTaskComplexClimb();
        ((CTaskComplexClimb *)pTask)->SetUsePlayerLaunchForce(bUsePlayerLaunchForce);
        GivePedScriptedTask(iPedID, pTask, COMMAND_TASK_CLIMB);
        return 0;
    }
    case COMMAND_BUY_ITEM:
        CollectParameters(1);
        ItemID = ScriptParams[0];
        CShopping::Buy(ItemID, 0);
        return 0;
    case COMMAND_CLEAR_CHAR_TASKS_IMMEDIATELY:
        CollectParameters(1);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        pPed->GetPedIntelligence()->FlushImmediately(true);
        return 0;
    case COMMAND_STORE_CLOTHES_STATE:
        CShopping::StoreClothesState();
        return 0;
    case COMMAND_RESTORE_CLOTHES_STATE:
        CShopping::RestoreClothesState();
        return 0;
    case COMMAND_GET_ROPE_HEIGHT_FOR_OBJECT:
        CollectParameters(1);
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
        fRopeHeight = pObj->GetRopeHeight();
        *(float *)&ScriptParams[0] = fRopeHeight;
        StoreParameters(1);
        return 0;
    case COMMAND_SET_ROPE_HEIGHT_FOR_OBJECT:
        CollectParameters(2);
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
        pObj->SetRopeHeight(*(float *)&ScriptParams[1]);
        return 0;
    case COMMAND_GRAB_ENTITY_ON_ROPE_FOR_OBJECT:
        CollectParameters(1);
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
        ScriptParams[0] = -1;
        ScriptParams[1] = -1;
        ScriptParams[2] = -1;
        pPhysical = pObj->GetObjectCarriedWithRope();
        if (pPhysical)
        {
            switch (pPhysical->GetType())
            {
            case ENTITY_TYPE_VEHICLE:
                ScriptParams[0] = CPools::GetVehiclePool().GetIndex((CVehicle *)pPhysical);
                break;
            case ENTITY_TYPE_PED:
                ScriptParams[1] = CPools::GetPedPool().GetIndex((CPed *)pPhysical);
                break;
            case ENTITY_TYPE_OBJECT:
                ScriptParams[2] = CPools::GetObjectPool().GetIndex((CObject *)pPhysical);
                break;
            }
        }
        StoreParameters(3);
        return 0;
    case COMMAND_RELEASE_ENTITY_FROM_ROPE_FOR_OBJECT:
        CollectParameters(1);
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
        pObj->ReleaseObjectCarriedWithRope();
        return 0;
    case COMMAND_PLAYER_ENTERED_DOCK_CRANE:
        if (CTheScripts::IsPlayerOnAMission())
            FindPlayerPed(-1)->SetWantedLevel(0);
        CRopes::GetPlayerToControlDockCrane();
        CWaterLevel::ScriptWaterFogToggle(false);
        return 0;
    case COMMAND_PLAYER_ENTERED_BUILDINGSITE_CRANE:
        CRopes::GetPlayerToControlBuildingSiteCrane();
        CWaterLevel::ScriptWaterFogToggle(false);
        return 0;
    case COMMAND_PLAYER_LEFT_CRANE:
        CRopes::GetPlayerToNotControlAnyCranes();
        CWaterLevel::ScriptWaterFogToggle(true);
        return 0;
    case COMMAND_PERFORM_SEQUENCE_TASK_FROM_PROGRESS:
    {
        CollectParameters(4);
        const int iPedID = ScriptParams[0];
        const int iTaskID = CTheScripts::GetActualScriptThingIndex(ScriptParams[1], SCRIPT_THING_SEQUENCE_TASK);
        const int iProgress1 = ScriptParams[2];
        const int iProgress2 = ScriptParams[3];
        if (iTaskID >= 0 && iTaskID < CTaskSequences::MAX_NUM_SEQUENCE_TASKS)
        {
            CTaskComplexUseSequence *pTask = new CTaskComplexUseSequence(iTaskID);
            pTask->SetProgress(iProgress1, iProgress2);
            GivePedScriptedTask(iPedID, pTask, COMMAND_PERFORM_SEQUENCE_TASK_FROM_PROGRESS);
        }
        return 0;
    }
    case COMMAND_SET_NEXT_DESIRED_MOVE_STATE:
    {
        CollectParameters(1);
        const int iNextDesiredEnterCarMoveState = ScriptParams[0];
        CPedIntelligence::ms_iDesiredMoveState = iNextDesiredEnterCarMoveState;
        return 0;
    }
    case COMMAND_TASK_GOTO_CHAR_AIMING:
    {
        CollectParameters(4);
        const int iPedID = ScriptParams[0];
        const int iOtherPedID = ScriptParams[1];
        const float fSeekRadius = *(float *)&ScriptParams[2];
        const float fAimRadius = *(float *)&ScriptParams[3];

        CPed *pSecondPed = CPools::GetPedPool().GetAt(iOtherPedID);
        pTask = new CTaskComplexSeekEntityAiming(pSecondPed, fSeekRadius, fAimRadius);
        GivePedScriptedTask(iPedID, pTask, COMMAND_TASK_GOTO_CHAR_AIMING);
        return 0;
    }
    case COMMAND_GET_SEQUENCE_PROGRESS_RECURSIVE:
    {
        CollectParameters(1);
        const int iPedID = ScriptParams[0];

        pPed = CPools::GetPedPool().GetAt(iPedID);

        int iProgress1 = -1;
        int iProgress2 = -1;
        const int iStage = CPedScriptedTaskRecord::GetStatus(pPed, COMMAND_PERFORM_SEQUENCE_TASK);
        // as in COMMAND_GET_SEQUENCE_PROGRESS (script9), with its original bug: a ped with no record (-1) passes too
        if (iStage != CPedScriptedTaskRecordData::EVENT_STAGE)
        {
            CTask *pTask = pPed->GetPedIntelligence()->GetTaskPrimary();

            CTaskComplexUseSequence *pTaskSequence = (CTaskComplexUseSequence *)pTask;
            iProgress1 = pTaskSequence->GetProgress1();

            const CTask *pSubTask = pTaskSequence->GetSubTask();
            if (pSubTask && pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_USE_SEQUENCE)
            {
                iProgress2 = ((const CTaskComplexUseSequence *)pSubTask)->GetProgress1();
            }
        }
        ScriptParams[0] = iProgress1;
        ScriptParams[1] = iProgress2;
        StoreParameters(2);
        return 0;
    }
    case COMMAND_TASK_KILL_CHAR_ON_FOOT_TIMED:
    {
        CollectParameters(3);
        const int iPedID = ScriptParams[0];
        const int iOtherPedID = ScriptParams[1];
        const int iTime = ScriptParams[2];
        CPed *pSecondPed = CPools::GetPedPool().GetAt(iOtherPedID);
        pTask = new CTaskComplexKillPedOnFoot(pSecondPed, iTime, 0, 0, 0, 1);
        GivePedScriptedTask(iPedID, pTask, COMMAND_TASK_KILL_CHAR_ON_FOOT_TIMED);
        return 0;
    }
    case COMMAND_GET_NEAREST_TAG_POSITION:
        CollectParameters(3);
        NewX = *(float *)&ScriptParams[0];
        NewY = *(float *)&ScriptParams[1];
        NewZ = *(float *)&ScriptParams[2];

        pTagEntity = CTagManager::GetNearestTag(CVector(NewX, NewY, NewZ));

        // The stores are written in both arms (the original's store block has no line row: SimplifyCFG sank them with
        // merged locations). The default goes through one float (tempfloat, no location in the DWARF, as here): with
        // three separate fields of TempCoors the merge's phis come out x, y, z instead of the original's z, x, y.
        if (pTagEntity)
        {
            TempCoors = pTagEntity->GetPosition();
            ScriptParams[0] = *(Int32 *)&TempCoors.x;
            ScriptParams[1] = *(Int32 *)&TempCoors.y;
            ScriptParams[2] = *(Int32 *)&TempCoors.z;
        }
        else
        {
            tempfloat = -4000.0f;
            ScriptParams[0] = *(Int32 *)&tempfloat;
            ScriptParams[1] = *(Int32 *)&tempfloat;
            ScriptParams[2] = *(Int32 *)&tempfloat;
        }
        StoreParameters(3);
        return 0;
    case COMMAND_TASK_JETPACK:
    {
        CollectParameters(1);
        const int iPedID = ScriptParams[0];
        pTask = new CTaskSimpleJetPack(NULL, 10.0f, 0, NULL);
        GivePedScriptedTask(iPedID, pTask, COMMAND_TASK_JETPACK);
        return 0;
    }
    case COMMAND_SET_AREA51_SAM_SITE:
        CollectParameters(1);
        CObject::bArea51SamSiteDisabled = (ScriptParams[0] == 0);
        return 0;
    case COMMAND_IS_CHAR_IN_ANY_SEARCHLIGHT:
        CollectParameters(1);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        ScriptParams[0] = -1;
        LatestCmpFlagResult = false;
        if (CTheScripts::IsEntityWithinAnySearchLight(pPed, &SearchLightIndex))
        {
            ScriptParams[0] = SearchLightIndex;
            LatestCmpFlagResult = true;
        }
        StoreParameters(1);
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_IS_TRAILER_ATTACHED_TO_CAB:
        CollectParameters(2);
        pTrailer = NULL;
        if (ScriptParams[0] != -1)
            pTrailer = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        pVehicle = NULL;
        if (ScriptParams[1] != -1)
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[1]);
        if (pTrailer)
        {
            if (pVehicle)
            {
                LatestCmpFlagResult = (pTrailer->m_pTowingVehicle == pVehicle);
            }
            else
            {
                LatestCmpFlagResult = (pTrailer->m_pTowingVehicle != NULL);
            }
        }
        else
        {
            LatestCmpFlagResult = (pVehicle->GetVehicleTowedByThisOne() != NULL);
        }
        UpdateCompareFlag(LatestCmpFlagResult);
        return 0;
    case COMMAND_DETACH_TRAILER_FROM_CAB:
        CollectParameters(2);
        pTrailer = NULL;
        if (ScriptParams[0] != -1)
            pTrailer = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        pVehicle = NULL;
        if (ScriptParams[1] != -1)
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[1]);
        if (pTrailer)
        {
            pTrailer->BreakTowLink();
        }
        else
        {
            pTrailer = pVehicle->GetVehicleTowedByThisOne();
            if (pTrailer)
                pTrailer->BreakTowLink();
        }
        return 0;
    case COMMAND_GET_PLAYER_GROUP:
        CollectParameters(1);
        ScriptParams[0] = CTheScripts::GetUniqueScriptThingIndex(
            CWorld::Players[ScriptParams[0]].pPed->GetPlayerData()->m_PlayerGroup, SCRIPT_THING_PED_GROUP);
        StoreParameters(1);
        return 0;
    case COMMAND_GET_LOADED_SHOP:
    {
        const char *pShopName = CShopping::GetShopLoaded();
        char UpperCaseShopName[8];
        strncpy(UpperCaseShopName, pShopName, 8);
        MakeUpperCase(UpperCaseShopName);
        strncpy((char *)GetPointerToScriptVariable(SCOPE_GLOBAL), UpperCaseShopName, 8);
        return 0;
    }
    case COMMAND_GET_BEAT_PROXIMITY:
        CollectParameters(1);
        ActualIndex = ScriptParams[0];

        if (ActualIndex < 0)
        {
            pBeatInfo = AudioEngine.GetBeatInfo();

            if (pBeatInfo->bBeatInfoPresent)
            {
                TimeTillNextBeat = pBeatInfo->BeatWindow[ActualIndex + 10].Time;
                ScriptParams[0] = TimeTillNextBeat;
                ScriptParams[1] = pBeatInfo->BeatWindow[ActualIndex + 10].Type;
                ScriptParams[2] = pBeatInfo->BeatNumber;
                bFoundBeatInfo = true;
            }
        }
        else if (ActualIndex != 0)
        {
            pBeatInfo = AudioEngine.GetBeatInfo();

            if (pBeatInfo->bBeatInfoPresent)
            {
                TimeTillNextBeat = pBeatInfo->BeatWindow[ActualIndex + 9].Time;
                ScriptParams[0] = TimeTillNextBeat;
                ScriptParams[1] = pBeatInfo->BeatWindow[ActualIndex + 9].Type;
                ScriptParams[2] = pBeatInfo->BeatNumber;
                bFoundBeatInfo = true;
            }
        }
        else
        {
            pBeatInfo = AudioEngine.GetBeatInfo();

            if (pBeatInfo->bBeatInfoPresent)
            {
                TimeTillNextBeat = pBeatInfo->BeatWindow[10].Time;
                TimeSinceLastBeat = pBeatInfo->BeatWindow[9].Time;

                if (TimeTillNextBeat == 0 || pBeatInfo->BeatNumber == 0)
                {
                    ScriptParams[0] = TimeTillNextBeat;
                    ScriptParams[1] = pBeatInfo->BeatWindow[10].Type;
                    ScriptParams[2] = pBeatInfo->BeatNumber;
                }
                else
                {
                    if (ABS(TimeTillNextBeat) <= ABS(TimeSinceLastBeat))
                    {
                        ScriptParams[0] = TimeTillNextBeat;
                        ScriptParams[1] = pBeatInfo->BeatWindow[10].Type;
                        ScriptParams[2] = pBeatInfo->BeatNumber;
                    }
                    else
                    {
                        ScriptParams[0] = TimeSinceLastBeat;
                        ScriptParams[1] = pBeatInfo->BeatWindow[9].Type;
                        ScriptParams[2] = pBeatInfo->BeatNumber - 1;
                    }
                }
                bFoundBeatInfo = true;
            }
        }

        if (!bFoundBeatInfo)
        {
            ScriptParams[0] = -1;
            ScriptParams[1] = -1;
            ScriptParams[2] = -1;
        }
        StoreParameters(3);
        return 0;
    case COMMAND_SET_GROUP_DEFAULT_TASK_ALLOCATOR:
    {
        CollectParameters(2);
        const int iGroupID = CTheScripts::GetActualScriptThingIndex(ScriptParams[0], SCRIPT_THING_PED_GROUP);
        if (iGroupID >= 0 && iGroupID < CPedGroups::MAX_NUM_GROUPS)
            CPedGroups::ms_groups[iGroupID].GetGroupIntelligence()->SetDefaultTaskAllocatorType(ScriptParams[1]);
        return 0;
    }
    case COMMAND_SET_PLAYER_GROUP_RECRUITMENT:
        CollectParameters(2);
        if (ScriptParams[1])
            CWorld::Players[ScriptParams[0]].pPed->GetPlayerData()->m_GroupStuffDisabled = false;
        else
            CWorld::Players[ScriptParams[0]].pPed->GetPlayerData()->m_GroupStuffDisabled = true;
        return 0;
    case COMMAND_ACTIVATE_HELI_SPEED_CHEAT:
        CollectParameters(2);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        pVehicle->AutoPilot.SpeedCheat = ScriptParams[1];
        return 0;
    case COMMAND_TASK_SET_CHAR_DECISION_MAKER:
    {
        CollectParameters(2);
        const int iPedID = ScriptParams[0];
        int iDecisionMakerIndex = ScriptParams[1];
        if (iDecisionMakerIndex != -1)
            iDecisionMakerIndex =
                CTheScripts::GetActualScriptThingIndex(iDecisionMakerIndex, SCRIPT_THING_DECISION_MAKER);

        if (iPedID != -1)
        {
            pPed = CPools::GetPedPool().GetAt(iPedID);
            pPed->GetPedIntelligence()->SetPedDecisionMakerType(iDecisionMakerIndex);
        }
        else
        {
            pTask = new CTaskSimpleSetCharDecisionMaker(iDecisionMakerIndex);
            GivePedScriptedTask(iPedID, pTask, COMMAND_TASK_SET_CHAR_DECISION_MAKER);
        }
        return 0;
    }
    case COMMAND_DELETE_MISSION_TRAIN:
        CollectParameters(1);
        pTrainEngine = (CTrain *)CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        if (pTrainEngine)
            CTrain::RemoveOneMissionTrain(pTrainEngine);
        return 0;
    case COMMAND_MARK_MISSION_TRAIN_AS_NO_LONGER_NEEDED:
        CollectParameters(1);
        pTrainEngine = (CTrain *)CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        if (pTrainEngine)
            CTrain::ReleaseOneMissionTrain(pTrainEngine);
        return 0;
    case COMMAND_SET_BLIP_ALWAYS_DISPLAY_ON_ZOOMED_RADAR:
        CollectParameters(2);
        CRadar::SetBlipAlwaysDisplayInZoom(ScriptParams[0], ScriptParams[1]);
        return 0;
    case COMMAND_REQUEST_CAR_RECORDING:
        CollectParameters(1);
        CVehicleRecording::RequestRecordingFile(ScriptParams[0]);
        return 0;
    case COMMAND_HAS_CAR_RECORDING_BEEN_LOADED:
        CollectParameters(1);
        UpdateCompareFlag(CVehicleRecording::HasRecordingFileBeenLoaded(ScriptParams[0]));
        return 0;
    case COMMAND_GET_OBJECT_QUATERNION:
        CollectParameters(1);
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
        pRwMatrix = pObj->GetRwMatrix();
        temp_quat.Set(*pRwMatrix);
        *(float *)&ScriptParams[0] = temp_quat.x;
        *(float *)&ScriptParams[1] = temp_quat.y;
        *(float *)&ScriptParams[2] = temp_quat.z;
        *(float *)&ScriptParams[3] = temp_quat.w;
        StoreParameters(4);
        return 0;
    case COMMAND_SET_OBJECT_QUATERNION:
        CollectParameters(5);
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
        temp_quat.Set(*(float *)&ScriptParams[1], *(float *)&ScriptParams[2], *(float *)&ScriptParams[3],
                      *(float *)&ScriptParams[4]);
        temp_quat.Get(&temp_matrix);
        TempCoors = pObj->GetPosition();
        pObj->SetMatrix(CMatrix(&temp_matrix, false));
        pObj->SetPosition(TempCoors);
        return 0;
    case COMMAND_GET_VEHICLE_QUATERNION:
        CollectParameters(1);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        pRwMatrix = pVehicle->GetRwMatrix();
        temp_quat.Set(*pRwMatrix);
        *(float *)&ScriptParams[0] = temp_quat.x;
        *(float *)&ScriptParams[1] = temp_quat.y;
        *(float *)&ScriptParams[2] = temp_quat.z;
        *(float *)&ScriptParams[3] = temp_quat.w;
        StoreParameters(4);
        return 0;
    case COMMAND_SET_VEHICLE_QUATERNION:
        CollectParameters(5);
        pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        temp_quat.Set(*(float *)&ScriptParams[1], *(float *)&ScriptParams[2], *(float *)&ScriptParams[3],
                      *(float *)&ScriptParams[4]);
        temp_quat.Get(&temp_matrix);
        TempCoors = pVehicle->GetPosition();
        pVehicle->SetMatrix(CMatrix(&temp_matrix, false));
        pVehicle->SetPosition(TempCoors);
        return 0;
    case COMMAND_SET_MISSION_TRAIN_COORDINATES:
        CollectParameters(4);
        pTrainEngine = (CTrain *)CPools::GetVehiclePool().GetAt(ScriptParams[0]);
        CTrain::SetNewTrainPosition(
            pTrainEngine, CVector(*(float *)&ScriptParams[1], *(float *)&ScriptParams[2], *(float *)&ScriptParams[3]));
        return 0;
    case COMMAND_TASK_COMPLEX_PICKUP_OBJECT:
    {
        CollectParameters(2);
        pObj = CPools::GetObjectPool().GetAt(ScriptParams[1]);
        pTask = new CTaskComplexGoPickUpEntity(pObj, ANIM_CARRY_BOX);
        GivePedScriptedTask(ScriptParams[0], pTask, COMMAND_TASK_COMPLEX_PICKUP_OBJECT);
        return 0;
    }
    case COMMAND_LISTEN_TO_PLAYER_GROUP_COMMANDS:
        CollectParameters(2);
        pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
        if (ScriptParams[1])
            pPed->m_nPedFlags.bDoesntListenToPlayerGroupCommands = false;
        else
            pPed->m_nPedFlags.bDoesntListenToPlayerGroupCommands = true;
        return 0;
    case COMMAND_SET_PLAYER_ENTER_CAR_BUTTON:
        CollectParameters(2);
        CPad::GetPad(ScriptParams[0])->bDisablePlayerEnterCar = (ScriptParams[1] == 0);
        return 0;
    case COMMAND_TASK_CHAR_SLIDE_TO_COORD:
    {
        CollectParameters(6);
        const int iPedID = ScriptParams[0];
        const float x = *(float *)&ScriptParams[1];
        const float y = *(float *)&ScriptParams[2];
        const float z = *(float *)&ScriptParams[3];
        const float heading = *(float *)&ScriptParams[4] * PI / 180.0f;
        float speed = *(float *)&ScriptParams[5];
        if (speed < 0.0f)
            speed = 0.1f;

        CVector v(x, y, z);

        pTask = new CTaskComplexSequence;
        ((CTaskComplexSequence *)pTask)
            ->AddTask(new CTaskComplexGoToPointAndStandStill(
                PEDMOVE_WALK, v, CTaskComplexGoToPointAndStandStill::ms_fTargetRadius,
                CTaskComplexGoToPointAndStandStill::ms_fSlowDownDistance, false, false));
        ((CTaskComplexSequence *)pTask)->AddTask(new CTaskSimpleSlideToCoord(v, heading, speed));

        GivePedScriptedTask(iPedID, pTask, COMMAND_TASK_CHAR_SLIDE_TO_COORD);
        return 0;
    }
        //H19MORE
    case COMMAND_SET_NO_POLICE_DURING_LA_RIOTS:
    case COMMAND_CLEAR_HELP_WITH_THIS_LABEL:
    case COMMAND_IS_SEARCHLIGHT_BULB_ON:
    case COMMAND_CREATE_OIL_PUDDLE:
    case COMMAND_TASK_OPEN_PASSENGER_DOOR:
    case COMMAND_ADD_INT_TO_VAR_CONSOLE:
    case COMMAND_GIVE_PLAYER_TATTOO:
    case COMMAND_SET_CHAR_TYRES_CAN_BE_BURST:
    case COMMAND_ADD_FLOAT_TO_VAR_CONSOLE:
    case COMMAND_TASK_DRAG_CHAR_FROM_CAR:
    case COMMAND_BUY_TATTOO:
    case COMMAND_DELETE_WINCH_FOR_HELI:
    case COMMAND_ATTACH_CAR_TO_ROPE_FOR_OBJECT:
    case COMMAND_ATTACH_CHAR_TO_ROPE_FOR_OBJECT:
    case COMMAND_ATTACH_OBJECT_TO_ROPE_FOR_OBJECT:
    case COMMAND_SET_NEXT_EVENT_RESPONSE_SEQUENCE:
    case COMMAND_GET_SEARCHLIGHT_COORDS:
    case COMMAND_GET_TRAILER_ATTACHED_TO_CAB:
    case COMMAND_GET_CAB_ATTACHED_TO_TRAILER:
    case COMMAND_SET_BEAT_ZONE_SIZE:
    case COMMAND_DISPLAY_TWO_ONSCREEN_COUNTERS:
    case COMMAND_DISPLAY_TWO_ONSCREEN_COUNTERS_WITH_STRING:
    case COMMAND_DISPLAY_NTH_TWO_ONSCREEN_COUNTERS:
    case COMMAND_DISPLAY_NTH_TWO_ONSCREEN_COUNTERS_WITH_STRING:
    case COMMAND_HELI_AIM_AHEAD_OF_TARGET_ENTITY:
    case COMMAND_DISPLAY_PLAYBACK_RECORDED_CAR:
    case COMMAND_DISPLAY_DEBUG_MESSAGE:
    case COMMAND_TASK_SIMPLE_PUTDOWN_OBJECT:
    case COMMAND_SET_BULLET_WHIZZ_BY_DISTANCE:
    case COMMAND_SET_TWO_PLAYER_CAM_MODE_SEPARATE_CARS:
        return 0;
    }
    return -1;
}
