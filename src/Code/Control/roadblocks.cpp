#include "roadblocks.h"
#include "pathfind.h"
#include "../Core/fileMgr.h"
#include "../Core/General.h"
#include "../Core/Timer.h"
#include "../Core/Wanted.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Collision/ColPoint.h"
#include "../Maths/Maths.h"
#include "../Maths/matrix.h"
#include "../Objects/Object.h"
#include "../Peds/Ped.h"
#include "../Vehicles/Vehicle.h"
#include "../Vehicles/Automobile.h"
#include "../Vehicles/DamageMgr.h"
#include "../Core/Fire.h"
#include "../Core/ModelIndices.h"
#include "carctrl.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Peds/CivilianPed.h"
#include "../Peds/copped.h"
#include "../Peds/Gangs.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/pedplacement.h"
#include "../Peds/population.h"
#include "../Peds/PopCycle.h"
#include "../Renderer/Streaming.h"
#include "../RwStuff/VisibilityPlugins.h"
#include "../Task/TaskAttack.h"
#include "../Task/TaskBasic.h"
#include "../Task/TaskGoTo.h"
#include "../Event/Events.h"
#include "../Weapons/WeaponInfo.h"
#include "../Core/ModelIds.h"

// names ours, not the original's (unconfirmed)
#define ROADBLOCK_CREATION_DIST 90.0f  // road blocks are made within this range of the player
#define ROADBLOCK_PAIR_DIST 30.0f  // how close a second node must be to make one road block across both
#define ROADBLOCK_PAIR_MIN_DOT 0.7f  // and how parallel the two roads must be
#define ROADBLOCK_PED_KEEP_TIME 10000  // ms its peds use the normal removal range
#define ROADBLOCK_CAR_KEEP_TIME 7000  // ms its cars use the normal removal range
#define ROADBLOCK_OBJECT_LIFETIME 600000  // ms before the road block's objects are removed
#define ROADBLOCK_FIRE_SIZE 2.8f  // the fires on a gang road block
#define ROADBLOCK_FIRE_BURN_TIME 60000
#define ROADBLOCK_FIRE_REMOVAL_DIST 92
#define ROADBLOCK_CAR_MIN_UP_Z 0.94f  // a car tilted more than this is not added

Int32 CRoadBlocks::NumRoadBlocks;
CNodeAddress CRoadBlocks::RoadBlockNodes[MAXNUMROADBLOCKS];
UInt8 CRoadBlocks::InOrOut[MAXNUMROADBLOCKS];
CScriptRoadBlock CRoadBlocks::aScriptRoadBlocks[MAXNUMSCRIPTROADBLOCKS];
bool CRoadBlocks::bGenerateDynamicRoadBlocks;

void CRoadBlocks::Init()
{
    Int32 R;

    bGenerateDynamicRoadBlocks = false;

    for (R = 0; R < MAXNUMROADBLOCKS; R++)
    {
        InOrOut[R] = true;
    }

    u_native FileID = CFileMgr::OpenFile("data\\paths\\roadblox.dat", "rb");

    CFileMgr::ReadEndian(FileID, &NumRoadBlocks, 1);
    CFileMgr::ReadEndian(FileID, RoadBlockNodes, MAXNUMROADBLOCKS);

    CFileMgr::CloseFile(FileID);

    ClearScriptRoadBlocks();
}

// The GetRoadBlockNodeInfo tests (no `== true`) and `ListNode != ListNode2` are written as the PC 1.0 build has them
// (#2420); Android's code and DWARF are the same either way.
void CRoadBlocks::GenerateRoadBlocks()
{
    Int32 Batch;
    float Width, DiffX, DiffY, Width2, Distance;
    CMatrix OurMat, OurMat2;
    Int16 NumCarsGenerated;
    Int32 ListNode, ListNode2;
    CNodeAddress Node, Node2;
    CVector VecAlongRoadBlock, VecAlongRoadBlock2, v1, v2;
    CPathNode *pNode, *pNode2;
    CColPoint TestColPoint;
    CEntity *pEntity;

    if (FindPlayerWanted(-1)->m_nChanceOnRoadBlock && FindPlayerVehicle(-1, false))
    {
        if (!bGenerateDynamicRoadBlocks)
        {
            for (ListNode = 0; ListNode < MAXNUMROADBLOCKS; ListNode++)
            {
                InOrOut[ListNode] = true;
            }
        }

        // a sixteenth of the list each frame
        Batch = CTimer::m_FrameCounter & 15;

        bGenerateDynamicRoadBlocks = true;

        for (ListNode = Batch * MAXNUMROADBLOCKS / 16;
             ListNode < MIN(NumRoadBlocks, (Batch + 1) * MAXNUMROADBLOCKS / 16); ListNode++)
        {
            Node = RoadBlockNodes[ListNode];

            if (!ThePaths.IsRegionLoaded(Node))
            {
                continue;
            }

            pNode = ThePaths.FindNodePointer(Node);

            DiffX = FindPlayerCoors(-1).x - pNode->GetCoors().x;

            if (DiffX > -ROADBLOCK_CREATION_DIST && DiffX < ROADBLOCK_CREATION_DIST)
            {
                DiffY = FindPlayerCoors(-1).y - pNode->GetCoors().y;

                if (DiffY > -ROADBLOCK_CREATION_DIST && DiffY < ROADBLOCK_CREATION_DIST)
                {
                    Distance = CMaths::Sqrt(DiffX * DiffX + DiffY * DiffY);

                    if (Distance < ROADBLOCK_CREATION_DIST)
                    {
                        if (!InOrOut[ListNode])
                        {
                            InOrOut[ListNode] = true;

                            if ((CGeneral::GetRandomNumber() & 127) < FindPlayerWanted(-1)->m_nChanceOnRoadBlock)
                            {
                                if (GetRoadBlockNodeInfo(Node, Width, VecAlongRoadBlock))
                                {
                                    if (pNode->Width)
                                    {
                                        float Reservation = pNode->Width / 16.0f;

                                        CreateRoadBlockBetween2Points(
                                            pNode->GetCoors() + (Reservation + Width * 0.5f) * VecAlongRoadBlock,
                                            pNode->GetCoors() + Reservation * VecAlongRoadBlock, false);
                                        CreateRoadBlockBetween2Points(
                                            pNode->GetCoors() - Reservation * VecAlongRoadBlock,
                                            pNode->GetCoors() - (Reservation + Width * 0.5f) * VecAlongRoadBlock,
                                            false);
                                    }
                                    else
                                    {
                                        for (ListNode2 = 0; ListNode2 < NumRoadBlocks; ListNode2++)
                                        {
                                            Node2 = RoadBlockNodes[ListNode2];

                                            if (ListNode != ListNode2 && !InOrOut[ListNode2] &&
                                                ThePaths.IsRegionLoaded(Node2))
                                            {
                                                pNode2 = ThePaths.FindNodePointer(Node2);

                                                DiffX = pNode->GetCoors().x - pNode2->GetCoors().x;

                                                if (DiffX > -ROADBLOCK_PAIR_DIST && DiffX < ROADBLOCK_PAIR_DIST)
                                                {
                                                    DiffY = pNode->GetCoors().y - pNode2->GetCoors().y;

                                                    if (DiffY > -ROADBLOCK_PAIR_DIST && DiffY < ROADBLOCK_PAIR_DIST)
                                                    {
                                                        if (GetRoadBlockNodeInfo(Node2, Width2, VecAlongRoadBlock2) &&
                                                            Width == Width2 &&
                                                            CMaths::Abs(
                                                                DotProduct(VecAlongRoadBlock, VecAlongRoadBlock2)) >
                                                                ROADBLOCK_PAIR_MIN_DOT)
                                                        {
                                                            v1 = pNode->GetCoors() + CVector(0.0f, 0.0f, 1.0f);
                                                            v2 = pNode2->GetCoors() + CVector(0.0f, 0.0f, 1.0f);

                                                            if (!CWorld::ProcessLineOfSight(
                                                                    v1, v2, TestColPoint, pEntity, true, false, false,
                                                                    false, false, false, false, false))
                                                            {
                                                                VecAlongRoadBlock =
                                                                    pNode2->GetCoors() - pNode->GetCoors();
                                                                VecAlongRoadBlock.Normalise();

                                                                CreateRoadBlockBetween2Points(
                                                                    pNode2->GetCoors() +
                                                                        (Width * 0.5f) * VecAlongRoadBlock,
                                                                    pNode->GetCoors() -
                                                                        (Width * 0.5f) * VecAlongRoadBlock,
                                                                    false);

                                                                InOrOut[ListNode2] = true;

                                                                break;
                                                            }
                                                        }
                                                    }
                                                }
                                            }
                                        }

                                        if (ListNode2 == NumRoadBlocks)
                                        {
                                            CreateRoadBlockBetween2Points(
                                                pNode->GetCoors() + (Width * 0.5f) * VecAlongRoadBlock,
                                                pNode->GetCoors() - (Width * 0.5f) * VecAlongRoadBlock, false);
                                        }
                                    }
                                }
                            }
                        }
                    }
                    else
                    {
                        InOrOut[ListNode] = false;
                    }
                }
                else
                {
                    InOrOut[ListNode] = false;
                }
            }
            else
            {
                InOrOut[ListNode] = false;
            }
        }
    }
    else
    {
        bGenerateDynamicRoadBlocks = false;
    }

    // one script road block each frame
    Int32 ScriptRoadBlock = CTimer::m_FrameCounter & (MAXNUMSCRIPTROADBLOCKS - 1);

    if (aScriptRoadBlocks[ScriptRoadBlock].bActive)
    {
        CVector Center;
        Center = (aScriptRoadBlocks[ScriptRoadBlock].Coors1 + aScriptRoadBlocks[ScriptRoadBlock].Coors2) * 0.5f;

        Distance = (Center - FindPlayerCoors(-1)).Magnitude();

        if (Distance < ROADBLOCK_CREATION_DIST)
        {
            if (aScriptRoadBlocks[ScriptRoadBlock].bSafeToCreate)
            {
                CreateRoadBlockBetween2Points(aScriptRoadBlocks[ScriptRoadBlock].Coors1,
                                              aScriptRoadBlocks[ScriptRoadBlock].Coors2,
                                              aScriptRoadBlocks[ScriptRoadBlock].bGangRoadBlock);

                aScriptRoadBlocks[ScriptRoadBlock].bSafeToCreate = false;
            }
        }
        else
        {
            aScriptRoadBlocks[ScriptRoadBlock].bSafeToCreate = true;
        }
    }
}

bool CRoadBlocks::GenerateRoadBlockPedsForCar(CVehicle *pVehicle, int nOrientationToCar, ePedType pedType)
{
    CPed *pNewPed;
    float PosMultiplier;
    int i;
    int32 modelId = 0;
    eCopType copType;
    CMatrix matNew;
    bool bCarIsVan = false;

    CVector vecPositionsCar[6] = {CVector(-1.5f, 1.9f, 0.0f), CVector(-1.5f, -2.6f, 0.0f), CVector(1.5f, 1.9f, 0.0f),
                                  CVector(1.5f, -2.6f, 0.0f), CVector(-1.5f, 0.0f, 0.0f),  CVector(1.5f, 0.0f, 0.0f)};

    CVector vecPositionsVan[6] = {CVector(0.0f, 3.2f, 0.0f),   CVector(1.5f, -1.8f, 0.0f), CVector(0.0f, 3.2f, 0.0f),
                                  CVector(-1.5f, -1.8f, 0.0f), CVector(-1.5f, 0.0f, 0.0f), CVector(1.5f, 0.0f, 0.0f)};

    CEntity *pPlayer;
    CVector vecPositionForPed;

    if (FindPlayerVehicle(-1, false))
    {
        pPlayer = FindPlayerVehicle(-1, false);
    }

    if (pedType == PEDTYPE_COP)
    {
        switch (pVehicle->GetModelIndex())
        {
        case MODEL_ENFORCER:
            bCarIsVan = true;
            copType = COPTYPE_SWAT;
            modelId = MODEL_SWAT;
            break;

        case MODEL_FBIRANCH:
            bCarIsVan = true;
            copType = COPTYPE_FBI;
            modelId = MODEL_FBI;
            break;

        case MODEL_BARRACKS:
            bCarIsVan = true;
            copType = COPTYPE_ARMY;
            modelId = MODEL_ARMY;
            break;

        case MODEL_COPCARRU:
            bCarIsVan = true;
            copType = COPTYPE_NORMAL;
            break;

        default:
            bCarIsVan = false;
            copType = COPTYPE_NORMAL;
            break;
        }
    }
    else if (pedType >= PEDTYPE_GANG1 && pedType <= PEDTYPE_GANG10)
    {
        for (i = 0; i < 10; i++)
        {
            if (CPopCycle::m_pCurrZoneInfo->aGangStrengths[i])
            {
                modelId = CGangs::ChooseGangPedModel(i);

                if (modelId != -1)
                {
                    break;
                }
            }
        }

        if (modelId == -1)
        {
            return false;
        }
    }

    PosMultiplier = pVehicle->GetColModel().GetBoundRadius() /
                    CModelInfo::GetColModel(CStreaming::GetDefaultCopCarModel(false)).GetBoundRadius();

    for (i = 0; i < pVehicle->NumPedsForRoadBlock; i++)
    {
        if (bCarIsVan)
        {
            vecPositionForPed = pVehicle->GetMatrix() * (vecPositionsVan[nOrientationToCar * 2 + i] * PosMultiplier);
        }
        else
        {
            vecPositionForPed = pVehicle->GetMatrix() * (vecPositionsCar[nOrientationToCar * 2 + i] * PosMultiplier);
        }

        if (pedType == PEDTYPE_COP)
        {
            if (copType == COPTYPE_NORMAL || CStreaming::HasModelLoaded(modelId))
            {
                pNewPed = new CCopPed(copType);

                if (copType == COPTYPE_NORMAL)
                {
                    pNewPed->SetCurrentWeapon(WEAPONTYPE_PISTOL);
                }
            }
            else
            {
                pNewPed = new CCopPed(COPTYPE_NORMAL);
                pNewPed->SetCurrentWeapon(WEAPONTYPE_PISTOL);
            }
        }
        else
        {
            pNewPed = new CCivilianPed(pedType, modelId);
            pNewPed->SetCurrentWeapon(WEAPONTYPE_PISTOL);
        }

        CPedPlacement::FindZCoorForPed(&vecPositionForPed);

        pNewPed->SetPosition(vecPositionForPed);
        pNewPed->SetOrientation(0.0f, 0.0f, -PI / 2.0f);

        if (pedType == PEDTYPE_COP)
        {
            ((CCopPed *)pNewPed)->m_bRoadBlockCop = true;
            pNewPed->GetPedIntelligence()->AddTaskPrimary(
                new CTaskComplexWanderCop(PEDMOVE_STILL, CGeneral::GetRandomNumberInRange(0, 8)), false);
        }

        pNewPed->GetPedIntelligence()->AddTaskDefault(new CTaskSimpleStandStill(0, true, false, 8.0f), false);

        pNewPed->m_nPedFlags.bStayInSamePlace = true;
        pNewPed->DontUseSmallerRemovalRange = CTimer::GetTimeInMilliseconds() + ROADBLOCK_PED_KEEP_TIME;
        pNewPed->m_nPedFlags.bNotAllowedToDuck = true;

        if (!bCarIsVan || nOrientationToCar != 2)
        {
            pNewPed->m_nPedFlags.bCrouchWhenShooting = true;
        }
        else
        {
            pNewPed->m_nPedFlags.bCrouchWhenShooting = false;
        }

        pNewPed->m_pMyVehicle = pVehicle;
        REGREF(pVehicle, (CEntity **)&pNewPed->m_pMyVehicle);
        pNewPed->m_nPedFlags.bCullExtraFarAway = true;
        CVisibilityPlugins::SetClumpAlpha((RpClump *)pNewPed->GetRwObject(), 0);

        if (pedType != PEDTYPE_COP)
        {
            Int32 RandomInt = CGeneral::GetRandomNumberInRange(0, 100);
            eWeaponType weaponType = WEAPONTYPE_UNARMED;

            if (CGangs::Gang[pedType - PEDTYPE_GANG1].ThirdWeapon)
            {
                if (RandomInt < 33)
                {
                    weaponType = CGangs::Gang[pedType - PEDTYPE_GANG1].FirstWeapon;
                }
                else if (RandomInt < 66)
                {
                    weaponType = CGangs::Gang[pedType - PEDTYPE_GANG1].SecondWeapon;
                }
                else
                {
                    weaponType = CGangs::Gang[pedType - PEDTYPE_GANG1].ThirdWeapon;
                }
            }
            else if (CGangs::Gang[pedType - PEDTYPE_GANG1].SecondWeapon)
            {
                if (RandomInt >= 50)
                {
                    weaponType = CGangs::Gang[pedType - PEDTYPE_GANG1].SecondWeapon;
                }
                else
                {
                    weaponType = CGangs::Gang[pedType - PEDTYPE_GANG1].FirstWeapon;
                }
            }
            else
            {
                weaponType = CGangs::Gang[pedType - PEDTYPE_GANG1].FirstWeapon;
            }

            if (weaponType)
            {
                pNewPed->GiveDelayedWeapon(weaponType, 25001);
                pNewPed->SetCurrentWeapon(CWeaponInfo::GetWeaponInfo(weaponType, 1)->m_nWeaponSlot);
            }
        }

        CWorld::Add(pNewPed);

        CTaskComplexKillPedOnFoot *pTaskKill = new CTaskComplexKillPedOnFoot(FindPlayerPed(-1), -1, 0, 0, 0, 1);
        CEventScriptCommand event(CTaskManager::TASK_PRIORITY_PRIMARY, pTaskKill, false);
        pNewPed->GetPedIntelligence()->AddEvent(event, false);
    }

    return true;
}

void CRoadBlocks::CreateRoadBlockBetween2Points(CVector Point1, CVector Point2, Bool bGangRoadBlock)
{
    float Width, Gap, CarLength, CarWidth, AlongLine, RandomRot, BarrierLength, BarrierWidth;
    CVector DiffUnit, TowardPlayerUnit, Diff, Center;
    Int32 Num, NumCars, NumObjects;
    CMatrix OurMat;
    UInt32 ModelIndex;
    CAutomobile *pNewCar;
    CObject *pNewObj;
    bool bGroundFound;
    bool aCarsFacingPlayer[5];
    CVector BoundBoxMin, BoundBoxMax, BoxMinTrans, BoxMaxTrans;

    Diff = Point2 - Point1;

    Width = Diff.Magnitude();
    Center = (Point1 + Point2) * 0.5f;
    DiffUnit = Diff;
    DiffUnit.Normalise();

    TowardPlayerUnit.x = DiffUnit.y;
    TowardPlayerUnit.y = -DiffUnit.x;
    TowardPlayerUnit.z = 0.0f;
    TowardPlayerUnit.Normalise();

    if (DotProduct(FindPlayerCoors(-1) - Center, TowardPlayerUnit) < 0.0f)
    {
        TowardPlayerUnit *= -1.0f;
    }

    if (bGangRoadBlock)
    {
        ModelIndex = CPopulation::PickRiotRoadBlockCar();

        if (ModelIndex == -1)
        {
            return;
        }
    }
    else
    {
        if (FindPlayerWanted(-1)->AreArmyRequired())
        {
            ModelIndex = MODEL_BARRACKS;
        }
        else if (FindPlayerWanted(-1)->AreFbiRequired())
        {
            ModelIndex = MODEL_FBIRANCH;
        }
        else if (FindPlayerWanted(-1)->AreSwatRequired())
        {
            ModelIndex = MODEL_ENFORCER;
        }
        else
        {
            ModelIndex = CStreaming::GetDefaultCopCarModel(false);
        }

        if (!CStreaming::HasModelLoaded(ModelIndex))
        {
            ModelIndex = CStreaming::GetDefaultCopCarModel(false);
        }

        if (ModelIndex == MODEL_COPBIKE)
        {
            return;
        }
    }

    BoundBoxMin = CModelInfo::GetColModel(ModelIndex).GetBoundBoxMin();
    BoundBoxMax = CModelInfo::GetColModel(ModelIndex).GetBoundBoxMax();

    CarWidth = BoundBoxMax.x - BoundBoxMin.x + 2.0f;
    CarLength = BoundBoxMax.y - BoundBoxMin.y + 0.2f;

    if (bGangRoadBlock)
    {
        CarLength += 0.5f;
    }

    NumCars = 0;
    Gap = Width;

    for (Num = 0; Num < 5; Num++)
    {
        if (bGangRoadBlock || ModelIndex == MODEL_BARRACKS)
        {
            aCarsFacingPlayer[Num] = false;
        }
        else
        {
            aCarsFacingPlayer[Num] = CGeneral::GetRandomNumber() & 1;
        }

        if (aCarsFacingPlayer[Num])
        {
            if (Gap >= CarWidth)
            {
                Gap -= CarWidth;
                NumCars++;
                if (NumCars == 5)
                    break;
            }
            else
            {
                break;
            }
        }
        else
        {
            if (Gap >= CarLength)
            {
                Gap -= CarLength;
                NumCars++;
                if (NumCars == 5)
                    break;
            }
            else
            {
                break;
            }
        }
    }

    Gap /= NumCars + 1;
    AlongLine = Gap;

    for (Num = 0; Num < NumCars; Num++)
    {
        bool bPlaceOnSide;

        if (aCarsFacingPlayer[Num])
        {
            bPlaceOnSide = false;

            OurMat.xy = TowardPlayerUnit.x;
            OurMat.yy = TowardPlayerUnit.y;
            OurMat.zy = TowardPlayerUnit.z;
            OurMat.xx = TowardPlayerUnit.y;
            OurMat.yx = -TowardPlayerUnit.x;
            OurMat.zx = 0.0f;
            OurMat.xz = 0.0f;
            OurMat.yz = 0.0f;
            OurMat.zz = 1.0f;

            if (bGangRoadBlock)
            {
                RandomRot = ((CGeneral::GetRandomNumber() & 255) - 128) * 0.004f;
            }
            else
            {
                RandomRot = ((CGeneral::GetRandomNumber() & 255) - 128) * 0.002f;
            }

            OurMat.RotateZ(RandomRot);

            AlongLine += CarWidth * 0.5f;
        }
        else
        {
            if (bGangRoadBlock)
            {
                bPlaceOnSide = (CGeneral::GetRandomNumber() & 255) < 64;
            }
            else
            {
                bPlaceOnSide = false;
            }

            OurMat.xy = DiffUnit.x;
            OurMat.yy = DiffUnit.y;
            OurMat.zy = DiffUnit.z;

            if (bPlaceOnSide)
            {
                OurMat.xx = 0.0f;
                OurMat.yx = 0.0f;
                OurMat.zx = 1.0f;
                OurMat.xz = -DiffUnit.y;
                OurMat.yz = DiffUnit.x;
                OurMat.zz = 0.0f;
            }
            else
            {
                OurMat.xx = DiffUnit.y;
                OurMat.yx = -DiffUnit.x;
                OurMat.zx = 0.0f;
                OurMat.xz = 0.0f;
                OurMat.yz = 0.0f;
                OurMat.zz = 1.0f;
            }

            if (CGeneral::GetRandomNumber() & 1)
            {
                if (bPlaceOnSide == true)
                {
                    OurMat.RotateY(PI);
                }
                else
                {
                    OurMat.RotateZ(PI);
                }
            }

            if (bGangRoadBlock)
            {
                RandomRot = ((CGeneral::GetRandomNumber() & 255) - 128) * 0.006f;
            }
            else
            {
                RandomRot = ((CGeneral::GetRandomNumber() & 255) - 128) * 0.003f;
            }

            OurMat.RotateZ(RandomRot);

            AlongLine += CarLength * 0.5f;
        }

        OurMat.SetTranslateOnly(Point1 + AlongLine * DiffUnit);

        if (bPlaceOnSide)
        {
            OurMat.GetTranslate().z += 0.3f - BoundBoxMin.x;
        }
        else
        {
            OurMat.GetTranslate().z += 0.3f - BoundBoxMin.z;
        }

        AlongLine += CarLength * 0.5f + Gap;

        BoxMinTrans = Multiply3x3(BoundBoxMin, OurMat);
        BoxMinTrans += OurMat.GetTranslate();
        BoxMaxTrans = Multiply3x3(BoundBoxMax, OurMat);
        BoxMaxTrans += OurMat.GetTranslate();

        if (ClearSpaceForRoadBlockObject(BoxMinTrans, BoxMaxTrans) == true)
        {
            if (bGangRoadBlock && (bPlaceOnSide || (CGeneral::GetRandomNumber() & 255) < 64))
            {
                pNewObj = new CObject(MI_ROADBLOCKFUCKEDCAR1, true);
                pNewObj->GetMatrix() = OurMat;
                pNewObj->SetPosition(OurMat.GetTranslate());
                pNewObj->SetIsStatic(false);

                CObject::nNoTempObjects++;
                pNewObj->ObjectCreatedBy = TEMP_OBJECT;
                pNewObj->m_nEndOfLifeTime = CTimer::GetTimeInMilliseconds() + ROADBLOCK_OBJECT_LIFETIME;

                CWorld::Add(pNewObj);

                gFireManager.StartFire(pNewObj, NULL, ROADBLOCK_FIRE_SIZE, true, ROADBLOCK_FIRE_BURN_TIME, 2);

                if (pNewObj->m_pFire)
                {
                    pNewObj->m_pFire->m_RemovalDist = ROADBLOCK_FIRE_REMOVAL_DIST;
                }
            }
            else
            {
                bool bStartFire = false;

                pNewCar = new CAutomobile(ModelIndex, RANDOM_VEHICLE, true);
                pNewCar->SetStatus(STATUS_ABANDONED);

                OurMat.GetTranslate().z += pNewCar->GetHeightAboveRoad() - 0.6f;

                pNewCar->GetMatrix() = OurMat;
                pNewCar->PlaceOnRoadProperly();

                pNewCar->SetIsStatic(false);
                pNewCar->UpdateRwMatrix();

                pNewCar->m_eDoorLockState = CARLOCK_UNLOCKED;

                CCarCtrl::JoinCarWithRoadSystem(pNewCar);

                pNewCar->m_nVehicleFlags.bEngineOn = false;
                pNewCar->AutoPilot.Mission = CAutoPilot::MISSION_NONE;
                pNewCar->AutoPilot.TempAction = CAutoPilot::TEMPACT_NONE;
                pNewCar->AutoPilot.OldLane = pNewCar->AutoPilot.NewLane = 0;
                pNewCar->AutoPilot.CruiseSpeed = pNewCar->AutoPilot.ActualSpeed = 0;
                pNewCar->m_nVehicleFlags.bIsLocked = false;
                pNewCar->m_nVehicleFlags.bNeverUseSmallerRemovalRange = true;

                if (bGangRoadBlock)
                {
                    if (CGeneral::GetRandomNumberInRange(0, 4))
                    {
                        pNewCar->BlowUpCarCutSceneNoExtras(true, true, true, true);
                        pNewCar->m_nTimeOfDeath += 1000000;
                        bStartFire = true;
                    }
                    else
                    {
                        pNewCar->SetTotalDamage(true);
                    }
                }
                else
                {
                    if (pNewCar->UsesSiren())
                    {
                        if (CGeneral::GetRandomNumber() & 1)
                        {
                            pNewCar->m_nVehicleFlags.bSirenOrAlarm = true;
                        }
                    }
                }

                if (pNewCar->GetMatrix().GetUp().z > ROADBLOCK_CAR_MIN_UP_Z)
                {
                    CVisibilityPlugins::SetClumpAlpha((RpClump *)pNewCar->GetRwObject(), 0);
                    CWorld::Add(pNewCar);

                    pNewCar->m_nVehicleFlags.bCreateRoadBlockPeds = true;
                    pNewCar->DontUseSmallerRemovalRange = CTimer::GetTimeInMilliseconds() + ROADBLOCK_CAR_KEEP_TIME;
                    pNewCar->NumPedsForRoadBlock = (NumCars > 3) ? 1 : 2;

                    // where GenerateRoadBlockPedsForCar puts the peds (its nOrientationToCar): 0 on the car's left,
                    // 1 on its right, 2 at its sides when it faces the player
                    if (aCarsFacingPlayer[Num])
                    {
                        pNewCar->PedsPositionForRoadBlock = 2;

                        int32 PanelId = CDamageManager::GetCarNodeIndexFromDoor(FRONT_LEFT_DOOR);

                        if (pNewCar->m_aCarNodes[PanelId])
                        {
                            pNewCar->OpenDoor(NULL, PanelId, FRONT_LEFT_DOOR, 1.0f, true);
                        }

                        if (pNewCar->NumPedsForRoadBlock >= 2)
                        {
                            PanelId = CDamageManager::GetCarNodeIndexFromDoor(FRONT_RIGHT_DOOR);

                            if (pNewCar->m_aCarNodes[PanelId])
                            {
                                pNewCar->OpenDoor(NULL, PanelId, FRONT_RIGHT_DOOR, 1.0f, true);
                            }
                        }
                    }
                    else
                    {
                        // the side away from the player, behind the car
                        pNewCar->PedsPositionForRoadBlock =
                            DotProduct(pNewCar->GetMatrix().GetRight(), pNewCar->GetPosition() - FindPlayerCoors(-1)) >=
                            0.0f;
                    }

                    if (bStartFire == true)
                    {
                        gFireManager.StartFire(pNewCar, NULL, ROADBLOCK_FIRE_SIZE, true, ROADBLOCK_FIRE_BURN_TIME, 2);

                        if (pNewCar->m_pFire)
                        {
                            pNewCar->m_pFire->m_RemovalDist = ROADBLOCK_FIRE_REMOVAL_DIST;
                        }
                    }
                }
                else
                {
                    delete pNewCar;
                }
            }
        }
    }

    if (!bGangRoadBlock)
    {
        int32 MI = MI_ROADWORKBARRIER1;

        BoundBoxMin = CModelInfo::GetColModel(MI).GetBoundBoxMin();
        BoundBoxMax = CModelInfo::GetColModel(MI).GetBoundBoxMax();

        BarrierLength = BoundBoxMax.x - BoundBoxMin.x + 0.5f;
        NumObjects = Width / BarrierLength;
        NumObjects = MIN(NumObjects, 8);

        Gap = Width - BarrierLength * NumObjects;
        Gap /= NumObjects + 1;

        CObject::DeleteAllTempObjectsInArea(Center, Width * 0.5f);

        for (Num = 0; Num < NumObjects; Num++)
        {
            AlongLine = Gap * (Num + 1) + BarrierLength * (Num + 0.5f);

            OurMat.SetUnity();
            OurMat.SetTranslate(0.0f, 0.0f, 0.0f);
            // Member by member, as the PC 1.0 build has it (#2420): the original's lines 937-939 hold three stores
            // each (the `=` at columns 14, 38 and 62 or 50)
            OurMat.xy = DiffUnit.y;
            OurMat.yy = -DiffUnit.x;
            OurMat.zy = 0.0f;
            OurMat.xx = DiffUnit.x;
            OurMat.yx = DiffUnit.y;
            OurMat.zx = DiffUnit.z;
            OurMat.xz = 0.0f;
            OurMat.yz = 0.0f;
            OurMat.zz = 1.0f;

            // 128.0f, as on PC (#2648): instcombine folds `sitofp(x & 255) - 128.0f` into an integer subtraction and
            // gives the sitofp the `-`'s column (942:65 in the original); an int 128 leaves it at the operand's bracket
            RandomRot = 0.003f * ((((CGeneral::GetRandomNumber()) & 255) - 128.0f));
            OurMat.RotateZ(RandomRot);

            OurMat.SetTranslateOnly(Point1 + AlongLine * DiffUnit + 5.0f * TowardPlayerUnit);

            OurMat.GetTranslate().x += (CGeneral::GetRandomNumber() & 15) * 0.05f;
            OurMat.GetTranslate().y += (CGeneral::GetRandomNumber() & 15) * 0.05f;

            OurMat.GetTranslate().z = CWorld::FindGroundZFor3DCoord(
                OurMat.GetTranslate().x, OurMat.GetTranslate().y, OurMat.GetTranslate().z + 2.0f, &bGroundFound, NULL);

            if (bGroundFound)
            {
                OurMat.GetTranslate().z -= BoundBoxMin.z;

                BoxMinTrans = Multiply3x3(BoundBoxMin, OurMat);
                BoxMinTrans += OurMat.GetTranslate();
                BoxMaxTrans = Multiply3x3(BoundBoxMax, OurMat);
                BoxMaxTrans += OurMat.GetTranslate();

                if (ClearSpaceForRoadBlockObject(BoxMinTrans, BoxMaxTrans) == true)
                {
                    pNewObj = new CObject(MI, true);
                    pNewObj->GetMatrix() = OurMat;
                    pNewObj->SetPosition(OurMat.GetTranslate());

                    CObject::nNoTempObjects++;
                    pNewObj->ObjectCreatedBy = TEMP_OBJECT;
                    pNewObj->m_nEndOfLifeTime = CTimer::GetTimeInMilliseconds() + ROADBLOCK_OBJECT_LIFETIME;

                    CWorld::Add(pNewObj);
                }
            }
        }
    }
}

void CRoadBlocks::RegisterScriptRoadBlock(CVector ArgCoors1, CVector ArgCoors2, bool bGangRoadBlock)
{
    Int32 C = 0;

    while (C < MAXNUMSCRIPTROADBLOCKS && aScriptRoadBlocks[C].bActive)
    {
        C++;
    }

    if (C < MAXNUMSCRIPTROADBLOCKS)
    {
        aScriptRoadBlocks[C].bActive = true;
        aScriptRoadBlocks[C].bSafeToCreate = true;
        aScriptRoadBlocks[C].Coors1 = ArgCoors1;
        aScriptRoadBlocks[C].Coors2 = ArgCoors2;
        aScriptRoadBlocks[C].bGangRoadBlock = bGangRoadBlock;
    }
}

void CRoadBlocks::ClearScriptRoadBlocks()
{
    Int32 C;

    for (C = 0; C < MAXNUMSCRIPTROADBLOCKS; C++)
    {
        aScriptRoadBlocks[C].bActive = false;
    }
}

bool CRoadBlocks::GetRoadBlockNodeInfo(CNodeAddress Node, float &Width, CVector &VecAlongRoadBlock)
{
    CVector VecAlongRoad;
    CPathNode *pNode = ThePaths.FindNodePointer(Node);

    CLinkAddress Link1 = ThePaths.pAdjacentLinks[Node.GetRegion()][pNode->IndexAdjacentNodes];
    CLinkAddress Link2 = ThePaths.pAdjacentLinks[Node.GetRegion()][pNode->IndexAdjacentNodes + 1];

    if (ThePaths.IsRegionLoaded(Link1) && ThePaths.IsRegionLoaded(Link2))
    {
        CCarPathLink *pLink1 = ThePaths.FindLinkPointer(Link1);
        CCarPathLink *pLink2 = ThePaths.FindLinkPointer(Link2);

        Width = MAX(pLink1->LanesTo + pLink1->LanesFro, pLink2->LanesTo + pLink2->LanesFro) * 5.0f + 5.0f;

        VecAlongRoad =
            CVector(pLink2->GetCoorsX() - pLink1->GetCoorsX(), pLink2->GetCoorsY() - pLink1->GetCoorsY(), 0.0f);
        VecAlongRoadBlock = CVector(VecAlongRoad.y, -VecAlongRoad.x, 0.0f);
        VecAlongRoadBlock.Normalise();

        return true;
    }

    return false;
}

bool CRoadBlocks::ClearSpaceForRoadBlockObject(CVector BoxMinTrans, CVector BoxMaxTrans)
{
    Int16 NumObjectsInRange, Obj;
    CEntity *ObjectsInTheWay[2];
    CEntity *pObject;
    bool bCanDelete;

    CWorld::FindObjectsIntersectingCube(BoxMinTrans, BoxMaxTrans, &NumObjectsInRange, 2, ObjectsInTheWay, false, true,
                                        true, true, false);

    if (NumObjectsInRange > 2)
    {
        return false;
    }

    for (Obj = 0; Obj < NumObjectsInRange; Obj++)
    {
        pObject = ObjectsInTheWay[Obj];
        bCanDelete = false;

        if (pObject->GetIsTypeVehicle() && ((CVehicle *)pObject)->CanBeDeleted())
        {
            if (!((CVehicle *)pObject)->m_nVehicleFlags.bCreateRoadBlockPeds)
            {
                bCanDelete = true;
            }
            else
            {
                continue;
            }
        }
        else if (pObject->GetIsTypePed() && ((CPed *)pObject)->CanBeDeleted())
        {
            bCanDelete = true;
        }
        else if (pObject->GetIsTypeObject() && ((CObject *)pObject)->ObjectCreatedBy != RANDOM_OBJECT &&
                 ((CObject *)pObject)->CanBeDeleted())
        {
            bCanDelete = true;
        }

        if (!bCanDelete)
        {
            return false;
        }

        CWorld::Remove(pObject);
        delete pObject;
    }

    return true;
}
