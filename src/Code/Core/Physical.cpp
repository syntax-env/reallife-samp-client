// CPhysical: the physics base of vehicles, peds and objects (move/turn speeds, collision response, friction,
// attaching to another entity). Every function matches on both builds.
// Shapes found from the binary that a reviewer may want to know about:
// - ProcessCollisionSectorList's entity test reads the flag first, `pEntity->GetUsesCollision() && pEntity != this
//   && ...` (4264:35 is the `&&` after a 26-character first term). Loaded before the pointer test, the flag folds
//   with it into one `or` branch with no pointer heuristic; `pEntity != this` first gives the 37.5% heuristic to the
//   skip, and the whole function's allocation moved (128 bytes over). The switch's cases are in descending order
//   (any order with case 1 before case 0 matches: the IR order of the hoisted list addresses sets their spill slots).
// - The constructor follows the line table's order (SetUsesCollision at 135, m_fPrevDistFromCam at 142, the
//   quaternion at 196 after the last flag write); the quaternion is zeroed by one statement at column 2 (a call or
//   a macro, not member assignments, whose rows sit at the `=`): memset here. `loop` is declared at the top (96).
// - AddToMovingList needs allocation/assignment before linking the node; DettachAutoAttachedEntity clears
//   no-collision, parent, quaternion, offset in that source-line order.
#include "Physical.h"
#include "EntryInfoList.h"
#include "EntryInfoNode.h"
#include "PtrList.h"
#include "Sector.h"
#include "World.h"
#include "../Maths/Maths.h"
#include "../Maths/Rect.h"
#include "../Maths/matrix.h"
#include "../Collision/ColPoint.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/PC/ScriptAudioEvents.h"
#include "../Objects/Object.h"
#include "../Objects/ObjectData.h"
#include "../Collision/Collision.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PlayerPed.h"
#include "../Task/TaskJumpFall.h"
#include "../Renderer/zonecull.h"
#include "TimeCycle.h"
#include "player.h"
#include "Game.h"
#include "../Vehicles/Vehicle.h"
#include "../Vehicles/Automobile.h"
#include "../Vehicles/Bike.h"
#include "../Renderer/HierarchyIds.h"
#include "ModelIndices.h"
#include "SurfaceTable.h"
#include "Timer.h"
#include "../Renderer/RealTimeShadow.h"
#include "../Effects/fx.h"
#include "../Control/carctrl.h"
#include "General.h"
#include "Stats.h"
#include "../Renderer/glass.h"
#include "../Control/pickups.h"
#include "../Control/cheat.h"
#include "ModelIds.h"

// names ours, not the original's (unconfirmed):
#define NO_CROSS_TIME 1000.0f  // ApplySpeed's time to an x or y limit it doesn't cross
#define UPROOT_LIMIT_UNBREAKABLE 9999.0f  // an object's m_fUprootLimit at or above this never breaks off
#define PROPERTY_DESTROYED_VALUE 30  // PROPERTY_DESTROYED grows by this plus up to as much again
#define OBJECT_DAMAGE_MIN_IMPULSE 20.0f  // a collision softer than this does an object no damage
#define MAX_SUSPENSION_TIME_STEP 3.0f  // the suspension's forces use at most this time step

static TweakFloat POOL_BALL_TABLE_ADHESIVE_LIMIT = 0.001f;
static TweakFloat POOL_BALL_CUSHION_ADHESIVE_LIMIT = 10.0f;
static TweakFloat POOL_BALL_POCKET_WIDTH = 0.06f;
static TweakFloat POOL_BALL_VERTICAL_SPIN_RES = 0.98f;
static TweakFloat POOL_BALL_MAX_POT_SPEED = 0.03f;

CPhysical::CPhysical()
{
    UInt32 loop;

    AllocateStaticMatrix();

    m_pMat->SetUnity();

    m_fMass = 1.0f;
    m_fTurnMass = 1.0f;
    m_fMassMultiplier = 1.0f;
    m_fAirResistance = 0.1f;

    m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
    m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);
    m_vecMoveFriction = CVector(0.0f, 0.0f, 0.0f);
    m_vecTurnFriction = CVector(0.0f, 0.0f, 0.0f);
    m_vecAverageMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
    m_vecAverageTurnSpeed = CVector(0.0f, 0.0f, 0.0f);

    m_pMovingListNode = NULL;
    m_nNoOfStaticFrames = 0;
    m_nNoOfCollisionRecords = 0;
    m_LastMaterialToHaveBeenStandingOn = 0;

    for (loop = 0; loop < MAX_COLLISION_RECORDS; loop++)
    {
        m_aCollisionRecordPtrs[loop] = NULL;
    }

    // Something here (the original's lines 126-129, empty in the line table) left no code but ended MemCpyOpt's run
    // of zero stores, which arm64 needs: the damage fields' memset then starts after the vectors' memset call and their
    // address isn't kept across it. Any flag write (merged into the flag word's final store) or a non-zero store
    // overwritten later fits (about 35 candidates give the same code on both builds), and the PC executable drops such
    // a store. This setter, which the DWARF has, stands in for it; the flag is also cleared in its declared slot below.
    // Maintainer's choice, unconfirmed (#2009).
    SetUsesCollisionRecords(false);

    m_fDamageImpulseMagnitude = 0.0f;
    m_pDamageEntity = NULL;
    m_vecDamageNormal = CVector(0.0f, 0.0f, 0.0f);
    m_vecDamagePos = CVector(0.0f, 0.0f, 0.0f);
    m_nDamagedPieceType = 0;

    SetUsesCollision(true);

    m_fPrevDistFromCam = 100.0f;

    m_vecCOM = CVector(0.0f, 0.0f, 0.0f);
    m_nPhysicalFlags.bExtraHeavy = false;
    m_nPhysicalFlags.bDoGravity = true;
    m_nPhysicalFlags.bInfiniteMass = false;
    m_nPhysicalFlags.bInfiniteMassFixed = false;
    m_nPhysicalFlags.bPedPhysics = false;
    m_nPhysicalFlags.bDoorPhysics = false;
    m_nPhysicalFlags.bHangingPhysics = false;
    m_nPhysicalFlags.bPoolBallPhysics = false;
    m_nPhysicalFlags.bIsInWater = false;
    m_nPhysicalFlags.bCollidedThisFrame = false;
    m_nPhysicalFlags.bUnFreezable = false;
    m_nPhysicalFlags.bTrainForceCol = false;
    m_nPhysicalFlags.bSkipLineCol = false;
    m_nPhysicalFlags.bCoorsFrozenByScript = false;
    m_nPhysicalFlags.bDontLoadCollision = false;
    m_nPhysicalFlags.bHalfSpeedCollision = false;
    m_fTrueDistanceTravelled = 0.0f;
    m_nPhysicalFlags.bForceHitReturnFalse = false;
    m_nPhysicalFlags.bNotDamagedByBullets = false;
    m_nPhysicalFlags.bNotDamagedByFlames = false;
    m_nPhysicalFlags.bNotDamagedByCollisions = false;
    m_nPhysicalFlags.bNotDamagedByMelee = false;
    m_nPhysicalFlags.bOnlyDamagedByPlayer = false;
    m_nPhysicalFlags.bIgnoresExplosions = false;
    m_nPhysicalFlags.bFlyer = false;
    m_nPhysicalFlags.bNeverGoStatic = false;
    m_nPhysicalFlags.bUsingSpecialColModel = false;
    m_nPhysicalFlags.bForceFullWaterCheck = false;
    m_nPhysicalFlags.bUsesCollisionRecords = false;
    m_nPhysicalFlags.bRenderScorched = false;
    m_nPhysicalFlags.bDoorHitEndStop = false;
    m_nPhysicalFlags.bCarriedByRope = false;
    m_pAttachToEntity = NULL;
    m_pNOCollisionVehicle = NULL;
    m_nPhysicalFlags.bDontProcessCollisionOurSelves = false;

    memset(&m_AttachQuat, 0, sizeof(m_AttachQuat));

    m_lightingFromCollision = 1.0f;
    m_lightingFromPointLights = 0.0f;
    m_pRealTimeShadow = NULL;
}

CPhysical::~CPhysical()
{
#ifdef SAMP_BUILD
    // Ensure a destroyed CPhysical never remains in CWorld::ms_listMovingEntityPtrs
    // (otherwise CWorld::Process calls ProcessControl() on a destroyed CPlaceable vtable).
    RemoveFromMovingList();
#endif
    if (m_pRealTimeShadow)
        g_realTimeShadowMan.ReturnRealTimeShadow(m_pRealTimeShadow);
}

CRect CPhysical::GetBoundRect() const
{
    CVector vecCentre = GetBoundCentre();
    float fRadius = GetBoundRadius();

    CRect rect;
    rect.left = vecCentre.x - fRadius;
    rect.bottom = vecCentre.y - fRadius;
    rect.right = vecCentre.x + fRadius;
    rect.top = vecCentre.y + fRadius;
    return rect;
}

void CPhysical::Add()
{
    if (m_nFlags.bIsBIGBuilding)
    {
        CEntity::Add();
        return;
    }

    CRect rect = GetBoundRect();

    int32 nLeft = CMaths::Floor(rect.left / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
    int32 nBottom = CMaths::Floor(rect.bottom / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
    int32 nRight = CMaths::Floor(rect.right / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
    int32 nTop = CMaths::Floor(rect.top / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);

    if (nLeft < -WORLD_NUM_SECTORS_X || nLeft > WORLD_NUM_SECTORS_X || nBottom < -WORLD_NUM_SECTORS_X ||
        nBottom > WORLD_NUM_SECTORS_X || nRight < -WORLD_NUM_SECTORS_X || nRight > WORLD_NUM_SECTORS_X ||
        nTop < -WORLD_NUM_SECTORS_X || nTop > WORLD_NUM_SECTORS_X)
        return;

    for (int32 y = nBottom; y <= nTop; y++)
    {
        for (int32 x = nLeft; x <= nRight; x++)
        {
            CRepeatSector &rsector = CWorld::GetRepeatSector(x, y);

            CPtrListDoubleLink *pList;
            switch (m_info.nType)
            {
            case ENTITY_TYPE_VEHICLE:
                pList = &rsector.GetOverlapVehiclePtrList();
                break;
            case ENTITY_TYPE_PED:
                pList = &rsector.GetOverlapPedPtrList();
                break;
            case ENTITY_TYPE_OBJECT:
                pList = &rsector.GetOverlapObjectPtrList();
                break;
            default:
                pList = NULL;
                break;
            }

            CEntryInfoNode *pInfoNode = new CEntryInfoNode(&rsector, pList, pList->Add(this));
            pInfoNode->Add(m_listEntryInfo);
        }
    }
}

void CPhysical::Remove()
{
    if (m_nFlags.bIsBIGBuilding)
    {
        CEntity::Remove();
        return;
    }

    CEntryInfoNode *pInfoNode = m_listEntryInfo.GetHeadPtr();
    while (pInfoNode)
    {
        CPtrListDoubleLink *pList = pInfoNode->GetListPtr();
        CPtrNodeDoubleLink *pNode = pInfoNode->GetNodePtr();
        pNode->Remove(*pList);
        delete pNode;

        CEntryInfoNode *pOldInfoNode = pInfoNode;
        pInfoNode = pInfoNode->GetNextPtr();
        pOldInfoNode->Remove(m_listEntryInfo);
        delete pOldInfoNode;
    }
}

void CPhysical::RemoveAndAdd()
{
    if (m_nFlags.bIsBIGBuilding)
    {
        CEntity::Remove();
        CEntity::Add();
        return;
    }

    CEntryInfoNode *pOldInfoNode = m_listEntryInfo.GetHeadPtr();
    CEntryInfoNode *pInfoNode;
    CPtrListDoubleLink *pList, *pOldList;
    CPtrNodeDoubleLink *pNode;

    CRect rect = GetBoundRect();

    int32 nLeft = CMaths::Floor(rect.left / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
    int32 nBottom = CMaths::Floor(rect.bottom / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
    int32 nRight = CMaths::Floor(rect.right / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
    int32 nTop = CMaths::Floor(rect.top / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);

    for (int32 y = nBottom; y <= nTop; y++)
    {
        for (int32 x = nLeft; x <= nRight; x++)
        {
            CRepeatSector &rsector = CWorld::GetRepeatSector(x, y);

            switch (m_info.nType)
            {
            case ENTITY_TYPE_VEHICLE:
                pList = &rsector.GetOverlapVehiclePtrList();
                break;
            case ENTITY_TYPE_PED:
                pList = &rsector.GetOverlapPedPtrList();
                break;
            case ENTITY_TYPE_OBJECT:
                pList = &rsector.GetOverlapObjectPtrList();
                break;
            default:
                pList = NULL;
                break;
            }

            if (pOldInfoNode)
            {
                pNode = pOldInfoNode->GetNodePtr();
                pOldList = pOldInfoNode->GetListPtr();
                pNode->Remove(*pOldList);
                pNode->Add(*pList);
                pOldInfoNode->SetSectorPtr(&rsector);
                pOldInfoNode->SetListPtr(pList);
                pOldInfoNode = pOldInfoNode->GetNextPtr();
            }
            else if (pList)
            {
                pNode = new CPtrNodeDoubleLink(this);
                pNode->Add(*pList);
                pInfoNode = new CEntryInfoNode(&rsector, pList, pNode);
                pInfoNode->Add(m_listEntryInfo);
            }
        }
    }

    pInfoNode = pOldInfoNode;
    while (pInfoNode)
    {
        CPtrListDoubleLink *pList = pInfoNode->GetListPtr();
        CPtrNodeDoubleLink *pNode = pInfoNode->GetNodePtr();
        pNode->Remove(*pList);
        delete pNode;

        CEntryInfoNode *pOldInfoNode = pInfoNode;
        pInfoNode = pInfoNode->GetNextPtr();
        pOldInfoNode->Remove(m_listEntryInfo);
        delete pOldInfoNode;
    }
}

void CPhysical::AddToMovingList()
{
    if (!m_pMovingListNode && !m_nFlags.bIsStaticWaitingForCollision)
    {
        m_pMovingListNode = new CPtrNodeDoubleLink(this);
        m_pMovingListNode->Add(CWorld::ms_listMovingEntityPtrs);
    }
}

void CPhysical::RemoveFromMovingList()
{
    if (m_pMovingListNode)
    {
        m_pMovingListNode->Remove(CWorld::ms_listMovingEntityPtrs);
        delete m_pMovingListNode;
        m_pMovingListNode = NULL;
    }
}

void CPhysical::SetDamagedPieceRecord(float fImpulseMagnitude, CEntity *pEntity, CColPoint &colPoint,
                                      float fReverseNormal)
{
    if (m_fDamageImpulseMagnitude < fImpulseMagnitude)
    {
        m_nDamagedPieceType = colPoint.m_dataA.m_nPieceType;
        m_fDamageImpulseMagnitude = fImpulseMagnitude;
        TIDYREF(m_pDamageEntity, &m_pDamageEntity);
        m_pDamageEntity = pEntity;
        REGREF(pEntity, &m_pDamageEntity);
        m_vecDamagePos = colPoint.m_vecPosition;
        m_vecDamageNormal = fReverseNormal * colPoint.GetNormal();

        if (GetIsTypeObject() && colPoint.GetSurfaceTypeB() == SURFACE_TYPE_CAR_MOVINGCOMPONENT)
            ((CObject *)this)->m_nObjectFlags.bLandedOnMovingCol = true;
        else if (pEntity->GetIsTypeObject() && colPoint.GetSurfaceTypeA() == SURFACE_TYPE_CAR_MOVINGCOMPONENT)
            ((CObject *)pEntity)->m_nObjectFlags.bLandedOnMovingCol = true;
    }

    // Pool balls reuse LastDamagedWeaponType to tell the pool script what they touched first since it last reset it
    // to -1 (through the object-damaged-by-weapon command): the cue ball (DROWNING) or a cushion (FALL, in
    // ApplySpeed); anything touched after that leaves RUNOVERBYCAR.
    if (m_nPhysicalFlags.bPoolBallPhysics && pEntity->GetModelIndex() == MI_POOL_CUE_BALL && GetIsTypeObject())
        ((CObject *)this)->LastDamagedWeaponType =
            ((CObject *)this)->LastDamagedWeaponType == -1 ? WEAPONTYPE_DROWNING : WEAPONTYPE_RUNOVERBYCAR;
}

void CPhysical::ApplyMoveForce(CVector vecForce)
{
    if (m_nPhysicalFlags.bDoorPhysics || m_nPhysicalFlags.bHangingPhysics)
        return;

    if (m_nPhysicalFlags.bPoolBallPhysics)
        vecForce.z = 0.0f;

    vecForce /= m_fMass;
    m_vecMoveSpeed += vecForce;
}

void CPhysical::ApplyTurnForce(CVector vecForce, CVector vecOffset)
{
    if (m_nPhysicalFlags.bPedPhysics)
        return;

    CVector vecCOM;
    float fTurnMass;
    if (m_nPhysicalFlags.bHangingPhysics)
        vecCOM = CVector(0.0f, 0.0f, 0.0f);
    else
        vecCOM = Multiply3x3(GetMatrix(), m_vecCOM);

    if (m_nPhysicalFlags.bDoorPhysics)
    {
        vecForce.z = 0.0f;
        vecOffset.z = 0.0f;
    }

    vecForce = CrossProduct(vecOffset - vecCOM, vecForce) / m_fTurnMass;
    m_vecTurnSpeed += vecForce;
}

void CPhysical::ApplyForce(CVector vecForce, CVector vecOffset, bool bValidTorque)
{
    CVector vecTempForce = vecForce;

    if (!m_nPhysicalFlags.bDoorPhysics && !m_nPhysicalFlags.bHangingPhysics)
    {
        if (m_nPhysicalFlags.bPoolBallPhysics)
            vecTempForce.z = 0.0f;
        vecTempForce /= m_fMass;
        m_vecMoveSpeed += vecTempForce;
    }

    if (!m_nPhysicalFlags.bPedPhysics && bValidTorque)
    {
        CVector vecCOM;
        float fTurnMass = m_fTurnMass;
        if (m_nPhysicalFlags.bHangingPhysics)
        {
            fTurnMass += m_fMass * 0.5f * m_vecCOM.z * m_vecCOM.z;
            vecCOM.x = vecCOM.y = vecCOM.z = 0.0f;
        }
        else
            vecCOM = Multiply3x3(GetMatrix(), m_vecCOM);

        if (m_nPhysicalFlags.bDoorPhysics)
        {
            vecForce.z = 0.0f;
            vecOffset.z = 0.0f;
        }

        vecForce = CrossProduct(vecOffset - vecCOM, vecForce) / fTurnMass;
        m_vecTurnSpeed += vecForce;
    }
}

CVector CPhysical::GetSpeed(CVector vecOffset)
{
    CVector vecCOM;
    if (m_nPhysicalFlags.bHangingPhysics)
        vecCOM = CVector(0.0f, 0.0f, 0.0f);
    else
        vecCOM = Multiply3x3(GetMatrix(), m_vecCOM);

    return CrossProduct(m_vecTurnSpeed + m_vecTurnFriction, vecOffset - vecCOM) + m_vecMoveSpeed + m_vecMoveFriction;
}

void CPhysical::ApplyMoveSpeed()
{
    if (m_nPhysicalFlags.bDoorPhysics || m_nPhysicalFlags.bCoorsFrozenByScript)
    {
        m_vecMoveSpeed.x = m_vecMoveSpeed.y = m_vecMoveSpeed.z = 0.0f;
    }
    else
    {
        GetMatrix().tx += m_vecMoveSpeed.x * CTimer::GetTimeStep();
        GetMatrix().ty += m_vecMoveSpeed.y * CTimer::GetTimeStep();
        GetMatrix().tz += m_vecMoveSpeed.z * CTimer::GetTimeStep();
    }
}

void CPhysical::ApplyTurnSpeed()
{
    if (m_nPhysicalFlags.bCoorsFrozenByScript)
    {
        m_vecTurnSpeed.x = m_vecTurnSpeed.y = m_vecTurnSpeed.z = 0.0f;
    }
    else
    {
        CVector vecTurnSpeed = m_vecTurnSpeed * CTimer::GetTimeStep();

        CVector vec = CrossProduct(vecTurnSpeed, GetMatrix().GetRight());
        GetMatrix().xx += vec.x;
        GetMatrix().yx += vec.y;
        GetMatrix().zx += vec.z;

        vec = CrossProduct(vecTurnSpeed, GetMatrix().GetForward());
        GetMatrix().xy += vec.x;
        GetMatrix().yy += vec.y;
        GetMatrix().zy += vec.z;

        vec = CrossProduct(vecTurnSpeed, GetMatrix().GetUp());
        GetMatrix().xz += vec.x;
        GetMatrix().yz += vec.y;
        GetMatrix().zz += vec.z;

        if (!m_nPhysicalFlags.bDoorPhysics && !m_nPhysicalFlags.bHangingPhysics)
        {
            vec = CrossProduct(vecTurnSpeed, Multiply3x3(GetMatrix(), -m_vecCOM));
            GetMatrix().tx += vec.x;
            GetMatrix().ty += vec.y;
            GetMatrix().tz += vec.z;
        }
    }
}

void CPhysical::ApplySpeed()
{
    float fTimeStep = CTimer::GetTimeStep();

    if (m_nPhysicalFlags.bPoolBallPhysics)
    {
        if (m_nPhysicalFlags.bDoGravity)
        {
            if (GetMatrix().tz + m_vecMoveSpeed.z * CTimer::GetTimeStep() < CWorld::SnookerTableMin.z)
            {
                GetMatrix().tz = CWorld::SnookerTableMin.z;
                m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
                m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);
            }
        }
        else
        {
            float fCrossTimeX = NO_CROSS_TIME;
            float fCrossTimeY = NO_CROSS_TIME;

            if (GetMatrix().tx + m_vecMoveSpeed.x * CTimer::GetTimeStep() > CWorld::SnookerTableMax.x &&
                m_vecMoveSpeed.x > 0.0f)
                fCrossTimeX = (CWorld::SnookerTableMax.x - GetMatrix().tx) / m_vecMoveSpeed.x;
            else if (GetMatrix().tx + m_vecMoveSpeed.x * CTimer::GetTimeStep() < CWorld::SnookerTableMin.x &&
                     m_vecMoveSpeed.x < 0.0f)
                fCrossTimeX = (CWorld::SnookerTableMin.x - GetMatrix().tx) / m_vecMoveSpeed.x;

            if (GetMatrix().ty + m_vecMoveSpeed.y * CTimer::GetTimeStep() > CWorld::SnookerTableMax.y &&
                m_vecMoveSpeed.y > 0.0f)
                fCrossTimeY = (CWorld::SnookerTableMax.y - GetMatrix().ty) / m_vecMoveSpeed.y;
            else if (GetMatrix().ty + m_vecMoveSpeed.y * CTimer::GetTimeStep() < CWorld::SnookerTableMin.y &&
                     m_vecMoveSpeed.y < 0.0f)
                fCrossTimeY = (CWorld::SnookerTableMin.y - GetMatrix().ty) / m_vecMoveSpeed.y;

            bool bXLongEdge = true;
            if (CWorld::SnookerTableMax.y - CWorld::SnookerTableMin.y >
                CWorld::SnookerTableMax.x - CWorld::SnookerTableMin.x)
                bXLongEdge = false;

            float fHitSpeed = 0.0f;
            CVector vecHitNormal;

            if (fCrossTimeX < NO_CROSS_TIME && fCrossTimeX < fCrossTimeY)
            {
                fHitSpeed = CMaths::Abs(m_vecMoveSpeed.x);
                if (m_vecMoveSpeed.x > 0.0f)
                    vecHitNormal = CVector(-1.0f, 0.0f, 0.0f);
                else
                    vecHitNormal = CVector(1.0f, 0.0f, 0.0f);

                CTimer::SetTimeStep(fCrossTimeX);
                ApplyMoveSpeed();
                ApplyTurnSpeed();

                if (GetMatrix().ty > CWorld::SnookerTableMax.y - POOL_BALL_POCKET_WIDTH ||
                    GetMatrix().ty < CWorld::SnookerTableMin.y + POOL_BALL_POCKET_WIDTH ||
                    (!bXLongEdge &&
                     GetMatrix().ty >
                         0.5f * (CWorld::SnookerTableMax.y + CWorld::SnookerTableMin.y) - POOL_BALL_POCKET_WIDTH &&
                     GetMatrix().ty <
                         0.5f * (CWorld::SnookerTableMax.y + CWorld::SnookerTableMin.y) + POOL_BALL_POCKET_WIDTH))
                {
                    m_nPhysicalFlags.bDoGravity = true;
                    if (m_vecMoveSpeed.x * fTimeStep > POOL_BALL_MAX_POT_SPEED)
                        m_vecMoveSpeed.x = POOL_BALL_MAX_POT_SPEED / fTimeStep;
                    else if (m_vecMoveSpeed.x * fTimeStep < -POOL_BALL_MAX_POT_SPEED)
                        m_vecMoveSpeed.x = -POOL_BALL_MAX_POT_SPEED / fTimeStep;
                }
                else
                    m_vecMoveSpeed.x = -m_vecMoveSpeed.x;

                CTimer::SetTimeStep(fTimeStep - fCrossTimeX);
            }
            else if (fCrossTimeY < NO_CROSS_TIME)
            {
                fHitSpeed = CMaths::Abs(m_vecMoveSpeed.y);
                if (m_vecMoveSpeed.y > 0.0f)
                    vecHitNormal = CVector(0.0f, -1.0f, 0.0f);
                else
                    vecHitNormal = CVector(0.0f, 1.0f, 0.0f);

                CTimer::SetTimeStep(fCrossTimeY);
                ApplyMoveSpeed();
                ApplyTurnSpeed();

                if (GetMatrix().tx > CWorld::SnookerTableMax.x - POOL_BALL_POCKET_WIDTH ||
                    GetMatrix().tx < CWorld::SnookerTableMin.x + POOL_BALL_POCKET_WIDTH ||
                    (bXLongEdge &&
                     GetMatrix().tx >
                         0.5f * (CWorld::SnookerTableMax.x + CWorld::SnookerTableMin.x) - POOL_BALL_POCKET_WIDTH &&
                     GetMatrix().tx <
                         0.5f * (CWorld::SnookerTableMax.x + CWorld::SnookerTableMin.x) + POOL_BALL_POCKET_WIDTH))
                {
                    m_nPhysicalFlags.bDoGravity = true;
                    if (m_vecMoveSpeed.y * fTimeStep > POOL_BALL_MAX_POT_SPEED)
                        m_vecMoveSpeed.y = POOL_BALL_MAX_POT_SPEED / fTimeStep;
                    else if (m_vecMoveSpeed.y * fTimeStep < -POOL_BALL_MAX_POT_SPEED)
                        m_vecMoveSpeed.y = -POOL_BALL_MAX_POT_SPEED / fTimeStep;
                }
                else
                    m_vecMoveSpeed.y = -m_vecMoveSpeed.y;

                CTimer::SetTimeStep(fTimeStep - fCrossTimeY);
            }

            if (fHitSpeed > 0.0f)
            {
                CColPoint colPoint;
                colPoint.SetPosition(GetPosition() - GetBoundRadius() * vecHitNormal);
                colPoint.SetNormal(vecHitNormal);
                ApplyFriction(POOL_BALL_CUSHION_ADHESIVE_LIMIT * fHitSpeed, colPoint);

                if (GetIsTypeObject())
                {
                    // the cushion as the ball's first touch for the pool script (see SetDamagedPieceRecord)
                    AudioEngine.ReportMissionAudioEvent(SOUND_POOL_HIT_CUSHION, (CObject *)this);
                    ((CObject *)this)->LastDamagedWeaponType =
                        ((CObject *)this)->LastDamagedWeaponType == -1 ? WEAPONTYPE_FALL : WEAPONTYPE_RUNOVERBYCAR;
                }
            }
        }
    }
    else if (m_nPhysicalFlags.bDoorPhysics && GetIsTypeObject() && ((CObject *)this)->m_fOriginalAngle > -1000.0f)
    {
        static float DOOR_LIMIT_ANGLE = 1.88495576f;
        static float DOOR_LIMIT_BOUNCE_MULT = -0.2f;

        float fOriginalHeading = ((CObject *)this)->m_fOriginalAngle;
        float fAfterHeading;
        float fCurrentHeading = GetHeading();

        if (fCurrentHeading > fOriginalHeading + PI)
            fCurrentHeading -= (2.0f * PI);
        else if (fCurrentHeading < fOriginalHeading - PI)
            fCurrentHeading += (2.0f * PI);

        float fCrossTimeZ = -1000.0f;
        if (m_vecTurnSpeed.z > 0.0f &&
            fCurrentHeading + m_vecTurnSpeed.z * CTimer::GetTimeStep() > fOriginalHeading + DOOR_LIMIT_ANGLE)
            fCrossTimeZ = (fOriginalHeading + DOOR_LIMIT_ANGLE - fCurrentHeading) / m_vecTurnSpeed.z;
        else if (m_vecTurnSpeed.z < 0.0f &&
                 fCurrentHeading + m_vecTurnSpeed.z * CTimer::GetTimeStep() < fOriginalHeading - DOOR_LIMIT_ANGLE)
            fCrossTimeZ = (fOriginalHeading - DOOR_LIMIT_ANGLE - fCurrentHeading) / m_vecTurnSpeed.z;

        if (fCrossTimeZ >= -fTimeStep)
        {
            CTimer::SetTimeStep(fCrossTimeZ);
            ApplyTurnSpeed();
            m_vecTurnSpeed.z *= DOOR_LIMIT_BOUNCE_MULT;
            CTimer::SetTimeStep(fTimeStep - fCrossTimeZ);
            m_nPhysicalFlags.bDoorHitEndStop = true;
        }

        ApplyMoveSpeed();
        ApplyTurnSpeed();
        CTimer::SetTimeStep(fTimeStep);

        if (((CObject *)this)->m_nObjectFlags.bWasDoorLocked)
        {
            fAfterHeading = GetHeading();

            if (fOriginalHeading > fAfterHeading + PI)
                fAfterHeading += (2.0f * PI);
            else if (fOriginalHeading < fAfterHeading - PI)
                fAfterHeading -= (2.0f * PI);

            fCurrentHeading -= fOriginalHeading;
            fAfterHeading -= fOriginalHeading;

            if (CMaths::Abs(fCurrentHeading) < 0.001f)
                fCurrentHeading = 0.0f;
            if (CMaths::Abs(fAfterHeading) < 0.001f)
                fAfterHeading = 0.0f;

            if (fCurrentHeading * fAfterHeading < 0.0f)
                m_vecTurnSpeed.z = 0.0f;
        }
        return;
    }

    ApplyMoveSpeed();
    ApplyTurnSpeed();

    CTimer::SetTimeStep(fTimeStep);
}

void CPhysical::UnsetIsInSafePosition()
{
    m_vecMoveSpeed *= -1.0f;
    m_vecTurnSpeed *= -1.0f;
    ApplySpeed();
    m_vecMoveSpeed *= -1.0f;
    m_vecTurnSpeed *= -1.0f;
    SetIsInSafePosition(false);
}

void CPhysical::ApplyGravity()
{
    if (m_nPhysicalFlags.bDoGravity && !m_nPhysicalFlags.bDoorPhysics)
    {
        if (m_nPhysicalFlags.bHangingPhysics)
        {
            CVector vecGrav(0.0f, 0.0f, CTimer::GetTimeStep() * -GRAVITY * m_fMass);
            CVector vecPos = Multiply3x3(GetMatrix(), m_vecCOM);
            ApplyForce(vecGrav, vecPos, true);
        }
        else if (GetUsesCollision())
            m_vecMoveSpeed.z -= CTimer::GetTimeStep() * GRAVITY;
    }
}

void CPhysical::ApplyFriction()
{
    if (m_nPhysicalFlags.bPoolBallPhysics)
    {
        CColPoint colPoint;
        colPoint.SetPosition(GetPosition() - GetBoundRadius() * CVector(0.0f, 0.0f, 1.0f));
        colPoint.SetNormal(0.0f, 0.0f, 1.0f);
        ApplyFriction(CTimer::GetTimeStep() * POOL_BALL_TABLE_ADHESIVE_LIMIT, colPoint);
        m_vecTurnSpeed.z *= CMaths::Pow(POOL_BALL_VERTICAL_SPIN_RES, CTimer::GetTimeStep());
    }

    m_vecMoveSpeed += m_vecMoveFriction;
    m_vecTurnSpeed += m_vecTurnFriction;
    m_vecMoveFriction = CVector(0.0f, 0.0f, 0.0f);
    m_vecTurnFriction = CVector(0.0f, 0.0f, 0.0f);

    static float TEST_BIKE_FRICTION_SPEED_LIMIT = 0.05f;
    static float TEST_BIKE_FRICTION_TURN_LIMIT = 0.01f;
    static float TEST_BIKE_FRICTION_SPEED_MULT = 0.5f;
    if (GetIsTypeVehicle() && ((CVehicle *)this)->GetBaseVehicleType() == VEHICLE_TYPE_BIKE &&
        m_info.nStatus == STATUS_ABANDONED && !m_nPhysicalFlags.bCarriedByRope &&
        CMaths::Abs(GetMatrix().zz) < 0.707f &&
        m_vecMoveSpeed.MagnitudeSqr() < TEST_BIKE_FRICTION_SPEED_LIMIT * TEST_BIKE_FRICTION_SPEED_LIMIT &&
        m_vecTurnSpeed.MagnitudeSqr() < TEST_BIKE_FRICTION_TURN_LIMIT * TEST_BIKE_FRICTION_TURN_LIMIT)
    {
        m_vecMoveSpeed *= CMaths::Pow(TEST_BIKE_FRICTION_SPEED_MULT, CTimer::GetTimeStep());
    }
}

void CPhysical::ApplyAirResistance()
{
    if (m_fAirResistance > 0.1f && !GetIsTypeVehicle())
    {
        float fPow = CMaths::Pow(m_fAirResistance, CTimer::GetTimeStep());
        m_vecMoveSpeed *= fPow;
        m_vecTurnSpeed *= fPow;
    }
    else
    {
        float dragDv = m_fAirResistance * m_vecMoveSpeed.Magnitude();
        if (CCullZones::DoExtraAirResistanceForPlayer() && GetIsTypeVehicle() &&
            (((CVehicle *)this)->GetVehicleType() == VEHICLE_TYPE_BIKE ||
             ((CVehicle *)this)->GetVehicleType() == VEHICLE_TYPE_CAR))
            dragDv *= CVehicle::m_fAirResistanceMult;

        m_vecMoveSpeed *= CMaths::Pow(1.0f - dragDv, CTimer::GetTimeStep());
        m_vecTurnSpeed *= 0.99f;
    }
}

void CPhysical::ApplyFrictionMoveForce(CVector vecForce)
{
    if (m_nPhysicalFlags.bDoorPhysics || m_nPhysicalFlags.bHangingPhysics)
        return;

    if (m_nPhysicalFlags.bPoolBallPhysics)
        vecForce.z = 0.0f;

    vecForce /= m_fMass;
    m_vecMoveFriction += vecForce;
}

void CPhysical::ApplyFrictionTurnForce(CVector vecForce, CVector vecOffset)
{
    if (m_nPhysicalFlags.bPedPhysics)
        return;

    CVector vecCOM;
    float fTurnMass = m_fTurnMass;
    if (m_nPhysicalFlags.bHangingPhysics)
    {
        fTurnMass += m_fMass * 0.5f * m_vecCOM.z * m_vecCOM.z;
        vecCOM.x = 0.0f;
        vecCOM.y = 0.0f;
        vecCOM.z = 0.0f;
    }
    else
        vecCOM = Multiply3x3(GetMatrix(), m_vecCOM);

    if (m_nPhysicalFlags.bDoorPhysics)
    {
        vecForce.z = 0.0f;
        vecOffset.z = 0.0f;
    }

    vecForce = CrossProduct(vecOffset - vecCOM, vecForce) / fTurnMass;
    m_vecTurnFriction += vecForce;
}

void CPhysical::ApplyFrictionForce(CVector vecForce, CVector vecOffset)
{
    CVector vecTempForce = vecForce;

    if (!m_nPhysicalFlags.bDoorPhysics && !m_nPhysicalFlags.bHangingPhysics)
    {
        if (m_nPhysicalFlags.bPoolBallPhysics)
            vecTempForce.z = 0.0f;
        vecTempForce /= m_fMass;
        m_vecMoveFriction += vecTempForce;
    }

    if (!m_nPhysicalFlags.bPedPhysics)
    {
        CVector vecCOM;
        float fTurnMass = m_fTurnMass;
        if (m_nPhysicalFlags.bHangingPhysics)
        {
            fTurnMass += m_fMass * 0.5f * m_vecCOM.z * m_vecCOM.z;
            vecCOM.x = vecCOM.y = vecCOM.z = 0.0f;
        }
        else
            vecCOM = Multiply3x3(GetMatrix(), m_vecCOM);

        if (m_nPhysicalFlags.bDoorPhysics)
        {
            vecForce.z = 0.0f;
            vecOffset.z = 0.0f;
        }

        vecForce = CrossProduct(vecOffset - vecCOM, vecForce) / fTurnMass;
        m_vecTurnFriction += vecForce;
    }
}

void CPhysical::ProcessControl()
{
    if (!GetIsTypePed())
        m_nPhysicalFlags.bIsInWater = false;
    SetHasContacted(false);
    m_nFlags.bIsInSafePosition = false;
    m_nFlags.bWasPostponed = false;
    SetHasHitWall(false);

    if (m_info.nStatus != STATUS_SIMPLE)
    {
        m_nPhysicalFlags.bCollidedThisFrame = false;
        m_nPhysicalFlags.bDoorHitEndStop = false;
        FlushCollisionRecords();
        FlushDamagedPieceRecord();

        ApplyFriction();
        if (!m_pAttachToEntity || m_nPhysicalFlags.bHangingPhysics)
        {
            ApplyGravity();
            ApplyAirResistance();
        }
    }
}

void CPhysical::SkipPhysics()
{
    if (!GetIsTypePed() && m_info.nType != ENTITY_TYPE_VEHICLE)
        m_nPhysicalFlags.bIsInWater = false;
    SetHasContacted(false);
    m_nFlags.bIsInSafePosition = false;
    m_nFlags.bWasPostponed = false;
    SetHasHitWall(false);

    if (m_info.nStatus != STATUS_SIMPLE)
    {
        m_nPhysicalFlags.bCollidedThisFrame = false;
        FlushCollisionRecords();
        FlushDamagedPieceRecord();
        m_vecMoveFriction = CVector(0.0f, 0.0f, 0.0f);
        m_vecTurnFriction = CVector(0.0f, 0.0f, 0.0f);
    }
}

float HIGHSPEED_ELASTICITY_MULT_COPCAR = 2.0f;

float PHYSICAL_SHIFT_SPEED_DAMP = 0.707f;

float SOFTCOL_DEPTH_MIN = 0.5f;
float SOFTCOL_DEPTH_MULT = 2.0f;
float SOFTCOL_SPEED_MULT = 0.95f;
float SOFTCOL_SPEED_MULT2 = 1.05f;
float SOFTCOL_CARLINE_SPEED_MULT = 0.4f;

float DAMPING_LIMIT_IN_FRAME = 0.25f;
float DAMPING_LIMIT_OF_SPRING_FORCE = 0.999f;

float PHYSICAL_CAR_FRICTION_MULT = 150.0f;
float PHYSICAL_CARCAR_FRICTION_MULT = 1.0f;
float PHYSICAL_CAR_FRICTION_SPEED_LIMSQR = 0.02f;
float PHYSICAL_CAR_FRICTION_TURN_LIMSQR = 0.01f;

float TEST_ADD_AMBIENT_LIGHT_FRAC = 0.5f;

float TEST_AI_LIGHTING_DAY_MULT = 1.0f;
float TEST_AI_LIGHTING_DAY_ADD = 0.1f;

void CPhysical::ProcessCollision()
{
    m_fTrueDistanceTravelled = 0.0f;
    m_nPhysicalFlags.bHalfSpeedCollision = false;
    m_nPhysicalFlags.bSkipLineCol = false;

    if (!GetUsesCollision() || m_nPhysicalFlags.bDontProcessCollisionOurSelves)
    {
        SetIsStuck(false);
        SetIsInSafePosition(true);
        RemoveAndAdd();
        return;
    }

    switch (GetStatus())
    {
    case STATUS_SIMPLE:
        if (CheckCollision_SimpleCar() && GetStatus() == STATUS_SIMPLE)
        {
            SetStatus(STATUS_PHYSICS);
            if (GetIsTypeVehicle())
                CCarCtrl::SwitchVehicleToRealPhysics((CVehicle *)this);
        }
        SetIsStuck(false);
        SetIsInSafePosition(true);
        RemoveAndAdd();
        return;

    case STATUS_GHOST:
    {
        CVehicle *pVeh = (CVehicle *)this;
        CColPoint *pWheelColPoints;
        float *pWheelRatios;
        CVector *pGroundOffsets;
        if (pVeh->GetVehicleType() == VEHICLE_TYPE_CAR)
        {
            pWheelColPoints = ((CAutomobile *)pVeh)->m_aWheelColPoints;
            pWheelRatios = ((CAutomobile *)pVeh)->m_aWheelRatios;
            pGroundOffsets = ((CAutomobile *)pVeh)->m_aGroundOffsets;
            for (Int32 C = 0; C < 4; C++)
                ((CAutomobile *)pVeh)->m_aGroundPhysicalPtrs[C] = NULL;
        }
        else
        {
            pWheelColPoints = ((CBike *)pVeh)->m_aWheelColPoints;
            pWheelRatios = ((CBike *)pVeh)->m_aWheelRatios;
            pGroundOffsets = ((CBike *)pVeh)->m_aGroundOffsets;
            for (Int32 C = 0; C < 4; C++)
                ((CBike *)pVeh)->m_aGroundPhysicalPtrs[C] = NULL;
        }

        CColModel &Col = GetColModel();
        CCollisionData *pColData = Col.GetCollisionData();

        for (Int32 SuspensionLine = 0; SuspensionLine < pColData->GetNoOfLines(); SuspensionLine++)
        {
            CColLine &Line = pColData->GetLine(SuspensionLine);
            CVector LineStart, LineEnd;
            LineStart = GetMatrix() * Line.m_vecStart;
            LineEnd = GetMatrix() * Line.m_vecEnd;

            pWheelColPoints[SuspensionLine].SetNormal(CVector(0.0f, 0.0f, 1.0f));
            pWheelColPoints[SuspensionLine].SetSurfaceTypeA(60);
            pWheelColPoints[SuspensionLine].SetSurfaceTypeB(1);
            pWheelColPoints[SuspensionLine].SetDepth(0.0f);

            float GhostRoadHeight = CCarCtrl::FindGhostRoadHeight(pVeh);

            if (GhostRoadHeight > LineStart.z)
            {
                pWheelRatios[SuspensionLine] = 0.0f;
                pWheelColPoints[SuspensionLine].SetPosition(LineStart);
            }
            else if (GhostRoadHeight > LineEnd.z)
            {
                pWheelRatios[SuspensionLine] = (LineStart.z - GhostRoadHeight) / (LineStart.z - LineEnd.z);
                pWheelColPoints[SuspensionLine].SetPosition(LineStart +
                                                            pWheelRatios[SuspensionLine] * (LineEnd - LineStart));
            }
            else
            {
                pWheelRatios[SuspensionLine] = BILLS_EXTENSION_LIMIT;
                pWheelColPoints[SuspensionLine].SetPosition(LineEnd);
            }

            pGroundOffsets[SuspensionLine] = pWheelColPoints[SuspensionLine].GetPosition() - GetPosition();
        }

        SetIsStuck(false);
        SetIsInSafePosition(true);

        m_vecMoveSpeed.z = 0.0f;
        m_vecTurnSpeed.x = m_vecTurnSpeed.y = 0.0f;

        GetMatrix().ForceUpVector(CVector(0.0f, 0.0f, 1.0f));

        GetMatrix().GetTranslate().z = CCarCtrl::FindGhostRoadHeight(pVeh) + pVeh->GetHeightAboveRoad();

        ApplySpeed();
        GetMatrix().Reorthogonalise();

        RemoveAndAdd();
        pVeh->m_nVehicleFlags.bVehicleColProcessed = true;
        return;
    }
    }

    float fOrigElasticity = m_fElasticity;

    bool bDoPreCheckAtFullSpeed = false;
    bool bDoPreCheckAtHalfSpeed = false;
    CVector vecMoveSpeedPreCheck = m_vecMoveSpeed;

    uint8 nNumChecks = 1;
    float fStepTime;

    float fTimeOld = CTimer::GetTimeStep();

    CMatrix matOld(GetMatrix());

    nNumChecks = SpecialEntityCalcCollisionSteps(bDoPreCheckAtFullSpeed, bDoPreCheckAtHalfSpeed);
    fStepTime = fTimeOld / nNumChecks;

    if (bDoPreCheckAtFullSpeed)
    {
        ApplySpeed();
        GetMatrix().Reorthogonalise();
        m_nPhysicalFlags.bHalfSpeedCollision = false;
        m_nPhysicalFlags.bSkipLineCol = false;

        bool bUsesCollision = GetUsesCollision();
        SetUsesCollision(false);
        m_nPhysicalFlags.bForceHitReturnFalse = true;

        if (CheckCollision())
        {
            SetUsesCollision(bUsesCollision);
            m_nPhysicalFlags.bForceHitReturnFalse = false;

            GetMatrix() = matOld;
            m_vecMoveSpeed = vecMoveSpeedPreCheck;

            if (GetIsTypeVehicle() && ((CVehicle *)this)->GetIsLawEnforcer())
                m_fElasticity *= HIGHSPEED_ELASTICITY_MULT_COPCAR;
        }
        else
        {
            SetUsesCollision(bUsesCollision);
            m_nPhysicalFlags.bForceHitReturnFalse = false;

            if (GetIsTypeVehicle())
                ((CVehicle *)this)->m_nVehicleFlags.bVehicleColProcessed = true;

            goto ShiftDone;
        }
    }

    for (uint16 i = 1; i < nNumChecks; i++)
    {
        CTimer::SetTimeStep(fStepTime * i);

        ApplySpeed();

        if (CheckCollision())
        {
            if (GetIsTypePed() && m_vecMoveSpeed.z == 0.0f && !((CPed *)this)->GetWasStanding() &&
                ((CPed *)this)->m_nPedFlags.bIsStanding)
                matOld.GetTranslate().z = GetMatrix().GetTranslate().z;
            GetMatrix() = matOld;
            CTimer::SetTimeStep(fTimeOld);
            m_fElasticity = fOrigElasticity;
            return;
        }

        if (GetIsTypePed() && m_vecMoveSpeed.z == 0.0f && !((CPed *)this)->GetWasStanding() &&
            ((CPed *)this)->m_nPedFlags.bIsStanding)
            matOld.GetTranslate().z = GetMatrix().GetTranslate().z;

        GetMatrix() = matOld;
        CTimer::SetTimeStep(fTimeOld);

        if (GetIsTypeVehicle())
        {
            uint16 j;
            switch (((CVehicle *)this)->GetBaseVehicleType())
            {
            case VEHICLE_TYPE_CAR:
                for (j = 0; j < 4; j++)
                    ((CAutomobile *)this)->m_aWheelRatios[j] = BILLS_EXTENSION_LIMIT;
                break;
            case VEHICLE_TYPE_BIKE:
                for (j = 0; j < 4; j++)
                    ((CBike *)this)->m_aWheelRatios[j] = BILLS_EXTENSION_LIMIT;
                break;
            case VEHICLE_TYPE_TRAILER:
                for (j = 0; j < 3; j++)
                    ((CAutomobile *)this)->m_aWheelRatios[j] = BILLS_EXTENSION_LIMIT;
                break;
            }
        }
    }

    ApplySpeed();
    GetMatrix().Reorthogonalise();

    m_nPhysicalFlags.bHalfSpeedCollision = false;
    m_nPhysicalFlags.bSkipLineCol = false;

    if (m_vecMoveSpeed.x == 0.0f && m_vecMoveSpeed.y == 0.0f && m_vecMoveSpeed.z == 0.0f && m_vecTurnSpeed.x == 0.0f &&
        m_vecTurnSpeed.y == 0.0f && m_vecTurnSpeed.z == 0.0f && !m_nPhysicalFlags.bTrainForceCol &&
        GetStatus() != STATUS_PLAYER &&
        !(GetIsTypeVehicle() && ((CVehicle *)this)->m_nVehicleFlags.bRestingOnPhysical) &&
        !(GetIsTypePed() && (((CPed *)this)->IsPlayer() || !((CPed *)this)->m_nPedFlags.bIsStanding ||
                             ((CPed *)this)->m_nPedFlags.bTestForBlockedPositions)))
    {
        if (GetIsTypePed())
            ((CPed *)this)->SetIsStanding(true);
    }
    else
    {
        if (GetIsTypeVehicle())
            ((CVehicle *)this)->m_nVehicleFlags.bVehicleColProcessed = true;

        if (CheckCollision())
        {
            GetMatrix() = matOld;
            m_fElasticity = fOrigElasticity;
            return;
        }
    }

ShiftDone:
    SetIsStuck(false);
    SetIsInSafePosition(true);

    m_nPhysicalFlags.bTrainForceCol = false;
    m_fTrueDistanceTravelled = (GetMatrix().GetTranslate() - matOld.GetTranslate()).Magnitude();
    m_nPhysicalFlags.bSkipLineCol = false;
    m_fElasticity = fOrigElasticity;

    RemoveAndAdd();
}

bool CPhysical::CheckCollision()
{
    SetCollisionProcessed(false);

    if (GetIsTypePed())
    {
        if (!m_pAttachToEntity && !m_nPhysicalFlags.bSkipLineCol && !m_nPhysicalFlags.bHalfSpeedCollision &&
            !m_nPhysicalFlags.bForceHitReturnFalse)
        {
            ((CPed *)this)->m_pGroundPhysical = NULL;
            if (((CPed *)this)->GetIsStanding())
            {
                ((CPed *)this)->m_nPedFlags.bIsStanding = false;
                ((CPed *)this)->SetWasStanding(true);
            }
        }

        if (((CPed *)this)->IsPlayer() && ((CPed *)this)->GetPedIntelligence()->GetTaskClimb() &&
            ((CPed *)this)->GetPedIntelligence()->GetTaskClimb()->GetSkipLegCollision())
            m_nPhysicalFlags.bSkipLineCol = true;
    }

    CWorld::AdvanceCurrentScanCode();

    CRect rect = GetBoundRect();
    int32 nLeft = CMaths::Floor(rect.left / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
    int32 nBottom = CMaths::Floor(rect.bottom / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
    int32 nRight = CMaths::Floor(rect.right / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
    int32 nTop = CMaths::Floor(rect.top / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);

    for (int32 y = nBottom; y <= nTop; y++)
    {
        for (int32 x = nLeft; x <= nRight; x++)
        {
            if (ProcessCollisionSectorList(x, y))
                return true;
        }
    }

    return false;
}

bool CPhysical::CheckCollision_SimpleCar()
{
    SetCollisionProcessed(false);
    CWorld::AdvanceCurrentScanCode();

    CEntryInfoNode *pInfoNode = m_listEntryInfo.GetHeadPtr();
    while (pInfoNode)
    {
        if (ProcessCollisionSectorList_SimpleCar(pInfoNode->GetRepeatSectorPtr()))
            return true;

        pInfoNode = pInfoNode->GetNextPtr();
    }

    return false;
}

void CPhysical::ProcessShift()
{
    CRect rect = GetBoundRect();
    m_fTrueDistanceTravelled = 0.0f;
    int32 nLeft, nBottom, nRight, nTop;

    if (GetStatus() == STATUS_SIMPLE || m_nPhysicalFlags.bDoorPhysics || m_nPhysicalFlags.bHangingPhysics ||
        m_nPhysicalFlags.bPoolBallPhysics)
    {
        if (m_nPhysicalFlags.bDoorPhysics || m_nPhysicalFlags.bHangingPhysics || m_nPhysicalFlags.bPoolBallPhysics)
            m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);
        SetIsInSafePosition(true);
        SetIsStuck(false);
        RemoveAndAdd();
        return;
    }

    if (GetHasHitWall())
    {
        if ((GetIsTypePed() &&
             !(((CPed *)this)->m_pGroundPhysical && ((CPed *)this)->m_pGroundPhysical->m_nPhysicalFlags.bInfiniteMass &&
               !((CPed *)this)->m_pGroundPhysical->m_nPhysicalFlags.bInfiniteMassFixed)) ||
            CWorld::bSecondShift)
        {
            m_vecMoveSpeed *= CMaths::Pow(PHYSICAL_SHIFT_SPEED_DAMP, CTimer::GetTimeStep());
            m_vecTurnSpeed *= CMaths::Pow(PHYSICAL_SHIFT_SPEED_DAMP, CTimer::GetTimeStep());
        }
    }

    CMatrix matOld(GetMatrix());
    ApplySpeed();
    GetMatrix().Reorthogonalise();

    bool bShifted = false;
    CWorld::AdvanceCurrentScanCode();
    if (GetIsTypeVehicle())
        m_nPhysicalFlags.bHalfSpeedCollision = true;

    nLeft = CMaths::Floor(rect.left / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
    nBottom = CMaths::Floor(rect.bottom / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
    nRight = CMaths::Floor(rect.right / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
    nTop = CMaths::Floor(rect.top / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);

    for (int32 y = nBottom; y <= nTop; y++)
    {
        for (int32 x = nLeft; x <= nRight; x++)
        {
            if (ProcessShiftSectorList(x, y))
                bShifted = true;
        }
    }

    m_nPhysicalFlags.bHalfSpeedCollision = false;

    if (bShifted || GetIsTypeVehicle())
    {
        CWorld::AdvanceCurrentScanCode();
        bool bReturnLater = false;
        int32 nLeft = CMaths::Floor(rect.left / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
        int32 nBottom = CMaths::Floor(rect.bottom / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
        int32 nRight = CMaths::Floor(rect.right / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);
        int32 nTop = CMaths::Floor(rect.top / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET);

        for (int32 y = nBottom; y <= nTop; y++)
        {
            for (int32 x = nLeft; x <= nRight; x++)
            {
                if (ProcessCollisionSectorList(x, y))
                {
                    if (!CWorld::bSecondShift)
                    {
                        GetMatrix() = matOld;
                        return;
                    }
                    bReturnLater = true;
                }
            }
        }

        if (bReturnLater)
        {
            GetMatrix() = matOld;
            return;
        }
    }

    SetIsStuck(false);
    SetIsInSafePosition(true);
    m_fTrueDistanceTravelled = (GetMatrix().GetTranslate() - matOld.GetTranslate()).Magnitude();
    RemoveAndAdd();
}

bool CPhysical::TestCollision(bool bApplySpeed)
{
    CMatrix matOld(GetMatrix());
    bool bUsesCollision = GetUsesCollision();
    SetUsesCollision(false);
    m_nPhysicalFlags.bSkipLineCol = true;
    m_nPhysicalFlags.bForceHitReturnFalse = true;

    bool bTestForBlockedPositions = false;
    if (GetIsTypePed() && ((CPed *)this)->m_nPedFlags.bTestForBlockedPositions)
    {
        ((CPed *)this)->m_nPedFlags.bTestForBlockedPositions = false;
        bTestForBlockedPositions = true;
    }

    if (bApplySpeed)
        ApplySpeed();

    bool bResult = CheckCollision();

    SetUsesCollision(bUsesCollision);
    m_nPhysicalFlags.bSkipLineCol = false;
    m_nPhysicalFlags.bForceHitReturnFalse = false;
    GetMatrix() = matOld;

    if (bTestForBlockedPositions)
        ((CPed *)this)->m_nPedFlags.bTestForBlockedPositions = true;

    return bResult;
}

void CPhysical::AddCollisionRecord(CEntity *pEntity)
{
    m_nPhysicalFlags.bCollidedThisFrame = true;
    m_LastCollisionTime = CTimer::GetTimeInMilliseconds();

    // a car crash sets off an armed car alarm (0xffff: armed, not sounding) for 15 seconds
    if (GetType() == ENTITY_TYPE_VEHICLE && pEntity->GetType() == ENTITY_TYPE_VEHICLE)
    {
        if (((CVehicle *)this)->CarAlarmState == CAR_ALARM_PENDING)
            ((CVehicle *)this)->CarAlarmState = CAR_ALARM_DURATION_MS;
        if (((CVehicle *)pEntity)->CarAlarmState == CAR_ALARM_PENDING)
            ((CVehicle *)pEntity)->CarAlarmState = CAR_ALARM_DURATION_MS;
    }

    if (m_nPhysicalFlags.bUsesCollisionRecords)
    {
        for (int32 i = 0; i < m_nNoOfCollisionRecords; i++)
        {
            if (m_aCollisionRecordPtrs[i] == pEntity)
                return;
        }

        if (m_nNoOfCollisionRecords < MAX_COLLISION_RECORDS)
        {
            m_aCollisionRecordPtrs[m_nNoOfCollisionRecords] = pEntity;
            m_nNoOfCollisionRecords++;
        }
    }
}

bool CPhysical::GetHasCollidedWith(CEntity *pEntity)
{
    if (m_nPhysicalFlags.bUsesCollisionRecords)
    {
        for (int32 i = 0; i < m_nNoOfCollisionRecords; i++)
        {
            if (m_aCollisionRecordPtrs[i] == pEntity)
                return true;
        }
    }

    return false;
}

bool CPhysical::GetHasCollidedWithAnyObject()
{
    if (m_nPhysicalFlags.bUsesCollisionRecords)
    {
        for (int32 i = 0; i < m_nNoOfCollisionRecords; i++)
        {
            if (m_aCollisionRecordPtrs[i] && m_aCollisionRecordPtrs[i]->GetIsTypeObject())
                return true;
        }
    }

    return false;
}

// Each branch ends in its own `return false;`: with a shared one after the if/else, the ped branch's block falls
// through to the return block when branch folding tail-merges the two ReportCollision calls, so the merged tail is
// laid out after it and the post-RA scheduler moves the other call's divide (now live-out across a branch) late.
bool CPhysical::ApplyCollision(CEntity *pEntity, CColPoint &colPoint, float &fImpulseMagnitude)
{
    if (m_nPhysicalFlags.bPedPhysics)
    {
        float fSpeedAlongNormal = DotProduct(m_vecMoveSpeed, colPoint.GetNormal());
        if (fSpeedAlongNormal < 0.0f)
        {
            fImpulseMagnitude = -fSpeedAlongNormal * m_fMass;
            {
                CVector vecForce = colPoint.GetNormal() * fImpulseMagnitude;
                ApplyMoveForce(vecForce);
            }

            AudioEngine.ReportCollision(this, pEntity, colPoint.m_dataA.m_nSurfaceType, colPoint.m_dataB.m_nSurfaceType,
                                        colPoint.m_vecPosition, &colPoint.GetNormal(), fImpulseMagnitude / m_fMass,
                                        1.0f, false, false);
            return true;
        }
        return false;
    }
    else
    {
        CVector vecOffset = colPoint.m_vecPosition - GetMatrix().GetTranslate();
        CVector vecSpeed = GetSpeed(vecOffset);
        CVector vecCollisionNormal = colPoint.GetNormal();
        float fSpeedAlongNormal = DotProduct(vecSpeed, vecCollisionNormal);
        if (fSpeedAlongNormal < 0.0f)
        {
            CVector vecCOM = Multiply3x3(GetMatrix(), m_vecCOM);
            float fMass = 1.0f / (1.0f / m_fMass +
                                  CrossProduct(vecOffset - vecCOM, vecCollisionNormal).MagnitudeSqr() / m_fTurnMass);
            fImpulseMagnitude = -(1.0f + m_fElasticity) * fSpeedAlongNormal * fMass;

            CVector vecForce = vecCollisionNormal * fImpulseMagnitude;
            if (GetIsTypeVehicle() && vecCollisionNormal.z < 0.7f)
                vecForce.z *= 0.3f;

            if (!m_nPhysicalFlags.bInfiniteMass)
                ApplyForce(vecForce, vecOffset, !GetIsTypeVehicle() || !CWorld::bNoMoreCollisionTorque);

            AudioEngine.ReportCollision(this, pEntity, colPoint.m_dataA.m_nSurfaceType, colPoint.m_dataB.m_nSurfaceType,
                                        colPoint.m_vecPosition, &colPoint.GetNormal(), fImpulseMagnitude / fMass, 1.0f,
                                        false, false);
            return true;
        }
        return false;
    }
}

bool CPhysical::ApplyCollision(CPhysical *pPhysical, CColPoint &colPoint, float &fImpulseMagnitudeA,
                               float &fImpulseMagnitudeB)
{
    CVector vecOffsetA;
    CVector vecOffsetB;
    CVector vecSpeedA;
    CVector vecSpeedB;
    CVector vecForceA;
    CVector vecForceB;
    float Vb, Va;
    float Va2, Vb2;
    float Vcog;
    float E;
    float Mb, Ma;
    float TurnMassA, TurnMassB;
    float MassMultA;
    float MassMultB;
    bool bThisStandingOnPhysical = false;
    bool bPhysicalStandingOnThis = false;
    bool bPhysicalMovingInfiniteMass = false;

    if (pPhysical->m_nPhysicalFlags.bPedPhysics && !m_nPhysicalFlags.bDoorPhysics)
    {
        MassMultA = 10.0f;
        if (pPhysical->GetIsTypePed() && ((CPed *)pPhysical)->m_pGroundPhysical == this)
            bPhysicalStandingOnThis = true;
    }
    else
    {
        if (m_nPhysicalFlags.bExtraHeavy)
            MassMultA = 2.0f;
        else
            MassMultA = 1.0f;
    }

    if (m_nPhysicalFlags.bPedPhysics)
    {
        if (GetIsTypePed() && ((CPed *)this)->IsPlayer() && pPhysical->GetIsTypeVehicle() &&
            (pPhysical->GetStatus() == STATUS_ABANDONED || pPhysical->GetStatus() == STATUS_WRECKED ||
             m_nFlags.bHasHitWall))
            MassMultB = 1.0f / (MAX(pPhysical->m_fMass - 2000.0f, 0.0f) * 0.0002f + 1.0f);
        else if (!pPhysical->m_nPhysicalFlags.bDoorPhysics)
            MassMultB = 10.0f;
        else
            MassMultB = 1.0f;

        if (GetIsTypePed() && ((CPed *)this)->m_pGroundPhysical == pPhysical)
        {
            MassMultB = 10.0f;
            bThisStandingOnPhysical = true;
        }
    }
    else if (GetIsTypeVehicle() && ((CVehicle *)this)->m_pVehicleBeingTowed)
        MassMultB = (((CVehicle *)this)->m_pVehicleBeingTowed->m_fMass + m_fMass) / m_fMass;
    else
    {
        if (pPhysical->m_nPhysicalFlags.bExtraHeavy)
            MassMultB = 2.0f;
        else
            MassMultB = 1.0f;
    }

    if ((pPhysical->m_nPhysicalFlags.bInfiniteMass && !pPhysical->m_nPhysicalFlags.bInfiniteMassFixed) ||
        (pPhysical->m_pAttachToEntity && !pPhysical->m_nPhysicalFlags.bHangingPhysics))
    {
        bThisStandingOnPhysical = false;
        bPhysicalMovingInfiniteMass = true;
    }

    CVector vecCOMa = Multiply3x3(GetMatrix(), m_vecCOM);
    CVector vecCOMb = Multiply3x3(pPhysical->GetMatrix(), pPhysical->m_vecCOM);

    if (m_nPhysicalFlags.bHangingPhysics)
        vecCOMa = CVector(0.0f, 0.0f, 0.0f);

    if (pPhysical->m_nPhysicalFlags.bHangingPhysics)
        vecCOMb = CVector(0.0f, 0.0f, 0.0f);

    if ((GetIsTypeVehicle() && pPhysical->GetIsTypeObject() &&
         ((CObject *)pPhysical)->m_nObjectFlags.bLampPostCollision) ||
        (pPhysical->GetIsTypeVehicle() && GetIsTypeObject() && ((CObject *)this)->m_nObjectFlags.bLampPostCollision))
        colPoint.GetNormal().z = 0.0f;

    if (pPhysical->GetIsStatic() && !bPhysicalMovingInfiniteMass)
    {
        if (m_nPhysicalFlags.bPedPhysics)
        {
            float fSpeedAlongNormal = DotProduct(m_vecMoveSpeed, colPoint.GetNormal());
            if (fSpeedAlongNormal < 0.0f)
            {
                if (!pPhysical->GetIsTypeObject())
                {
                    if (!pPhysical->m_nPhysicalFlags.bInfiniteMass)
                        pPhysical->SetIsStatic(false);
                    else
                        return ApplyCollision((CEntity *)pPhysical, colPoint, fImpulseMagnitudeA);
                }
                else
                {
                    CObject *pObject = (CObject *)pPhysical;

                    fImpulseMagnitudeA = -fSpeedAlongNormal * m_fMass;
                    fImpulseMagnitudeB = fImpulseMagnitudeA;

                    if (!pPhysical->m_nPhysicalFlags.bInfiniteMass &&
                        pObject->m_pObjectInfo->m_fUprootLimit < UPROOT_LIMIT_UNBREAKABLE &&
                        fImpulseMagnitudeA > pObject->m_pObjectInfo->m_fUprootLimit)
                    {
                        if (CGlass::IsObjectGlass(pObject))
                            CGlass::WindowRespondsToCollision(pObject, fImpulseMagnitudeA, m_vecMoveSpeed,
                                                              colPoint.m_vecPosition, false);
                        else if (!pPhysical->m_nPhysicalFlags.bInfiniteMass)
                        {
                            pPhysical->SetIsStatic(false);
                            CWorld::Players[CWorld::PlayerInFocus].HavocCaused += 2;
                            CStats::IncrementStat(PROPERTY_DESTROYED,
                                                  CGeneral::GetRandomNumber() % PROPERTY_DESTROYED_VALUE +
                                                      PROPERTY_DESTROYED_VALUE);
                        }
                    }
                    else
                        return ApplyCollision((CEntity *)pPhysical, colPoint, fImpulseMagnitudeA);
                }
            }
        }
        else
        {
            vecOffsetA = colPoint.m_vecPosition - GetMatrix().GetTranslate();
            vecSpeedA = GetSpeed(vecOffsetA);
            if (m_nPhysicalFlags.bUsingSpecialColModel && GetIsTypeVehicle() &&
                colPoint.GetSurfaceTypeA() == SURFACE_TYPE_CAR_MOVINGCOMPONENT)
                vecSpeedA += ((CVehicle *)this)->AddMovingCollisionSpeed(vecOffsetA);

            float fSpeedAlongNormal = DotProduct(vecSpeedA, colPoint.GetNormal());

            if (fSpeedAlongNormal < 0.0f)
            {
                if (!pPhysical->GetIsTypeObject())
                {
                    if (!pPhysical->m_nPhysicalFlags.bInfiniteMass)
                    {
                        pPhysical->SetIsStatic(false);
                        CWorld::Players[CWorld::PlayerInFocus].HavocCaused += 2;
                        CStats::IncrementStat(PROPERTY_DESTROYED,
                                              CGeneral::GetRandomNumber() % PROPERTY_DESTROYED_VALUE +
                                                  PROPERTY_DESTROYED_VALUE);
                    }
                    else
                        return ApplyCollision((CEntity *)pPhysical, colPoint, fImpulseMagnitudeA);
                }
                else
                {
                    CObject *pObject = (CObject *)pPhysical;

                    float fMass =
                        1.0f / (1.0f / m_fMass +
                                CrossProduct(vecOffsetA - vecCOMa, colPoint.GetNormal()).MagnitudeSqr() / m_fTurnMass);

                    if (!GetHasHitWall())
                        fSpeedAlongNormal *= 1.0f + m_fElasticity;

                    fImpulseMagnitudeA = -fSpeedAlongNormal * fMass;
                    fImpulseMagnitudeB = fImpulseMagnitudeA;

                    float fSmashMult = 1.0f;
                    if (GetIsTypeVehicle() && ((CVehicle *)this)->GetVehicleType() == VEHICLE_TYPE_BIKE)
                        fSmashMult = 3.0f;

                    if (pObject->m_nCollisionDamageEffect &&
                        fSmashMult * fImpulseMagnitudeA > OBJECT_DAMAGE_MIN_IMPULSE)
                    {
                        pObject->ObjectDamage(fSmashMult * fImpulseMagnitudeA, &colPoint.m_vecPosition,
                                              &colPoint.GetNormal(), this, WEAPONTYPE_UNIDENTIFIED);
                        if (!pObject->m_nFlags.bUsesCollision)
                        {
                            if (!m_nPhysicalFlags.bInfiniteMass)
                                ApplyForce(colPoint.GetNormal() * fImpulseMagnitudeA /
                                               (2.0f * pObject->m_pObjectInfo->m_fCollisionDamageMultiplier),
                                           vecOffsetA, true);

                            AudioEngine.ReportCollision(this, pPhysical, colPoint.GetSurfaceTypeA(),
                                                        colPoint.GetSurfaceTypeB(), colPoint.m_vecPosition,
                                                        &colPoint.GetNormal(),
                                                        fImpulseMagnitudeA / fMass * 2.0f *
                                                            pObject->m_pObjectInfo->m_fCollisionDamageMultiplier,
                                                        1.0f, false, false);
                            return false;
                        }
                    }

                    if (!pPhysical->m_nPhysicalFlags.bInfiniteMass &&
                        pObject->m_pObjectInfo->m_fUprootLimit < UPROOT_LIMIT_UNBREAKABLE &&
                        (fImpulseMagnitudeA > pObject->m_pObjectInfo->m_fUprootLimit ||
                         (GetIsStuck() && m_nFlags.bHasHitWall)))
                    {
                        if (CGlass::IsObjectGlass(pObject))
                            CGlass::WindowRespondsToCollision(pObject, fImpulseMagnitudeA, m_vecMoveSpeed,
                                                              colPoint.m_vecPosition, false);
                        else
                            pPhysical->SetIsStatic(false);

                        if (pObject->GetModelIndex() == MI_FIRE_HYDRANT && !pObject->m_nObjectFlags.bHasExploded)
                        {
                            g_fx.TriggerWaterHydrant(pObject->GetPosition());
                            pObject->m_nObjectFlags.bHasExploded = true;
                        }
                        else if ((pObject->GetModelIndex() == MI_PARKINGMETER ||
                                  pObject->GetModelIndex() == MI_PARKINGMETER2) &&
                                 !pObject->m_nObjectFlags.bHasExploded)
                        {
                            CPickups::CreateSomeMoney(pObject->GetPosition(), CGeneral::GetRandomNumber() % 100);
                            pObject->m_nObjectFlags.bHasExploded = true;
                        }
                        else if (pObject->GetIsTypeObject() && !pObject->m_pObjectInfo->m_causesExplosion)
                            pObject->m_nObjectFlags.bHasExploded = true;

                        if (!m_nPhysicalFlags.bInfiniteMass && pObject->m_pObjectInfo->m_fUprootLimit > 200.0f)
                        {
                            static float TEST_HIT_TREE_FORCE_MULT = 0.2f;
                            ApplyForce(TEST_HIT_TREE_FORCE_MULT * colPoint.GetNormal() * fImpulseMagnitudeA, vecOffsetA,
                                       true);
                        }
                    }
                    else
                    {
                        if (CGlass::IsObjectGlass(pObject))
                            CGlass::WindowRespondsToSoftCollision(pObject, fImpulseMagnitudeA);

                        return ApplyCollision((CEntity *)pPhysical, colPoint, fImpulseMagnitudeA);
                    }
                }
            }
        }

        if (pPhysical->GetIsStatic())
            return false;

        if (!pPhysical->m_nPhysicalFlags.bInfiniteMass)
            pPhysical->AddToMovingList();
    }

    if (m_nPhysicalFlags.bPedPhysics && pPhysical->m_nPhysicalFlags.bPedPhysics)
    {
        Va = DotProduct(m_vecMoveSpeed, colPoint.GetNormal());
        Vb = DotProduct(pPhysical->m_vecMoveSpeed, colPoint.GetNormal());

        Ma = m_fMass;
        Mb = pPhysical->m_fMass;

        bool bForceSecondPedResponse = false;

        if (m_nPhysicalFlags.bInfiniteMass || m_nPhysicalFlags.bCoorsFrozenByScript)
        {
            Vcog = Va;
            bForceSecondPedResponse = true;
        }
        else if (pPhysical->m_nPhysicalFlags.bInfiniteMass || pPhysical->m_nPhysicalFlags.bCoorsFrozenByScript)
            Vcog = Vb;
        else if (((CPed *)this)->m_nPedFlags.bPushOtherPeds)
        {
            static float PED_PUSH_PED_MULT = 4.0f;
            Vcog = (PED_PUSH_PED_MULT * Ma * Va + Mb * Vb) / (PED_PUSH_PED_MULT * Ma + Mb);
            bForceSecondPedResponse = true;
        }
        else
            Vcog = MIN(Vb, 0.0f);

        if (Va - Vcog < 0.0f)
        {
            E = (m_fElasticity + pPhysical->m_fElasticity) * 0.5f;

            if (GetHasHitWall())
                Va2 = Vcog;
            else
                Va2 = Vcog - E * (Va - Vcog);

            fImpulseMagnitudeA = (Va2 - Va) * Ma;

            vecSpeedA = colPoint.GetNormal() * fImpulseMagnitudeA;
            if (!m_nPhysicalFlags.bInfiniteMass && !m_nPhysicalFlags.bCoorsFrozenByScript)
            {
                ApplyMoveForce(vecSpeedA);

                AudioEngine.ReportCollision(this, pPhysical, colPoint.GetSurfaceTypeA(), colPoint.GetSurfaceTypeB(),
                                            colPoint.m_vecPosition, &colPoint.GetNormal(), fImpulseMagnitudeA / Ma,
                                            1.0f, false, false);
            }

            if (bForceSecondPedResponse)
            {
                if (pPhysical->GetHasHitWall())
                    Vb2 = Vcog;
                else
                    Vb2 = Vcog - E * (Vb - Vcog);

                fImpulseMagnitudeB = -(Vb2 - Vb) * Mb;

                vecSpeedB = colPoint.GetNormal() * -fImpulseMagnitudeB;
                if (!pPhysical->m_nPhysicalFlags.bInfiniteMass && !pPhysical->m_nPhysicalFlags.bCoorsFrozenByScript)
                {
                    if (pPhysical->GetIsInSafePosition())
                        pPhysical->UnsetIsInSafePosition();

                    pPhysical->ApplyMoveForce(vecSpeedB);

                    AudioEngine.ReportCollision(pPhysical, this, colPoint.GetSurfaceTypeB(), colPoint.GetSurfaceTypeA(),
                                                colPoint.m_vecPosition, &colPoint.GetNormal(), fImpulseMagnitudeB / Mb,
                                                1.0f, false, false);
                }
            }
            return true;
        }
    }
    else if (m_nPhysicalFlags.bPedPhysics)
    {
        vecOffsetB = colPoint.m_vecPosition - pPhysical->GetMatrix().GetTranslate();
        vecSpeedB = pPhysical->GetSpeed(vecOffsetB);
        if (pPhysical->m_nPhysicalFlags.bUsingSpecialColModel && pPhysical->GetIsTypeVehicle() &&
            colPoint.GetSurfaceTypeB() == SURFACE_TYPE_CAR_MOVINGCOMPONENT)
            vecSpeedB += ((CVehicle *)pPhysical)->AddMovingCollisionSpeed(vecOffsetB);

        Va = DotProduct(m_vecMoveSpeed, colPoint.GetNormal());
        Vb = DotProduct(vecSpeedB, colPoint.GetNormal());

        Ma = MassMultA * m_fMass;
        if (pPhysical->m_nPhysicalFlags.bDoorPhysics)
            Mb = 1.0f / (CrossProduct(vecOffsetB - vecCOMb, colPoint.GetNormal()).MagnitudeSqr() /
                         (MassMultB * pPhysical->m_fTurnMass));
        else
            Mb = 1.0f / (1.0f / (MassMultB * pPhysical->m_fMass) +
                         CrossProduct(vecOffsetB - vecCOMb, colPoint.GetNormal()).MagnitudeSqr() /
                             (MassMultB * pPhysical->m_fTurnMass));

        if (bPhysicalMovingInfiniteMass)
            Vcog = Vb;
        else
            Vcog = (Ma * Va + Mb * Vb) / (Ma + Mb);

        if (Va - Vcog < 0.0f)
        {
            E = (m_fElasticity + pPhysical->m_fElasticity) * 0.5f;

            if (GetHasHitWall())
                Va2 = Vcog;
            else
                Va2 = Vcog - E * (Va - Vcog);

            if (pPhysical->GetHasHitWall())
                Vb2 = Vcog;
            else
                Vb2 = Vcog - E * (Vb - Vcog);

            fImpulseMagnitudeA = (Va2 - Va) * Ma;
            fImpulseMagnitudeB = -(Vb2 - Vb) * Mb;

            vecForceA = colPoint.GetNormal() * (fImpulseMagnitudeA / MassMultA);
            vecForceB = colPoint.GetNormal() * -(fImpulseMagnitudeB / MassMultB);

            if (!m_nPhysicalFlags.bInfiniteMass)
            {
                if (vecForceA.z < 0.0f)
                    vecForceA.z = 0.0f;

                if (bThisStandingOnPhysical)
                {
                    vecForceA.x *= 2.0f;
                    vecForceA.y *= 2.0f;
                }

                ApplyMoveForce(vecForceA);
            }

            if (!pPhysical->m_nPhysicalFlags.bInfiniteMass && !bThisStandingOnPhysical)
            {
                if (pPhysical->GetIsInSafePosition())
                    pPhysical->UnsetIsInSafePosition();

                pPhysical->ApplyForce(vecForceB, vecOffsetB, true);
            }

            AudioEngine.ReportCollision(this, pPhysical, colPoint.GetSurfaceTypeA(), colPoint.GetSurfaceTypeB(),
                                        colPoint.m_vecPosition, &colPoint.GetNormal(), fImpulseMagnitudeA / Ma, 1.0f,
                                        false, false);
            AudioEngine.ReportCollision(pPhysical, this, colPoint.GetSurfaceTypeB(), colPoint.GetSurfaceTypeA(),
                                        colPoint.m_vecPosition, &colPoint.GetNormal(), fImpulseMagnitudeB / Mb, 1.0f,
                                        false, false);
            return true;
        }
        return false;
    }
    else if (pPhysical->m_nPhysicalFlags.bPedPhysics)
    {
        vecOffsetA = colPoint.m_vecPosition - GetMatrix().GetTranslate();
        vecSpeedA = GetSpeed(vecOffsetA);
        if (m_nPhysicalFlags.bUsingSpecialColModel && GetIsTypeVehicle() &&
            colPoint.GetSurfaceTypeA() == SURFACE_TYPE_CAR_MOVINGCOMPONENT)
            vecSpeedA += ((CVehicle *)this)->AddMovingCollisionSpeed(vecOffsetA);

        Va = DotProduct(vecSpeedA, colPoint.GetNormal());
        Vb = DotProduct(pPhysical->m_vecMoveSpeed, colPoint.GetNormal());

        if (m_nPhysicalFlags.bDoorPhysics)
            Ma = 1.0f /
                 (CrossProduct(vecOffsetA - vecCOMa, colPoint.GetNormal()).MagnitudeSqr() / (MassMultA * m_fTurnMass));
        else
            Ma = 1.0f /
                 (1.0f / (MassMultA * m_fMass) +
                  CrossProduct(vecOffsetA - vecCOMa, colPoint.GetNormal()).MagnitudeSqr() / (MassMultA * m_fTurnMass));
        Mb = MassMultB * pPhysical->m_fMass;

        Vcog = (Ma * Va + Mb * Vb) / (Ma + Mb);

        if (Va - Vcog < 0.0f)
        {
            E = (m_fElasticity + pPhysical->m_fElasticity) * 0.5f;

            if (GetHasHitWall())
                Va2 = Vcog;
            else
                Va2 = Vcog - E * (Va - Vcog);

            if (pPhysical->GetHasHitWall())
                Vb2 = Vcog;
            else
                Vb2 = Vcog - E * (Vb - Vcog);

            fImpulseMagnitudeA = (Va2 - Va) * Ma;
            fImpulseMagnitudeB = -(Vb2 - Vb) * Mb;

            vecForceA = colPoint.GetNormal() * (fImpulseMagnitudeA / MassMultA);
            vecForceB = colPoint.GetNormal() * (-fImpulseMagnitudeB / MassMultB);

            if (!m_nPhysicalFlags.bInfiniteMass && !bPhysicalStandingOnThis)
            {
                if (vecForceA.z < 0.0f)
                    vecForceA.z = 0.0f;
                ApplyForce(vecForceA, vecOffsetA, true);
            }

            if (!pPhysical->m_nPhysicalFlags.bInfiniteMass)
            {
                if (vecForceB.z < 0.0f)
                {
                    vecForceB.z = 0.0f;
                    if (CMaths::Abs(Va) < 0.01)
                        vecForceB *= 0.5f;
                }

                if (bPhysicalStandingOnThis)
                {
                    vecForceB.x *= 2.0f;
                    vecForceB.y *= 2.0f;
                }

                if (pPhysical->GetIsInSafePosition())
                    pPhysical->UnsetIsInSafePosition();

                pPhysical->ApplyMoveForce(vecForceB);
            }

            AudioEngine.ReportCollision(this, pPhysical, colPoint.GetSurfaceTypeA(), colPoint.GetSurfaceTypeB(),
                                        colPoint.m_vecPosition, &colPoint.GetNormal(), fImpulseMagnitudeA / Ma, 1.0f,
                                        false, false);
            AudioEngine.ReportCollision(pPhysical, this, colPoint.GetSurfaceTypeB(), colPoint.GetSurfaceTypeA(),
                                        colPoint.m_vecPosition, &colPoint.GetNormal(), fImpulseMagnitudeB / Mb, 1.0f,
                                        false, false);
            return true;
        }
        return false;
    }
    else
    {
        vecOffsetA = colPoint.m_vecPosition - GetMatrix().GetTranslate();
        vecOffsetB = colPoint.m_vecPosition - pPhysical->GetMatrix().GetTranslate();

        vecSpeedA = GetSpeed(vecOffsetA);
        if (m_nPhysicalFlags.bUsingSpecialColModel && GetIsTypeVehicle() &&
            colPoint.GetSurfaceTypeA() == SURFACE_TYPE_CAR_MOVINGCOMPONENT)
            vecSpeedA += ((CVehicle *)this)->AddMovingCollisionSpeed(vecOffsetA);

        vecSpeedB = pPhysical->GetSpeed(vecOffsetB);
        if (pPhysical->m_nPhysicalFlags.bUsingSpecialColModel && pPhysical->GetIsTypeVehicle() &&
            colPoint.GetSurfaceTypeB() == SURFACE_TYPE_CAR_MOVINGCOMPONENT)
            vecSpeedB += ((CVehicle *)pPhysical)->AddMovingCollisionSpeed(vecOffsetB);

        Va = DotProduct(vecSpeedA, colPoint.GetNormal());
        Vb = DotProduct(vecSpeedB, colPoint.GetNormal());

        if (m_nPhysicalFlags.bDoorPhysics)
            Ma = 1.0f /
                 (CrossProduct(vecOffsetA - vecCOMa, colPoint.GetNormal()).MagnitudeSqr() / (MassMultA * m_fTurnMass));
        else
            Ma = 1.0f /
                 (1.0f / (MassMultA * m_fMass) +
                  CrossProduct(vecOffsetA - vecCOMa, colPoint.GetNormal()).MagnitudeSqr() / (MassMultA * m_fTurnMass));

        if (pPhysical->m_nPhysicalFlags.bDoorPhysics)
            Mb = 1.0f / (CrossProduct(vecOffsetB - vecCOMb, colPoint.GetNormal()).MagnitudeSqr() /
                         (MassMultB * pPhysical->m_fTurnMass));
        else
            Mb = 1.0f / (1.0f / (MassMultB * pPhysical->m_fMass) +
                         CrossProduct(vecOffsetB - vecCOMb, colPoint.GetNormal()).MagnitudeSqr() /
                             (MassMultB * pPhysical->m_fTurnMass));

        Vcog = (Ma * Va + Mb * Vb) / (Ma + Mb);

        if (Va - Vcog < 0.0f)
        {
            E = (m_fElasticity + pPhysical->m_fElasticity) * 0.5f;

            if (GetHasHitWall())
                Va2 = Vcog;
            else
                Va2 = Vcog - E * (Va - Vcog);

            if (pPhysical->GetHasHitWall())
                Vb2 = Vcog;
            else
                Vb2 = Vcog - E * (Vb - Vcog);

            fImpulseMagnitudeA = (Va2 - Va) * Ma;
            fImpulseMagnitudeB = -(Vb2 - Vb) * Mb;

            vecForceA = colPoint.GetNormal() * (fImpulseMagnitudeA / MassMultA);
            vecForceB = colPoint.GetNormal() * (-fImpulseMagnitudeB / MassMultB);

            if (GetIsTypeVehicle() && !GetHasHitWall() && !m_nPhysicalFlags.bInfiniteMass)
            {
                if (colPoint.GetNormal().z < 0.7f)
                    vecForceA.z *= 0.3f;

                if (GetStatus() == STATUS_PLAYER)
                    vecOffsetA *= 0.8f;

                if (CWorld::bNoMoreCollisionTorque)
                    ApplyFrictionForce(-0.3f * vecForceA, vecOffsetA);
            }

            if (pPhysical->GetIsTypeVehicle() && !pPhysical->GetHasHitWall() &&
                !pPhysical->m_nPhysicalFlags.bInfiniteMass)
            {
                if (colPoint.GetNormal().z > -0.7f)
                    vecForceB.z *= 0.3f;

                if (pPhysical->GetStatus() == STATUS_PLAYER)
                    vecOffsetB *= 0.8f;

                if (CWorld::bNoMoreCollisionTorque)
                    pPhysical->ApplyFrictionForce(-0.3f * vecForceB, vecOffsetB);
            }

            if (CCheat::IsCheatActive(CCheat::SUPERPOWERCAR_CHEAT))
            {
                if (FindPlayerVehicle(-1, false) == this && pPhysical->GetIsTypeVehicle() &&
                    ((CVehicle *)pPhysical)->GetVehicleCreatedBy() != MISSION_VEHICLE)
                    pPhysical->m_nPhysicalFlags.bDoGravity = false;

                if (FindPlayerVehicle(-1, false) == pPhysical && GetIsTypeVehicle() &&
                    ((CVehicle *)this)->GetVehicleCreatedBy() != MISSION_VEHICLE)
                    m_nPhysicalFlags.bDoGravity = false;
            }

            if (!m_nPhysicalFlags.bInfiniteMass)
                ApplyForce(vecForceA, vecOffsetA, true);

            if (!pPhysical->m_nPhysicalFlags.bInfiniteMass)
            {
                if (pPhysical->GetIsInSafePosition())
                    pPhysical->UnsetIsInSafePosition();

                pPhysical->ApplyForce(vecForceB, vecOffsetB, true);
            }

            AudioEngine.ReportCollision(this, pPhysical, colPoint.GetSurfaceTypeA(), colPoint.GetSurfaceTypeB(),
                                        colPoint.m_vecPosition, &colPoint.GetNormal(), fImpulseMagnitudeA / Ma, 1.0f,
                                        false, false);
            AudioEngine.ReportCollision(pPhysical, this, colPoint.GetSurfaceTypeB(), colPoint.GetSurfaceTypeA(),
                                        colPoint.m_vecPosition, &colPoint.GetNormal(), fImpulseMagnitudeB / Mb, 1.0f,
                                        false, false);
            return true;
        }
    }

    return false;
}

static TweakFloat OBJECT_SPEED_LIMIT = 1.3f;
static TweakFloat OBJECT_IMPULSE_MULT = -0.98f;
static TweakFloat UPSIDEDOWN_SPEED_LIMIT = 1.4f;
static TweakFloat UPSIDEDOWN_IMPULSE_MULT = -0.95f;
static TweakFloat BIKE_SPEED_LIMIT_MULT = 1.7f;
static TweakFloat BIKE_IMPULSE_MULT = -0.95f;
static TweakFloat BOAT_SPEED_LIMIT_MULT = 1.5f;
static TweakFloat BOAT_IMPULSE_MULT = -0.95f;

// The (2 or 3) less-bouncy test is two arms (the original's lines 2785-2796): with one `== 2 || == 3` arm, jump
// threading sends the `*= 1.7f`/`*= 1.4f` blocks to one join and SimplifyCFG sinks their fmul, losing the =2/=3
// debug values and swapping the 1.0 constant's and fMass's registers. Each branch returns false on its own, as in
// ApplyCollision(CEntity *, ...).
bool CPhysical::ApplyCollisionAlt(CEntity *pEntity, CColPoint &colPoint, float &fImpulseMagnitude, CVector &vecMoveInc,
                                  CVector &vecTurnInc)
{
    if (m_pAttachToEntity && m_pAttachToEntity->GetIsPhysical() && m_pAttachToEntity->GetType() != ENTITY_TYPE_PED)
    {
        float fTempImpulseMagnitude = 0.0f;
        CColPoint tempAttachCol;

        ((CPhysical *)m_pAttachToEntity)->ApplySoftCollision(pEntity, colPoint, fTempImpulseMagnitude);
    }

    if (m_nPhysicalFlags.bPedPhysics)
    {
        float fSpeedAlongNormal = DotProduct(m_vecMoveSpeed, colPoint.GetNormal());
        if (fSpeedAlongNormal < 0.0f)
        {
            fImpulseMagnitude = -fSpeedAlongNormal * m_fMass;
            {
                CVector vecForce = colPoint.GetNormal() * fImpulseMagnitude;
                ApplyMoveForce(vecForce);
            }

            AudioEngine.ReportCollision(this, pEntity, colPoint.GetSurfaceTypeA(), colPoint.GetSurfaceTypeB(),
                                        colPoint.m_vecPosition, &colPoint.GetNormal(), fImpulseMagnitude / m_fMass,
                                        1.0f, false, false);
            return true;
        }
        return false;
    }
    else
    {
        CVector vecOffset = colPoint.m_vecPosition - GetMatrix().GetTranslate();

        CVector vecSpeed = GetSpeed(vecOffset);

        if (m_nPhysicalFlags.bUsingSpecialColModel && GetIsTypeVehicle() &&
            colPoint.GetSurfaceTypeA() == SURFACE_TYPE_CAR_MOVINGCOMPONENT)
        {
            vecSpeed += ((CVehicle *)this)->AddMovingCollisionSpeed(vecOffset);
        }

        CVector vecCollisionNormal = colPoint.GetNormal();

        float fSpeedAlongNormal = DotProduct(vecSpeed, vecCollisionNormal);

        if (fSpeedAlongNormal < 0.0f)
        {
            float fTurnMass = m_fTurnMass;
            CVector vecCOM = Multiply3x3(GetMatrix(), m_vecCOM);
            if (m_nPhysicalFlags.bHangingPhysics)
            {
                vecCOM.x = 0.0f;
                vecCOM.y = 0.0f;
                vecCOM.z = 0.0f;
            }

            float fMass = 1.0f / (1.0f / m_fMass +
                                  CrossProduct(vecOffset - vecCOM, vecCollisionNormal).MagnitudeSqr() / m_fTurnMass);

            float fSpeedLimit = CTimer::GetTimeStep() * GRAVITY;
            int16 nMaybeDoLessBouncyCollision = 0;
            if (GetIsTypeObject())
            {
                nMaybeDoLessBouncyCollision = 1;
                fSpeedLimit *= OBJECT_SPEED_LIMIT;
            }
            else if (GetIsTypeVehicle() && !m_nPhysicalFlags.bIsInWater)
            {
                if (((CVehicle *)this)->GetBaseVehicleType() == VEHICLE_TYPE_BIKE &&
                    (m_info.nStatus == STATUS_ABANDONED || m_info.nStatus == STATUS_WRECKED))
                {
                    nMaybeDoLessBouncyCollision = 3;
                    fSpeedLimit *= BIKE_SPEED_LIMIT_MULT;
                }
                else if (((CVehicle *)this)->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
                {
                    nMaybeDoLessBouncyCollision = 4;
                    fSpeedLimit *= BOAT_SPEED_LIMIT_MULT;
                }
                else if (GetMatrix().GetUp().z < -0.3f)
                {
                    nMaybeDoLessBouncyCollision = 2;
                    fSpeedLimit *= UPSIDEDOWN_SPEED_LIMIT;
                }
            }

            float fSpeedForAudio = 1.0f;
            if (nMaybeDoLessBouncyCollision == 1 && !GetHasContacted() && CMaths::Abs(m_vecMoveSpeed.x) < fSpeedLimit &&
                CMaths::Abs(m_vecMoveSpeed.y) < fSpeedLimit && CMaths::Abs(m_vecMoveSpeed.z) < 2.0f * fSpeedLimit)
            {
                fImpulseMagnitude = OBJECT_IMPULSE_MULT * fSpeedAlongNormal * fMass;
                fSpeedForAudio = 0.0f;
            }

            if (nMaybeDoLessBouncyCollision == 2 && CMaths::Abs(m_vecMoveSpeed.x) < fSpeedLimit &&
                CMaths::Abs(m_vecMoveSpeed.y) < fSpeedLimit && CMaths::Abs(m_vecMoveSpeed.z) < 2.0f * fSpeedLimit)
            {
                fImpulseMagnitude = UPSIDEDOWN_IMPULSE_MULT * fSpeedAlongNormal * fMass;
                fSpeedForAudio = 0.0f;
            }
            else if (nMaybeDoLessBouncyCollision == 3 && CMaths::Abs(m_vecMoveSpeed.x) < fSpeedLimit &&
                     CMaths::Abs(m_vecMoveSpeed.y) < fSpeedLimit && CMaths::Abs(m_vecMoveSpeed.z) < 2.0f * fSpeedLimit)
            {
                fImpulseMagnitude = BIKE_IMPULSE_MULT * fSpeedAlongNormal * fMass;
                fSpeedForAudio = 0.0f;
            }
            else if (nMaybeDoLessBouncyCollision == 4 && CMaths::Abs(m_vecMoveSpeed.x) < fSpeedLimit &&
                     CMaths::Abs(m_vecMoveSpeed.y) < fSpeedLimit && CMaths::Abs(m_vecMoveSpeed.z) < 2.0f * fSpeedLimit)
            {
                fImpulseMagnitude = BOAT_IMPULSE_MULT * fSpeedAlongNormal * fMass;
                fSpeedForAudio = 0.0f;
            }
            else if (GetIsTypeVehicle() && ((CVehicle *)this)->GetBaseVehicleType() == VEHICLE_TYPE_BOAT &&
                     (colPoint.GetSurfaceTypeB() == SURFACE_TYPE_WOOD_SOLID || vecCollisionNormal.z < 0.5f))
            {
                fImpulseMagnitude = -(1.0f + 2.0f * m_fElasticity) * fSpeedAlongNormal * fMass;
            }
            else
            {
                fImpulseMagnitude = -(1.0f + m_fElasticity) * fSpeedAlongNormal * fMass;
            }

            CVector vecForce = vecCollisionNormal * fImpulseMagnitude;

            if (m_nPhysicalFlags.bHangingPhysics || m_nPhysicalFlags.bDoorPhysics || m_nPhysicalFlags.bPoolBallPhysics)
            {
                ApplyForce(vecForce, vecOffset, true);
            }
            else
            {
                CVector vecMoveForce = vecForce / m_fMass;
                if (GetIsTypeVehicle())
                {
                    if (GetHasHitWall() &&
                        (m_vecMoveSpeed.MagnitudeSqr() > 0.1f ||
                         !(pEntity->GetIsTypeBuilding() || ((CPhysical *)pEntity)->m_nPhysicalFlags.bInfiniteMass)))
                        vecMoveInc += vecMoveForce;
                    else
                        vecMoveInc += vecMoveForce * 1.2f;

                    vecForce *= 0.8f;
                }
                else
                    vecMoveInc += vecMoveForce;

                CVector vecCOM = Multiply3x3(GetMatrix(), m_vecCOM);
                CVector vecTurnForce = CrossProduct(vecOffset - vecCOM, vecForce) / m_fTurnMass;
                vecTurnInc += vecTurnForce;
            }

            AudioEngine.ReportCollision(this, pEntity, colPoint.GetSurfaceTypeA(), colPoint.GetSurfaceTypeB(),
                                        colPoint.m_vecPosition, &colPoint.GetNormal(), fImpulseMagnitude / fMass,
                                        fSpeedForAudio, false, false);
            return true;
        }
        return false;
    }
}

bool CPhysical::ApplySoftCollision(CEntity *pEntity, CColPoint &colPoint, float &fImpulseMagnitude)
{
    // no `return`: a ped gets the hard collision and the soft one below as well (perhaps an original slip; the
    // CPhysical overload returns for peds)
    if (m_nPhysicalFlags.bPedPhysics)
        ApplyCollision(pEntity, colPoint, fImpulseMagnitude);

    CVector vecOffset = colPoint.m_vecPosition - GetMatrix().GetTranslate();
    CVector vecSpeed = GetSpeed(vecOffset);
    CVector vecCollisionNormal = colPoint.GetNormal();
    float SPEED_MULT = SOFTCOL_SPEED_MULT;

    if (GetIsTypeVehicle() && ((CVehicle *)this)->GetVehicleType() == VEHICLE_TYPE_MONSTERTRUCK)
    {
        float fNormComponent = DotProduct(vecCollisionNormal, GetMatrix().GetUp());
        if (fNormComponent < -0.9f)
            return false;

        if (fNormComponent < 0.0f)
        {
            vecCollisionNormal -= fNormComponent * GetMatrix().GetUp();
            vecCollisionNormal.Normalise();
        }
        else if (fNormComponent > 0.5f)
        {
            SPEED_MULT = SOFTCOL_SPEED_MULT2;
        }
    }

    float fSpeedAlongNormal = DotProduct(vecSpeed, vecCollisionNormal);

    float fTurnMass;
    CVector vecCOM = Multiply3x3(GetMatrix(), m_vecCOM);
    if (m_nPhysicalFlags.bHangingPhysics)
        vecCOM = CVector(0.0f, 0.0f, 0.0f);

    float fMass =
        1.0f / (1.0f / m_fMass + CrossProduct(vecOffset - vecCOM, vecCollisionNormal).MagnitudeSqr() / m_fTurnMass);

    if (GetIsTypeVehicle() && ((CVehicle *)this)->GetVehicleType() == VEHICLE_TYPE_CAR &&
        colPoint.GetPieceTypeA() >= COLPOINT_PIECETYPE_FRONTLEFTWHEEL &&
        colPoint.GetPieceTypeA() <= COLPOINT_PIECETYPE_REARRIGHTWHEEL)
    {
        fImpulseMagnitude = colPoint.GetDepth() * SOFTCOL_DEPTH_MULT * fMass * GRAVITY * CTimer::GetTimeStep();
        if (fSpeedAlongNormal < 0.0f)
            fImpulseMagnitude -= fSpeedAlongNormal * SOFTCOL_CARLINE_SPEED_MULT * fMass;

        float fTempNormal = DotProduct(vecCollisionNormal, GetMatrix().GetRight());
        vecCollisionNormal -= fTempNormal * 0.9f * GetMatrix().GetRight();
    }
    else
    {
        fImpulseMagnitude =
            MIN(SOFTCOL_DEPTH_MIN, colPoint.GetDepth()) * SOFTCOL_DEPTH_MULT * fMass * GRAVITY * CTimer::GetTimeStep();
        if (fSpeedAlongNormal < 0.0f)
            fImpulseMagnitude -= SPEED_MULT * fSpeedAlongNormal * fMass;
        else
        {
            fImpulseMagnitude = 0.0f;
            return false;
        }
    }

    if (fImpulseMagnitude != 0.0f)
    {
        CVector vecForce = vecCollisionNormal * fImpulseMagnitude;
        ApplyForce(vecForce, vecOffset, true);

        if (fImpulseMagnitude < 0.0f)
            fImpulseMagnitude = -fImpulseMagnitude;
        return true;
    }

    return false;
}

bool CPhysical::ApplySoftCollision(CPhysical *pPhysical, CColPoint &colPoint, float &fImpulseMagnitudeA,
                                   float &fImpulseMagnitudeB)
{
    CVector vecOffsetA;
    CVector vecOffsetB;
    CVector vecSpeedA;
    CVector vecSpeedB;
    CVector vecForceA;
    CVector vecForceB;
    float Vb, Va;
    float Va2, Vb2;
    float Vcog;
    float E;
    float Ma, Mb;
    float MassMultA, MassMultB;
    // unused (no location in the original's DWARF); the PC 1.0 build gives them the mass terms (#2432), which changes
    // Android's code and DWARF
    float TurnMassA, TurnMassB;
    bool bThisStandingOnPhysical = false;
    bool bPhysicalStandingOnThis = false;
    bool bPhysicalMovingInfiniteMass = false;

    if (pPhysical->m_nPhysicalFlags.bPedPhysics && !m_nPhysicalFlags.bDoorPhysics && !m_nPhysicalFlags.bHangingPhysics)
    {
        MassMultA = 10.0f;
        if (((CPed *)pPhysical)->m_pGroundPhysical == this)
            bPhysicalStandingOnThis = true;
    }
    else
    {
        if (m_nPhysicalFlags.bExtraHeavy)
            MassMultA = 2.0f;
        else
            MassMultA = 1.0f;
    }

    if (m_nPhysicalFlags.bPedPhysics && !pPhysical->m_nPhysicalFlags.bDoorPhysics &&
        !pPhysical->m_nPhysicalFlags.bHangingPhysics)
    {
        MassMultB = 10.0f;
        if (GetIsTypePed() && ((CPed *)this)->IsPlayer() && pPhysical->GetIsTypeVehicle() &&
            (pPhysical->GetStatus() == STATUS_ABANDONED || pPhysical->GetStatus() == STATUS_WRECKED ||
             m_nFlags.bHasHitWall))
            MassMultB = 1.0f / (MAX(pPhysical->m_fMass - 2000.0f, 0.0f) * 0.0002f + 1.0f);

        if (GetIsTypePed() && ((CPed *)this)->m_pGroundPhysical == pPhysical)
            bThisStandingOnPhysical = true;
    }
    else
    {
        if (pPhysical->m_nPhysicalFlags.bExtraHeavy)
            MassMultB = 2.0f;
        else
            MassMultB = 1.0f;
    }

    if (pPhysical->m_nPhysicalFlags.bInfiniteMass && !pPhysical->m_nPhysicalFlags.bInfiniteMassFixed)
    {
        bThisStandingOnPhysical = false;
        bPhysicalMovingInfiniteMass = true;
    }

    CVector vecCOMa = Multiply3x3(GetMatrix(), m_vecCOM);
    CVector vecCOMb = Multiply3x3(pPhysical->GetMatrix(), pPhysical->m_vecCOM);

    if (m_nPhysicalFlags.bHangingPhysics)
        vecCOMa = CVector(0.0f, 0.0f, 0.0f);

    if (pPhysical->m_nPhysicalFlags.bHangingPhysics)
        vecCOMb = CVector(0.0f, 0.0f, 0.0f);

    if (pPhysical->GetIsStatic() && !bPhysicalMovingInfiniteMass)
    {
        if (m_nPhysicalFlags.bPedPhysics)
            return ApplySoftCollision((CEntity *)pPhysical, colPoint, fImpulseMagnitudeA);

        vecOffsetA = colPoint.m_vecPosition - GetMatrix().GetTranslate();
        vecSpeedA = GetSpeed(vecOffsetA);

        float fSpeedAlongNormal = DotProduct(vecSpeedA, colPoint.GetNormal());

        if (fSpeedAlongNormal < 0.0f)
        {
            if (!pPhysical->GetIsTypeObject())
            {
                if (!pPhysical->m_nPhysicalFlags.bInfiniteMass)
                {
                    pPhysical->SetIsStatic(false);
                    CWorld::Players[CWorld::PlayerInFocus].HavocCaused += 2;
                    CStats::IncrementStat(PROPERTY_DESTROYED, CGeneral::GetRandomNumber() % PROPERTY_DESTROYED_VALUE +
                                                                  PROPERTY_DESTROYED_VALUE);
                }
            }
            else
            {
                CObject *pObject = (CObject *)pPhysical;

                float fMass =
                    1.0f / (1.0f / m_fMass +
                            CrossProduct(vecOffsetA - vecCOMa, colPoint.GetNormal()).MagnitudeSqr() / m_fTurnMass);

                if (!GetHasHitWall())
                    fSpeedAlongNormal *= 1.0f + m_fElasticity;

                fImpulseMagnitudeA = -fSpeedAlongNormal * fMass;
                fImpulseMagnitudeB = fImpulseMagnitudeA;

                if (pObject->m_nCollisionDamageEffect && fImpulseMagnitudeA > OBJECT_DAMAGE_MIN_IMPULSE)
                {
                    pObject->ObjectDamage(fImpulseMagnitudeA, &colPoint.m_vecPosition, &colPoint.GetNormal(), this,
                                          WEAPONTYPE_UNIDENTIFIED);
                    if (!pObject->m_nFlags.bUsesCollision)
                    {
                        if (!m_nPhysicalFlags.bInfiniteMass)
                        {
                            ApplyForce(0.2f * colPoint.GetNormal() * fImpulseMagnitudeA, vecOffsetA, true);
                        }

                        AudioEngine.ReportCollision(this, pPhysical, colPoint.GetSurfaceTypeA(),
                                                    colPoint.GetSurfaceTypeB(), colPoint.m_vecPosition,
                                                    &colPoint.GetNormal(), fImpulseMagnitudeA * 0.2f / fMass, 1.0f,
                                                    false, false);
                        return false;
                    }
                }

                if ((fImpulseMagnitudeA > pObject->m_pObjectInfo->m_fUprootLimit || GetIsStuck()) &&
                    !pPhysical->m_nPhysicalFlags.bInfiniteMass)
                {
                    if (CGlass::IsObjectGlass(pObject))
                        CGlass::WindowRespondsToCollision(pObject, fImpulseMagnitudeA, m_vecMoveSpeed,
                                                          colPoint.m_vecPosition, false);
                    else if (!pPhysical->m_nPhysicalFlags.bInfiniteMass)
                        pPhysical->SetIsStatic(false);

                    if (pObject->GetModelIndex() == MI_FIRE_HYDRANT && !pObject->m_nObjectFlags.bHasExploded)
                    {
                        g_fx.TriggerWaterHydrant(pObject->GetPosition());
                        pObject->m_nObjectFlags.bHasExploded = true;
                    }
                    else if ((pObject->GetModelIndex() == MI_PARKINGMETER ||
                              pObject->GetModelIndex() == MI_PARKINGMETER2) &&
                             !pObject->m_nObjectFlags.bHasExploded)
                    {
                        CPickups::CreateSomeMoney(pObject->GetPosition(), CGeneral::GetRandomNumber() % 100);
                        pObject->m_nObjectFlags.bHasExploded = true;
                    }
                    else if (pObject->GetIsTypeObject() &&
                             !CModelInfo::GetModelInfo(pObject->GetModelIndex())->AsAtomicModelInfoPtr())
                        pObject->m_nObjectFlags.bHasExploded = true;
                }
                else
                {
                    if (CGlass::IsObjectGlass(pObject))
                        CGlass::WindowRespondsToSoftCollision(pObject, fImpulseMagnitudeA);

                    vecForceA = colPoint.GetNormal() * fImpulseMagnitudeA;
                    if (GetIsTypeVehicle() && colPoint.GetNormal().z < 0.7f)
                        vecForceA.z *= 0.3f;

                    if (!m_nPhysicalFlags.bInfiniteMass)
                        ApplyForce(vecForceA, vecOffsetA, !GetIsTypeVehicle() || !CWorld::bNoMoreCollisionTorque);

                    AudioEngine.ReportCollision(this, pPhysical, colPoint.GetSurfaceTypeA(), colPoint.GetSurfaceTypeB(),
                                                colPoint.m_vecPosition, &colPoint.GetNormal(),
                                                fImpulseMagnitudeA / fMass, 1.0f, false, false);
                    return true;
                }
            }
        }

        if (pPhysical->GetIsStatic())
            return false;

        if (!pPhysical->m_nPhysicalFlags.bInfiniteMass)
            pPhysical->AddToMovingList();
    }

    if (m_nPhysicalFlags.bPedPhysics && pPhysical->m_nPhysicalFlags.bPedPhysics)
    {
        Va = DotProduct(m_vecMoveSpeed, colPoint.GetNormal());
        Vb = DotProduct(pPhysical->m_vecMoveSpeed, colPoint.GetNormal());

        Ma = m_fMass;
        Mb = pPhysical->m_fMass;

        bool bForceSecondPedResponse = false;

        if (((CPed *)this)->GetPedState() == PED_FOLLOW_PATH)
        {
            Vcog = (2.0f * Ma * Va + Mb * Vb) / (2.0f * Ma + Mb);
            bForceSecondPedResponse = true;
        }
        else
            Vcog = MIN(Vb, 0.0f);

        if (Va - Vcog < 0.0f)
        {
            E = (m_fElasticity + pPhysical->m_fElasticity) * 0.5f;

            if (GetHasHitWall())
                Va2 = Vcog;
            else
                Va2 = Vcog - E * (Va - Vcog);

            fImpulseMagnitudeA = (Va2 - Va) * Ma;

            vecSpeedA = colPoint.GetNormal() * fImpulseMagnitudeA;
            if (!m_nPhysicalFlags.bInfiniteMass)
                ApplyMoveForce(vecSpeedA);

            AudioEngine.ReportCollision(this, pPhysical, colPoint.GetSurfaceTypeA(), colPoint.GetSurfaceTypeB(),
                                        colPoint.m_vecPosition, &colPoint.GetNormal(), fImpulseMagnitudeA / Ma, 1.0f,
                                        false, false);

            if (bForceSecondPedResponse && Vb - Vcog < 0.0f)
            {
                if (pPhysical->GetHasHitWall())
                    Vb2 = Vcog;
                else
                    Vb2 = Vcog - E * (Vb - Vcog);

                fImpulseMagnitudeB = -(Vb2 - Vb) * Mb;

                vecSpeedB = colPoint.GetNormal() * -fImpulseMagnitudeB;
                if (!pPhysical->m_nPhysicalFlags.bInfiniteMass)
                    pPhysical->ApplyMoveForce(vecSpeedB);

                AudioEngine.ReportCollision(pPhysical, this, colPoint.GetSurfaceTypeB(), colPoint.GetSurfaceTypeA(),
                                            colPoint.m_vecPosition, &colPoint.GetNormal(), fImpulseMagnitudeB / Mb,
                                            1.0f, false, false);
            }
            return true;
        }
    }
    else if (m_nPhysicalFlags.bPedPhysics)
    {
        vecOffsetB = colPoint.m_vecPosition - pPhysical->GetMatrix().GetTranslate();
        vecSpeedB = pPhysical->GetSpeed(vecOffsetB);
        if (pPhysical->m_nPhysicalFlags.bUsingSpecialColModel && pPhysical->GetIsTypeVehicle() &&
            colPoint.GetSurfaceTypeB() == SURFACE_TYPE_CAR_MOVINGCOMPONENT)
            vecSpeedB += ((CVehicle *)pPhysical)->AddMovingCollisionSpeed(vecOffsetB);

        Va = DotProduct(m_vecMoveSpeed, colPoint.GetNormal());
        Vb = DotProduct(vecSpeedB, colPoint.GetNormal());

        Ma = MassMultA * m_fMass;
        Mb = 1.0f / (1.0f / (MassMultB * pPhysical->m_fMass) +
                     CrossProduct(vecOffsetB - vecCOMb, colPoint.GetNormal()).MagnitudeSqr() /
                         (MassMultB * pPhysical->m_fTurnMass));

        if (bPhysicalMovingInfiniteMass)
            Vcog = Vb;
        else
            Vcog = (Ma * Va + Mb * Vb) / (Ma + Mb);

        if (Va - Vcog < 0.0f)
        {
            E = (m_fElasticity + pPhysical->m_fElasticity) * 0.5f;

            if (GetHasHitWall())
                Va2 = Vcog;
            else
                Va2 = Vcog - E * (Va - Vcog);

            if (pPhysical->GetHasHitWall())
                Vb2 = Vcog;
            else
                Vb2 = Vcog - E * (Vb - Vcog);

            fImpulseMagnitudeA = (Va2 - Va) * Ma;
            fImpulseMagnitudeB = -(Vb2 - Vb) * Mb;

            vecForceA = colPoint.GetNormal() * (fImpulseMagnitudeA / MassMultA);
            vecForceB = colPoint.GetNormal() * -(fImpulseMagnitudeB / MassMultB);

            if (!m_nPhysicalFlags.bInfiniteMass)
            {
                if (vecForceA.z < 0.0f)
                    vecForceA.z = 0.0f;

                if (bThisStandingOnPhysical)
                {
                    vecForceA.x *= 2.0f;
                    vecForceA.y *= 2.0f;
                }

                ApplyMoveForce(vecForceA);
            }

            if (!pPhysical->m_nPhysicalFlags.bInfiniteMass && !bThisStandingOnPhysical)
                pPhysical->ApplyForce(vecForceB, vecOffsetB, true);

            AudioEngine.ReportCollision(this, pPhysical, colPoint.GetSurfaceTypeA(), colPoint.GetSurfaceTypeB(),
                                        colPoint.m_vecPosition, &colPoint.GetNormal(), fImpulseMagnitudeA / Ma, 1.0f,
                                        false, false);
            AudioEngine.ReportCollision(pPhysical, this, colPoint.GetSurfaceTypeB(), colPoint.GetSurfaceTypeA(),
                                        colPoint.m_vecPosition, &colPoint.GetNormal(), fImpulseMagnitudeB / Mb, 1.0f,
                                        false, false);
            return true;
        }
        return false;
    }
    else if (pPhysical->m_nPhysicalFlags.bPedPhysics)
    {
        vecOffsetA = colPoint.m_vecPosition - GetMatrix().GetTranslate();
        vecSpeedA = GetSpeed(vecOffsetA);
        if (m_nPhysicalFlags.bUsingSpecialColModel && GetIsTypeVehicle() &&
            colPoint.GetSurfaceTypeA() == SURFACE_TYPE_CAR_MOVINGCOMPONENT)
            vecSpeedA += ((CVehicle *)this)->AddMovingCollisionSpeed(vecOffsetA);

        Va = DotProduct(vecSpeedA, colPoint.GetNormal());
        Vb = DotProduct(pPhysical->m_vecMoveSpeed, colPoint.GetNormal());

        Ma = 1.0f /
             (1.0f / (MassMultA * m_fMass) +
              CrossProduct(vecOffsetA - vecCOMa, colPoint.GetNormal()).MagnitudeSqr() / (MassMultA * m_fTurnMass));
        Mb = MassMultB * pPhysical->m_fMass;

        Vcog = (Ma * Va + Mb * Vb) / (Ma + Mb);

        if (Va - Vcog < 0.0f)
        {
            E = (m_fElasticity + pPhysical->m_fElasticity) * 0.5f;

            if (GetHasHitWall())
                Va2 = Vcog;
            else
                Va2 = Vcog - E * (Va - Vcog);

            if (pPhysical->GetHasHitWall())
                Vb2 = Vcog;
            else
                Vb2 = Vcog - E * (Vb - Vcog);

            fImpulseMagnitudeA = (Va2 - Va) * Ma;
            fImpulseMagnitudeB = -(Vb2 - Vb) * Mb;

            vecForceA = colPoint.GetNormal() * (fImpulseMagnitudeA / MassMultA);
            vecForceB = colPoint.GetNormal() * (-fImpulseMagnitudeB / MassMultB);

            if (!m_nPhysicalFlags.bInfiniteMass && !bPhysicalStandingOnThis)
            {
                if (vecForceA.z < 0.0f)
                    vecForceA.z = 0.0f;
                ApplyForce(vecForceA, vecOffsetA, true);
            }

            if (!pPhysical->m_nPhysicalFlags.bInfiniteMass)
            {
                if (vecForceB.z < 0.0f)
                {
                    vecForceB.z = 0.0f;
                    if (CMaths::Abs(Va) < 0.01)
                        vecForceB *= 0.5f;
                }

                if (bPhysicalStandingOnThis)
                {
                    vecForceB.x *= 2.0f;
                    vecForceB.y *= 2.0f;
                }

                pPhysical->ApplyMoveForce(vecForceB);
            }

            AudioEngine.ReportCollision(this, pPhysical, colPoint.GetSurfaceTypeA(), colPoint.GetSurfaceTypeB(),
                                        colPoint.m_vecPosition, &colPoint.GetNormal(), fImpulseMagnitudeA / Ma, 1.0f,
                                        false, false);
            AudioEngine.ReportCollision(pPhysical, this, colPoint.GetSurfaceTypeB(), colPoint.GetSurfaceTypeA(),
                                        colPoint.m_vecPosition, &colPoint.GetNormal(), fImpulseMagnitudeB / Mb, 1.0f,
                                        false, false);
            return true;
        }
        return false;
    }
    else
    {
        vecOffsetA = colPoint.m_vecPosition - GetMatrix().GetTranslate();
        vecOffsetB = colPoint.m_vecPosition - pPhysical->GetMatrix().GetTranslate();

        vecSpeedA = GetSpeed(vecOffsetA);
        if (m_nPhysicalFlags.bUsingSpecialColModel && GetIsTypeVehicle() &&
            colPoint.GetSurfaceTypeA() == SURFACE_TYPE_CAR_MOVINGCOMPONENT)
            vecSpeedA += ((CVehicle *)this)->AddMovingCollisionSpeed(vecOffsetA);

        vecSpeedB = pPhysical->GetSpeed(vecOffsetB);
        if (pPhysical->m_nPhysicalFlags.bUsingSpecialColModel && pPhysical->GetIsTypeVehicle() &&
            colPoint.GetSurfaceTypeB() == SURFACE_TYPE_CAR_MOVINGCOMPONENT)
            vecSpeedB += ((CVehicle *)pPhysical)->AddMovingCollisionSpeed(vecOffsetB);

        Va = DotProduct(vecSpeedA, colPoint.GetNormal());
        Vb = DotProduct(vecSpeedB, colPoint.GetNormal());

        Ma = 1.0f /
             (1.0f / (MassMultA * m_fMass) +
              CrossProduct(vecOffsetA - vecCOMa, colPoint.GetNormal()).MagnitudeSqr() / (MassMultA * m_fTurnMass));
        Mb = 1.0f / (1.0f / (MassMultB * pPhysical->m_fMass) +
                     CrossProduct(vecOffsetB - vecCOMb, colPoint.GetNormal()).MagnitudeSqr() /
                         (MassMultB * pPhysical->m_fTurnMass));

        Vcog = (Ma * Va + Mb * Vb) / (Ma + Mb);

        if (Va - Vcog < 0.0f)
        {
            E = (m_fElasticity + pPhysical->m_fElasticity) * 0.5f;

            if (GetHasHitWall())
                Va2 = Vcog;
            else
                Va2 = Vcog - E * (Va - Vcog);

            if (pPhysical->GetHasHitWall())
                Vb2 = Vcog;
            else
                Vb2 = Vcog - E * (Vb - Vcog);

            fImpulseMagnitudeA = (Va2 - Va) * Ma;
            fImpulseMagnitudeB = -(Vb2 - Vb) * Mb;

            vecForceA = colPoint.GetNormal() * (fImpulseMagnitudeA / MassMultA);
            vecForceB = colPoint.GetNormal() * (-fImpulseMagnitudeB / MassMultB);

            if (GetIsTypeVehicle() && !GetHasHitWall())
            {
                if (colPoint.GetNormal().z < 0.7f)
                    vecForceA.z *= 0.3f;

                if (GetStatus() == STATUS_PLAYER)
                    vecOffsetA *= 0.8f;

                if (CWorld::bNoMoreCollisionTorque)
                    ApplyFrictionForce(-0.3f * vecForceA, vecOffsetA);
            }

            if (pPhysical->GetIsTypeVehicle() && !pPhysical->GetHasHitWall())
            {
                if (colPoint.GetNormal().z > -0.7f)
                    vecForceB.z *= 0.3f;

                if (pPhysical->GetStatus() == STATUS_PLAYER)
                    vecOffsetB *= 0.8f;

                if (CWorld::bNoMoreCollisionTorque)
                    pPhysical->ApplyFrictionForce(-0.3f * vecForceB, vecOffsetB);
            }

            if (!m_nPhysicalFlags.bInfiniteMass)
                ApplyForce(vecForceA, vecOffsetA, true);

            if (!pPhysical->m_nPhysicalFlags.bInfiniteMass)
            {
                // UnsetIsInSafePosition() spelled out: the original neither calls nor inlines it here
                if (pPhysical->GetIsInSafePosition())
                {
                    pPhysical->m_vecMoveSpeed *= -1.0f;
                    pPhysical->m_vecTurnSpeed *= -1.0f;
                    pPhysical->ApplySpeed();
                    pPhysical->m_vecMoveSpeed *= -1.0f;
                    pPhysical->m_vecTurnSpeed *= -1.0f;
                    pPhysical->SetIsInSafePosition(false);
                }

                pPhysical->ApplyForce(vecForceB, vecOffsetB, true);
            }

            AudioEngine.ReportCollision(this, pPhysical, colPoint.GetSurfaceTypeA(), colPoint.GetSurfaceTypeB(),
                                        colPoint.m_vecPosition, &colPoint.GetNormal(), fImpulseMagnitudeA / Ma, 1.0f,
                                        false, false);
            AudioEngine.ReportCollision(pPhysical, this, colPoint.GetSurfaceTypeB(), colPoint.GetSurfaceTypeA(),
                                        colPoint.m_vecPosition, &colPoint.GetNormal(), fImpulseMagnitudeB / Mb, 1.0f,
                                        false, false);
            return true;
        }
    }

    return false;
}

bool CPhysical::ApplySpringCollision(float fSpringStrength, CVector &vecDirection, CVector &vecOffset,
                                     float fCompressionRatio, float fSuspensionBias, float &fImpulseMagnitude)
{
    float fCompression = (1.0f - fCompressionRatio);
    if (fCompression <= 0.0f)
        return true;

    float timeStep = MIN(CTimer::GetTimeStep(), MAX_SUSPENSION_TIME_STEP);
    fImpulseMagnitude = timeStep * (fCompression * (m_fMass * GRAVITY * 2.0f * fSpringStrength)) * fSuspensionBias;

    CVector vecForce = vecDirection * -fImpulseMagnitude;
    ApplyForce(vecForce, vecOffset, true);

    return true;
}

bool CPhysical::ApplySpringCollisionAlt(float fSpringStrength, CVector &vecDirection, CVector &vecOffset,
                                        float fCompressionRatio, float fSuspensionBias, CVector &vecColNormal,
                                        float &fImpulseMagnitude)
{
    float fCompression = (1.0f - fCompressionRatio);
    if (fCompression <= 0.0f)
        return true;

    if (DotProduct(vecDirection, vecColNormal) > 0.0f)
        vecColNormal *= -1.0f;

    float timeStep = MIN(CTimer::GetTimeStep(), MAX_SUSPENSION_TIME_STEP);
    fImpulseMagnitude = timeStep * (fCompression * (m_fMass * GRAVITY * 2.0f * fSpringStrength)) * fSuspensionBias;
    if (m_nPhysicalFlags.bExtraHeavy)
        fImpulseMagnitude *= 0.75f;

    CVector vecForce = vecColNormal * fImpulseMagnitude;
    ApplyForce(vecForce, vecOffset, true);

    return true;
}

bool CPhysical::ApplySpringDampening(float fDampeningScalar, float fSpringForce, CVector &vecDirection,
                                     CVector &vecOffset, CVector &vecSpeed)
{
    float fSpeedAlongDirection = DotProduct(vecSpeed, vecDirection);
    float trueSpeed = DotProduct(GetSpeed(vecOffset), vecDirection);

    float timeStep = MIN(CTimer::GetTimeStep(), MAX_SUSPENSION_TIME_STEP);
    float fImpulseMagnitude = fDampeningScalar * timeStep;

    if (m_nPhysicalFlags.bExtraHeavy)
        fImpulseMagnitude *= 2.0f;

    if (fImpulseMagnitude > DAMPING_LIMIT_IN_FRAME)
        fImpulseMagnitude = DAMPING_LIMIT_IN_FRAME;
    else if (fImpulseMagnitude < -DAMPING_LIMIT_IN_FRAME)
        fImpulseMagnitude = -DAMPING_LIMIT_IN_FRAME;

    fImpulseMagnitude = -fSpeedAlongDirection * fImpulseMagnitude;

    if (fImpulseMagnitude > 0.0f && trueSpeed + fImpulseMagnitude > 0.0f)
    {
        if (trueSpeed < 0.0f)
            fImpulseMagnitude = -trueSpeed;
        else
            fImpulseMagnitude = 0.0f;
    }
    else if (fImpulseMagnitude < 0.0f && trueSpeed + fImpulseMagnitude < 0.0f)
    {
        if (trueSpeed > 0.0f)
            fImpulseMagnitude = -trueSpeed;
        else
            fImpulseMagnitude = 0.0f;
    }

    CVector vecCOM = Multiply3x3(GetMatrix(), m_vecCOM);
    float fMass = 1.0f / (1.0f / m_fMass + CrossProduct(vecOffset - vecCOM, vecDirection).MagnitudeSqr() / m_fTurnMass);

    fImpulseMagnitude *= fMass;
    fImpulseMagnitude = MIN(fImpulseMagnitude, CMaths::Abs(fSpringForce) * DAMPING_LIMIT_OF_SPRING_FORCE);

    ApplyForce(fImpulseMagnitude * vecDirection, vecOffset, true);
    return true;
}

bool CPhysical::ApplySpringDampeningOld(float fDampeningScalar, float fSpringForce, CVector &vecDirection,
                                        CVector &vecOffset, CVector &vecSpeed)
{
    float fSpeedAlongDirection = DotProduct(vecSpeed, vecDirection);
    float trueSpeed = DotProduct(GetSpeed(vecOffset), vecDirection);
    fSpeedAlongDirection = (fSpeedAlongDirection + trueSpeed) * 0.5f;

    float timeStep = MIN(CTimer::GetTimeStep(), MAX_SUSPENSION_TIME_STEP);
    float fImpulseMagnitude = m_fMass * (fSpeedAlongDirection * fDampeningScalar) * timeStep * -0.53f;

    if (m_nPhysicalFlags.bExtraHeavy)
        fImpulseMagnitude *= 2.0f;

    float fMagnitudeLimit = m_fTurnMass / (m_fMass * (2.0f * (vecOffset.MagnitudeSqr() + 1.0f)));
    fMagnitudeLimit = MIN(fMagnitudeLimit, 1.0f);

    float fCheckMagnitude = ABS(fImpulseMagnitude / (trueSpeed * m_fMass));
    if (fCheckMagnitude > fMagnitudeLimit)
        fImpulseMagnitude = fImpulseMagnitude * fMagnitudeLimit / fCheckMagnitude;

    CVector vecForce = vecDirection * fImpulseMagnitude;
    ApplyForce(vecForce, vecOffset, true);
    return true;
}

bool CPhysical::ApplyFriction(float fAdhesiveLimit, CColPoint &colPoint)
{
    if (m_nPhysicalFlags.bInfiniteMass)
        return false;

    if (m_nPhysicalFlags.bPedPhysics)
    {
        float fSpeedAlongNormal = DotProduct(m_vecMoveSpeed, colPoint.GetNormal());

        CVector vecSpeedAlongSurface = m_vecMoveSpeed - colPoint.GetNormal() * fSpeedAlongNormal;
        float fSpeedAlongSurface = vecSpeedAlongSurface.Magnitude();

        if (fSpeedAlongSurface > 0.0f)
        {
            CVector vecNormalAlongSurface = vecSpeedAlongSurface / fSpeedAlongSurface;

            float fImpulseMagnitude = -fSpeedAlongSurface;

            fAdhesiveLimit *= CTimer::GetTimeStep() / m_fMass;
            if (fImpulseMagnitude < -fAdhesiveLimit)
                fImpulseMagnitude = -fAdhesiveLimit;

            CVector vecForce = vecNormalAlongSurface * fImpulseMagnitude;
            vecForce.z = 0.0f;

            m_vecMoveFriction += vecForce;
            return true;
        }
        return false;
    }
    else
    {
        CVector vecOffset = colPoint.GetPosition() - GetMatrix().GetTranslate();

        CVector vecSpeed = GetSpeed(vecOffset);

        float fSpeedAlongNormal = DotProduct(vecSpeed, colPoint.GetNormal());

        CVector vecSpeedAlongSurface = vecSpeed - colPoint.GetNormal() * fSpeedAlongNormal;
        float fSpeedAlongSurface = vecSpeedAlongSurface.Magnitude();

        if (fSpeedAlongSurface > 0.0f)
        {
            CVector vecNormalAlongSurface = vecSpeedAlongSurface / fSpeedAlongSurface;

            CVector vecCOM = Multiply3x3(GetMatrix(), m_vecCOM);
            float fMass = 1.0f / (1.0f / m_fMass +
                                  CrossProduct(vecOffset - vecCOM, vecNormalAlongSurface).MagnitudeSqr() / m_fTurnMass);

            float fImpulseMagnitude = -fSpeedAlongSurface * fMass;

            if (fImpulseMagnitude < -fAdhesiveLimit)
                fImpulseMagnitude = -fAdhesiveLimit;

            CVector vecForce = vecNormalAlongSurface * fImpulseMagnitude;

            ApplyFrictionForce(vecForce, vecOffset);

            if (fSpeedAlongSurface > 0.1f)
            {
                if (g_surfaceInfos.GetFrictionEffect(colPoint.GetSurfaceTypeB()) != FRICTION_FX_NONE)
                {
                    if (g_surfaceInfos.GetFrictionEffect(colPoint.GetSurfaceTypeA()) == FRICTION_FX_SPARKS ||
                        GetIsTypeVehicle())
                    {
                        if (!(GetIsTypeVehicle() && ((CVehicle *)this)->GetVehicleType() == VEHICLE_TYPE_BMX &&
                              ((CVehicle *)this)->pDriver &&
                              CMaths::Abs(DotProduct(colPoint.GetNormal(), GetMatrix().GetRight())) < 0.8667f))
                        {
                            const float TWEAK_FRICTION_SPARK_CREATION_MOVESPEED = 0.25f;
                            CVector vecMoveSpeed =
                                fSpeedAlongSurface * TWEAK_FRICTION_SPARK_CREATION_MOVESPEED * vecNormalAlongSurface;

                            // The DWARF gives the tweak 0.25f and the code multiplies by 12.5f: folded with a factor of
                            // 50 (per frame to per second at 50 fps); the factor's spelling is ours (unconfirmed).
                            const float TWEAK_FRICTION_SPARK_MOVESPEED = 0.25f;
                            float sparkSpeed = TWEAK_FRICTION_SPARK_MOVESPEED * 50.0f * fSpeedAlongSurface;
                            CVector sparkDir = vecNormalAlongSurface;

                            const float TWEAK_FRICTION_ADD_OUTWARD_NORMAL = 0.1f;
                            sparkDir += TWEAK_FRICTION_ADD_OUTWARD_NORMAL * colPoint.GetNormal();

                            // The DWARF gives the tweak 0.1f and the sparks spread over -0.2f..0.2f: twice it either way
                            // (the factor's spelling is ours, unconfirmed).
                            const float TWEAK_FRICTION_SPARK_DIRECTION = 0.1f;
                            const int TWEAK_FRICTION_NUM_SPARKS = 8;

                            CVector vec = CrossProduct(colPoint.GetNormal(), m_vecMoveSpeed);
                            vec.Normalise();

                            for (int32 i = 0; i < TWEAK_FRICTION_NUM_SPARKS; i++)
                            {
                                CVector sparkPos = colPoint.GetPosition() + CGeneral::GetRandomNumberInRange(
                                                                                -2.0f * TWEAK_FRICTION_SPARK_DIRECTION,
                                                                                2.0f * TWEAK_FRICTION_SPARK_DIRECTION) *
                                                                                vec;

                                g_fx.AddSparks(sparkPos, sparkDir, sparkSpeed, 1, vecMoveSpeed, false, 0.1f, 1.0f);
                            }
                        }
                    }
                }
            }
        }
        else
            return false;
    }

    return true;
}

bool CPhysical::ApplyFriction(CPhysical *pPhysical, float fAdhesiveLimit, CColPoint &colPoint)
{
    if (m_nPhysicalFlags.bPedPhysics && pPhysical->m_nPhysicalFlags.bPedPhysics)
    {
        float fSpeedAlongNormalA = DotProduct(m_vecMoveSpeed, colPoint.GetNormal());
        float fSpeedAlongNormalB = DotProduct(pPhysical->m_vecMoveSpeed, colPoint.GetNormal());

        CVector vecSpeedAlongSurfaceA = m_vecMoveSpeed - colPoint.GetNormal() * fSpeedAlongNormalA;
        CVector vecSpeedAlongSurfaceB = pPhysical->m_vecMoveSpeed - colPoint.GetNormal() * fSpeedAlongNormalB;
        float Va = vecSpeedAlongSurfaceA.Magnitude();
        float Vb = vecSpeedAlongSurfaceB.Magnitude();

        CVector vecNormalAlongSurface = vecSpeedAlongSurfaceA / Va;

        float Ma = m_fMass;
        float Mb = pPhysical->m_fMass;

        float Vcog = (Ma * Va + Mb * Vb) / (Ma + Mb);

        if (Va - Vcog > 0.0f)
        {
            float fImpulseMagnitudeA = (Vcog - Va) * Ma;
            float fImpulseMagnitudeB = (Vcog - Vb) * Mb;

            fAdhesiveLimit *= CTimer::GetTimeStep();
            if (fImpulseMagnitudeA < -fAdhesiveLimit)
                fImpulseMagnitudeA = -fAdhesiveLimit;

            CVector vecForceA = vecNormalAlongSurface * fImpulseMagnitudeA;
            CVector vecForceB = vecNormalAlongSurface * fImpulseMagnitudeB;

            ApplyFrictionMoveForce(vecForceA);
            pPhysical->ApplyFrictionMoveForce(vecForceB);
            return true;
        }
        return false;
    }
    else if (m_nPhysicalFlags.bPedPhysics)
    {
        if (pPhysical->GetIsTypeVehicle())
            return false;

        CVector vecOffsetB = colPoint.GetPosition() - pPhysical->GetMatrix().GetTranslate();

        CVector vecSpeedB = pPhysical->GetSpeed(vecOffsetB);

        float fSpeedAlongNormalA = DotProduct(m_vecMoveSpeed, colPoint.GetNormal());
        float fSpeedAlongNormalB = DotProduct(vecSpeedB, colPoint.GetNormal());

        CVector vecSpeedAlongSurfaceA = m_vecMoveSpeed - colPoint.GetNormal() * fSpeedAlongNormalA;
        CVector vecSpeedAlongSurfaceB = vecSpeedB - colPoint.GetNormal() * fSpeedAlongNormalB;
        float Va = vecSpeedAlongSurfaceA.Magnitude();
        float Vb = vecSpeedAlongSurfaceB.Magnitude();

        CVector vecNormalAlongSurface = vecSpeedAlongSurfaceA / Va;

        float Ma = m_fMass;
        CVector vecCOMb = Multiply3x3(pPhysical->GetMatrix(), pPhysical->m_vecCOM);
        float Mb =
            1.0f / (1.0f / pPhysical->m_fMass +
                    CrossProduct(vecOffsetB - vecCOMb, vecNormalAlongSurface).MagnitudeSqr() / pPhysical->m_fTurnMass);

        float Vcog = (Ma * Va + Mb * Vb) / (Ma + Mb);

        if (Va - Vcog > 0.0f)
        {
            float fImpulseMagnitudeA = (Vcog - Va) * Ma;
            float fImpulseMagnitudeB = (Vcog - Vb) * Mb;

            fAdhesiveLimit *= CTimer::GetTimeStep();
            if (fImpulseMagnitudeA < -fAdhesiveLimit)
                fImpulseMagnitudeA = -fAdhesiveLimit;

            if (fImpulseMagnitudeB > fAdhesiveLimit)
                fImpulseMagnitudeB = fAdhesiveLimit;

            CVector vecForceA = vecNormalAlongSurface * fImpulseMagnitudeA;
            CVector vecForceB = vecNormalAlongSurface * fImpulseMagnitudeB;

            ApplyFrictionMoveForce(vecForceA);
            if (!pPhysical->m_nPhysicalFlags.bInfiniteMass)
                pPhysical->ApplyFrictionForce(vecForceB, vecOffsetB);
            return true;
        }
        return false;
    }
    else if (pPhysical->m_nPhysicalFlags.bPedPhysics)
    {
        if (GetIsTypeVehicle())
            return false;

        CVector vecOffsetA = colPoint.GetPosition() - GetMatrix().GetTranslate();

        CVector vecSpeedA = GetSpeed(vecOffsetA);

        float fSpeedAlongNormalA = DotProduct(vecSpeedA, colPoint.GetNormal());
        float fSpeedAlongNormalB = DotProduct(pPhysical->m_vecMoveSpeed, colPoint.GetNormal());

        CVector vecSpeedAlongSurfaceA = vecSpeedA - colPoint.GetNormal() * fSpeedAlongNormalA;
        CVector vecSpeedAlongSurfaceB = pPhysical->m_vecMoveSpeed - colPoint.GetNormal() * fSpeedAlongNormalB;
        float Va = vecSpeedAlongSurfaceA.Magnitude();
        float Vb = vecSpeedAlongSurfaceB.Magnitude();

        CVector vecNormalAlongSurface = vecSpeedAlongSurfaceA / Va;

        CVector vecCOMa = Multiply3x3(GetMatrix(), m_vecCOM);
        float Ma = 1.0f / (1.0f / m_fMass +
                           CrossProduct(vecOffsetA - vecCOMa, vecNormalAlongSurface).MagnitudeSqr() / m_fTurnMass);
        float Mb = pPhysical->m_fMass;

        float Vcog = (Ma * Va + Mb * Vb) / (Ma + Mb);

        if (Va - Vcog > 0.0f)
        {
            float fImpulseMagnitudeA = (Vcog - Va) * Ma;
            float fImpulseMagnitudeB = (Vcog - Vb) * Mb;

            fAdhesiveLimit *= CTimer::GetTimeStep();
            if (fImpulseMagnitudeA < -fAdhesiveLimit)
                fImpulseMagnitudeA = -fAdhesiveLimit;

            if (fImpulseMagnitudeB > fAdhesiveLimit)
                fImpulseMagnitudeB = fAdhesiveLimit;

            CVector vecForceA = vecNormalAlongSurface * fImpulseMagnitudeA;
            CVector vecForceB = vecNormalAlongSurface * fImpulseMagnitudeB;

            if (!m_nPhysicalFlags.bInfiniteMass)
                ApplyFrictionForce(vecForceA, vecOffsetA);
            pPhysical->ApplyFrictionMoveForce(vecForceB);
            return true;
        }
        return false;
    }
    else
    {
        CVector vecOffsetA = colPoint.GetPosition() - GetMatrix().GetTranslate();
        CVector vecOffsetB = colPoint.GetPosition() - pPhysical->GetMatrix().GetTranslate();

        CVector vecSpeedA = GetSpeed(vecOffsetA);
        CVector vecSpeedB = pPhysical->GetSpeed(vecOffsetB);

        float fSpeedAlongNormalA = DotProduct(vecSpeedA, colPoint.GetNormal());
        float fSpeedAlongNormalB = DotProduct(vecSpeedB, colPoint.GetNormal());

        // Function-scope statics, as in the DWARF (folded away, so with no location). TEST_FRICTION_SIDE_LIMIT_SPEED is
        // unused, so its value is unknown.
        // The DOTPROD bound is the float 0x3e10cb2a, one ulp above the nearest float to 0.1414 (so perhaps written as
        // a product such as 1.414f * 0.1f); the literal below gives those bits.
        static float TEST_FRICTION_SIDE_LIMIT_MULT = 0.05f;
        static float TEST_FRICTION_SIDE_LIMIT_DOTPROD = 0.14140001f;
        static float TEST_FRICTION_SIDE_LIMIT_SPEED;
        if (CMaths::Abs(fSpeedAlongNormalA) < TEST_FRICTION_SIDE_LIMIT_DOTPROD)
            fAdhesiveLimit *= TEST_FRICTION_SIDE_LIMIT_MULT;

        CVector vecSpeedAlongSurfaceA = vecSpeedA - colPoint.GetNormal() * fSpeedAlongNormalA;
        CVector vecSpeedAlongSurfaceB = vecSpeedB - colPoint.GetNormal() * fSpeedAlongNormalB;
        float Va = vecSpeedAlongSurfaceA.Magnitude();
        float Vb = vecSpeedAlongSurfaceB.Magnitude();

        CVector vecNormalAlongSurface = vecSpeedAlongSurfaceA / Va;

        CVector vecCOMa = Multiply3x3(GetMatrix(), m_vecCOM);
        float Ma = 1.0f / (1.0f / m_fMass +
                           CrossProduct(vecOffsetA - vecCOMa, vecNormalAlongSurface).MagnitudeSqr() / m_fTurnMass);

        CVector vecCOMb = Multiply3x3(pPhysical->GetMatrix(), pPhysical->m_vecCOM);
        float Mb =
            1.0f / (1.0f / pPhysical->m_fMass +
                    CrossProduct(vecOffsetB - vecCOMb, vecNormalAlongSurface).MagnitudeSqr() / pPhysical->m_fTurnMass);

        float Vcog = (Ma * Va + Mb * Vb) / (Ma + Mb);

        if (Va - Vcog > 0.0f)
        {
            float fImpulseMagnitudeA = (Vcog - Va) * Ma;
            float fImpulseMagnitudeB = (Vcog - Vb) * Mb;

            if (fImpulseMagnitudeA < -fAdhesiveLimit)
                fImpulseMagnitudeA = -fAdhesiveLimit;

            if (fImpulseMagnitudeB > fAdhesiveLimit)
                fImpulseMagnitudeB = fAdhesiveLimit;

            CVector vecForceA = vecNormalAlongSurface * fImpulseMagnitudeA;
            CVector vecForceB = vecNormalAlongSurface * fImpulseMagnitudeB;

            if (!m_nPhysicalFlags.bInfiniteMass)
                ApplyFrictionForce(vecForceA, vecOffsetA);
            if (!pPhysical->m_nPhysicalFlags.bInfiniteMass)
                pPhysical->ApplyFrictionForce(vecForceB, vecOffsetB);
            return true;
        }
        return false;
    }

    return false;
}

bool CPhysical::ProcessCollisionSectorList(Int32 x, Int32 y)
{
    static CColPoint aColPoints[32];
    int32 count = 4;
    float fImpulseMagnitudeA = -1.0f, fImpulseMagnitudeB = -1.0f;
    Int32 nNoOfCollisions, nNoOfSoftCollisions, i = 0;
    CPtrList *pList = NULL;
    bool bSkipTest = false;
    bool bSwitchOffCol = false;
    bool bForceBuildingCol = false;
    bool bIsTouching = true;
    bool bReturnTrueAtEnd = false;
    bool bForceSoftCollision = false;

    CVector centre;

    float radius = GetBoundRadius();

    GetBoundCentre(centre);

    CSector &sector = CWorld::GetSector(x, y);
    CRepeatSector &rsector = CWorld::GetRepeatSector(x, y);

    while (count--)
    {
        switch (count)
        {
        case 3:
            pList = &sector.GetOverlapBuildingPtrList();
            break;
        case 2:
            pList = &rsector.GetOverlapVehiclePtrList();
            break;
        case 1:
            pList = &rsector.GetOverlapObjectPtrList();
            break;
        case 0:
            pList = &rsector.GetOverlapPedPtrList();
            break;
        default:
            pList = NULL;
            break;
        }

        CPtrNode *pNode = pList->GetHeadPtr();
        while (pNode)
        {
            CEntity *pEntity = (CEntity *)pNode->GetPtr();
            pNode = pNode->GetNextPtr();
            bIsTouching = true;

            if (pEntity->GetUsesCollision() && pEntity != this &&
                pEntity->GetScanCode() != CWorld::GetCurrentScanCode() &&
                (bIsTouching = pEntity->GetIsTouching(centre, radius)))
            {
                bSkipTest = false;
                bSwitchOffCol = false;
                bForceBuildingCol = false;
                bForceSoftCollision = false;
                m_nPhysicalFlags.bSkipLineCol = false;

                if (pEntity->GetIsTypeBuilding())
                {
                    bSwitchOffCol = false;
                    if (m_nPhysicalFlags.bHangingPhysics && GetIsStuck())
                        bForceSoftCollision = true;

                    if (m_nPhysicalFlags.bInfiniteMass &&
                        (!GetIsTypeVehicle() || ((CVehicle *)this)->GetVehicleType() == VEHICLE_TYPE_TRAIN))
                        bSkipTest = true;
                    else if (m_pAttachToEntity && m_pAttachToEntity->GetIsPhysical() &&
                             ((CPhysical *)m_pAttachToEntity)->m_nPhysicalFlags.bInfiniteMass)
                        bSkipTest = true;
                    else if (m_pNOCollisionVehicle == pEntity)
                        bSkipTest = true;
                    else if (m_nPhysicalFlags.bPoolBallPhysics && !m_nPhysicalFlags.bDoGravity)
                        bSkipTest = true;
                    else if (m_nPhysicalFlags.bFlyer && GetStatus() != STATUS_PLAYER &&
                             GetStatus() != STATUS_PLAYER_REMOTE && pEntity->DoesNotCollideWithFlyers())
                        bSkipTest = true;
                }
                else
                    SpecialEntityPreCollisionStuff((CPhysical *)pEntity, false, bSkipTest, bSwitchOffCol,
                                                   bForceBuildingCol, bForceSoftCollision);

                if (!GetUsesCollision() || bSwitchOffCol || bSkipTest)
                {
                    pEntity->SetScanCode(CWorld::GetCurrentScanCode());
                    if (!bSkipTest)
                    {
                        nNoOfCollisions = ProcessEntityCollision(pEntity, aColPoints);
                        if (m_nPhysicalFlags.bForceHitReturnFalse && !bSwitchOffCol && nNoOfCollisions > 0)
                            return true;
                        else if (nNoOfCollisions == 0 && m_pNOCollisionVehicle == pEntity && FindPlayerPed(-1) == this)
                            m_pNOCollisionVehicle = NULL;
                    }
                }
                else if (pEntity->GetIsTypeBuilding() || ((CPhysical *)pEntity)->m_nPhysicalFlags.bInfiniteMassFixed ||
                         bForceBuildingCol)
                {
                    pEntity->SetScanCode(CWorld::GetCurrentScanCode());

                    nNoOfCollisions = ProcessEntityCollision(pEntity, aColPoints);

                    if (nNoOfCollisions > 0)
                    {
                        uint8 nDone = 0;
                        float fMaxImpulse = 0.0f;
                        CVector vecMoveSpeedIncrement(0.0f, 0.0f, 0.0f);
                        CVector vecTurnSpeedIncrement(0.0f, 0.0f, 0.0f);

                        if (GetHasContacted())
                        {
                            for (i = 0; i < nNoOfCollisions; i++)
                            {
                                if (bForceSoftCollision ||
                                    (aColPoints[i].GetPieceTypeA() >= COLPOINT_PIECETYPE_FRONTLEFTWHEEL &&
                                     aColPoints[i].GetPieceTypeA() <= COLPOINT_PIECETYPE_REARRIGHTWHEEL))
                                {
                                    ApplySoftCollision(pEntity, aColPoints[i], fImpulseMagnitudeA);
                                }
                                else if (ApplyCollisionAlt(pEntity, aColPoints[i], fImpulseMagnitudeA,
                                                           vecMoveSpeedIncrement, vecTurnSpeedIncrement))
                                {
                                    nDone++;
                                    if (fImpulseMagnitudeA > fMaxImpulse)
                                        fMaxImpulse = fImpulseMagnitudeA;

                                    if (!(GetIsTypeVehicle() &&
                                          ((CVehicle *)this)->GetBaseVehicleType() == VEHICLE_TYPE_BOAT &&
                                          aColPoints[i].GetSurfaceTypeB() == SURFACE_TYPE_WOOD_SOLID))
                                        SetDamagedPieceRecord(fImpulseMagnitudeA, pEntity, aColPoints[i], 1.0f);
                                }
                            }
                        }
                        else
                        {
                            for (i = 0; i < nNoOfCollisions; i++)
                            {
                                if (bForceSoftCollision ||
                                    (aColPoints[i].GetPieceTypeA() >= COLPOINT_PIECETYPE_FRONTLEFTWHEEL &&
                                     aColPoints[i].GetPieceTypeA() <= COLPOINT_PIECETYPE_REARRIGHTWHEEL))
                                {
                                    if (ApplySoftCollision(pEntity, aColPoints[i], fImpulseMagnitudeA))
                                    {
                                        if (aColPoints[i].GetSurfaceTypeA() != SURFACE_TYPE_WHEELBASE ||
                                            aColPoints[i].GetSurfaceTypeB() != SURFACE_TYPE_WHEELBASE)
                                        {
                                            float fAdhesiveLimit = g_surfaceInfos.GetAdhesiveLimit(aColPoints[i]);

                                            if (ApplyFriction(fAdhesiveLimit, aColPoints[i]))
                                                SetHasContacted(true);
                                        }
                                    }
                                }
                                else if (ApplyCollisionAlt(pEntity, aColPoints[i], fImpulseMagnitudeA,
                                                           vecMoveSpeedIncrement, vecTurnSpeedIncrement))
                                {
                                    nDone++;
                                    if (fImpulseMagnitudeA > fMaxImpulse)
                                        fMaxImpulse = fImpulseMagnitudeA;

                                    float fAdhesiveLimit =
                                        g_surfaceInfos.GetAdhesiveLimit(aColPoints[i]) / nNoOfCollisions;

                                    if (GetIsTypeVehicle())
                                    {
                                        if (((CVehicle *)this)->GetBaseVehicleType() == VEHICLE_TYPE_BOAT &&
                                            aColPoints[i].GetSurfaceTypeB() == SURFACE_TYPE_WOOD_SOLID)
                                            fAdhesiveLimit = 0.0f;
                                        else
                                            SetDamagedPieceRecord(fImpulseMagnitudeA, pEntity, aColPoints[i], 1.0f);

                                        if (GetModelIndex() == MODEL_RCBANDIT)
                                            fAdhesiveLimit *= 0.2f;
                                        else if (((CVehicle *)this)->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
                                        {
                                            if (aColPoints[i].m_vecNormal.z > 0.6f)
                                            {
                                                if (g_surfaceInfos.GetAdhesionGroup(aColPoints[i].GetSurfaceTypeB()) ==
                                                        ADHESION_GROUP_LOOSE ||
                                                    g_surfaceInfos.GetAdhesionGroup(aColPoints[i].GetSurfaceTypeB()) ==
                                                        ADHESION_GROUP_SAND)
                                                    fAdhesiveLimit *= 3.0f;
                                            }
                                            else
                                                fAdhesiveLimit = 0.0f;
                                        }
                                        else if (((CVehicle *)this)->GetVehicleType() == VEHICLE_TYPE_TRAIN)
                                            ;
                                        else if (GetStatus() == STATUS_WRECKED)
                                            fAdhesiveLimit *= 3.0f;
                                        else if (GetMatrix().GetUp().z > 0.3f &&
                                                 m_vecMoveSpeed.MagnitudeSqr() < PHYSICAL_CAR_FRICTION_SPEED_LIMSQR &&
                                                 m_vecTurnSpeed.MagnitudeSqr() < PHYSICAL_CAR_FRICTION_TURN_LIMSQR)
                                            fAdhesiveLimit = 0.0f;
                                        else if (GetStatus() == STATUS_ABANDONED ||
                                                 DotProduct(aColPoints[i].m_vecNormal, GetMatrix().GetUp()) < 0.707f)
                                            fAdhesiveLimit *= PHYSICAL_CAR_FRICTION_MULT * fImpulseMagnitudeA / m_fMass;

                                        if (GetIsTypeVehicle() &&
                                            ((CVehicle *)this)->GetVehicleType() == VEHICLE_TYPE_TRAIN)
                                            fAdhesiveLimit *= 2.0f;

                                        if (ApplyFriction(fAdhesiveLimit, aColPoints[i]))
                                            SetHasContacted(true);
                                    }
                                    else
                                    {
                                        fAdhesiveLimit *= PHYSICAL_CAR_FRICTION_MULT * fImpulseMagnitudeA;

                                        SetDamagedPieceRecord(fImpulseMagnitudeA, pEntity, aColPoints[i], 1.0f);

                                        if (ApplyFriction(fAdhesiveLimit, aColPoints[i]))
                                            SetHasContacted(true);
                                    }
                                }
                            }
                        }

                        if (nDone)
                        {
                            m_vecMoveSpeed += vecMoveSpeedIncrement / (float)nDone;
                            m_vecTurnSpeed += vecTurnSpeedIncrement / (float)nDone;

                            if (!CWorld::bNoMoreCollisionTorque && TreatAsPlayerForCollisions() &&
                                m_info.nType == ENTITY_TYPE_VEHICLE && ABS(m_vecMoveSpeed.x) > 0.2f &&
                                ABS(m_vecMoveSpeed.y) > 0.2f && !m_nPhysicalFlags.bIsInWater)
                            {
                                m_vecMoveFriction.x += -0.3f * vecMoveSpeedIncrement.x / nNoOfCollisions;
                                m_vecMoveFriction.y += -0.3f * vecMoveSpeedIncrement.y / nNoOfCollisions;
                                m_vecTurnFriction += -0.3f * vecTurnSpeedIncrement / nNoOfCollisions;
                            }

                            if (pEntity->GetIsTypeObject() && ((CObject *)pEntity)->m_nCollisionDamageEffect &&
                                fMaxImpulse > 20.0f)
                                ((CObject *)pEntity)
                                    ->ObjectDamage(fMaxImpulse, &aColPoints[0].m_vecPosition,
                                                   &aColPoints[0].m_vecNormal, this, WEAPONTYPE_UNIDENTIFIED);

                            if (CWorld::bSecondShift)
                                bReturnTrueAtEnd = true;
                            else
                                return true;
                        }
                    }
                }
                else
                {
                    pEntity->SetScanCode(CWorld::GetCurrentScanCode());

                    nNoOfCollisions = ProcessEntityCollision(pEntity, aColPoints);

                    CPhysical *pPhysical = (CPhysical *)pEntity;

                    if (nNoOfCollisions > 0)
                    {
                        bool bDone = false;
                        float fMaxImpulseA = 0.0f;
                        float fMaxImpulseB = 0.0f;

                        nNoOfSoftCollisions = 0;

                        if (GetHasContacted() && pEntity->GetHasContacted())
                        {
                            for (i = 0; i < nNoOfCollisions; i++)
                            {
                                if (bForceSoftCollision ||
                                    (aColPoints[i].GetPieceTypeA() >= COLPOINT_PIECETYPE_FRONTLEFTWHEEL &&
                                     aColPoints[i].GetPieceTypeA() <= COLPOINT_PIECETYPE_REARRIGHTWHEEL) ||
                                    (aColPoints[i].GetPieceTypeB() >= COLPOINT_PIECETYPE_FRONTLEFTWHEEL &&
                                     aColPoints[i].GetPieceTypeB() <= COLPOINT_PIECETYPE_REARRIGHTWHEEL))
                                {
                                    nNoOfSoftCollisions++;
                                    ApplySoftCollision(pPhysical, aColPoints[i], fImpulseMagnitudeA,
                                                       fImpulseMagnitudeB);
                                    if (aColPoints[i].GetPieceTypeB() >= COLPOINT_PIECETYPE_FRONTLEFTWHEEL &&
                                        aColPoints[i].GetPieceTypeB() <= COLPOINT_PIECETYPE_REARRIGHTWHEEL)
                                        pPhysical->SetDamagedPieceRecord(fImpulseMagnitudeB, this, aColPoints[i],
                                                                         -1.0f);
                                }
                                else if (ApplyCollision(pPhysical, aColPoints[i], fImpulseMagnitudeA,
                                                        fImpulseMagnitudeB))
                                {
                                    bDone = true;
                                    if (fImpulseMagnitudeA > fMaxImpulseA)
                                        fMaxImpulseA = fImpulseMagnitudeA;
                                    if (fImpulseMagnitudeB > fMaxImpulseB)
                                        fMaxImpulseB = fImpulseMagnitudeB;

                                    SetDamagedPieceRecord(fImpulseMagnitudeA, pEntity, aColPoints[i], 1.0f);
                                    pPhysical->SetDamagedPieceRecord(fImpulseMagnitudeB, this, aColPoints[i], -1.0f);
                                }
                            }
                        }
                        else if (GetHasContacted())
                        {
                            CVector vecOldMoveFriction = m_vecMoveFriction;
                            CVector vecOldTurnFriction = m_vecTurnFriction;

                            SetHasContacted(false);
                            m_vecMoveFriction = CVector(0.0f, 0.0f, 0.0f);
                            m_vecTurnFriction = CVector(0.0f, 0.0f, 0.0f);

                            for (i = 0; i < nNoOfCollisions; i++)
                            {
                                if (bForceSoftCollision ||
                                    (aColPoints[i].GetPieceTypeA() >= COLPOINT_PIECETYPE_FRONTLEFTWHEEL &&
                                     aColPoints[i].GetPieceTypeA() <= COLPOINT_PIECETYPE_REARRIGHTWHEEL) ||
                                    (aColPoints[i].GetPieceTypeB() >= COLPOINT_PIECETYPE_FRONTLEFTWHEEL &&
                                     aColPoints[i].GetPieceTypeB() <= COLPOINT_PIECETYPE_REARRIGHTWHEEL))
                                {
                                    nNoOfSoftCollisions++;
                                    ApplySoftCollision(pPhysical, aColPoints[i], fImpulseMagnitudeA,
                                                       fImpulseMagnitudeB);
                                    if (aColPoints[i].GetPieceTypeB() >= COLPOINT_PIECETYPE_FRONTLEFTWHEEL &&
                                        aColPoints[i].GetPieceTypeB() <= COLPOINT_PIECETYPE_REARRIGHTWHEEL)
                                        pPhysical->SetDamagedPieceRecord(fImpulseMagnitudeB, this, aColPoints[i],
                                                                         -1.0f);
                                }
                                else if (ApplyCollision(pPhysical, aColPoints[i], fImpulseMagnitudeA,
                                                        fImpulseMagnitudeB))
                                {
                                    bDone = true;
                                    if (fImpulseMagnitudeA > fMaxImpulseA)
                                        fMaxImpulseA = fImpulseMagnitudeA;
                                    if (fImpulseMagnitudeB > fMaxImpulseB)
                                        fMaxImpulseB = fImpulseMagnitudeB;

                                    SetDamagedPieceRecord(fImpulseMagnitudeA, pEntity, aColPoints[i], 1.0f);
                                    pPhysical->SetDamagedPieceRecord(fImpulseMagnitudeB, this, aColPoints[i], -1.0f);

                                    float fAdhesiveLimit =
                                        g_surfaceInfos.GetAdhesiveLimit(aColPoints[i]) / nNoOfCollisions;

                                    if (GetIsTypeVehicle() && pEntity->GetIsTypeVehicle() &&
                                        (m_vecMoveSpeed.MagnitudeSqr() > PHYSICAL_CAR_FRICTION_SPEED_LIMSQR ||
                                         m_vecTurnSpeed.MagnitudeSqr() > PHYSICAL_CAR_FRICTION_TURN_LIMSQR))
                                        fAdhesiveLimit *= PHYSICAL_CARCAR_FRICTION_MULT * fImpulseMagnitudeA;

                                    if (pEntity->GetIsStatic())
                                    {
                                        if (ApplyFriction(fAdhesiveLimit, aColPoints[i]))
                                            SetHasContacted(true);
                                    }
                                    else if (ApplyFriction(pPhysical, fAdhesiveLimit, aColPoints[i]))
                                    {
                                        SetHasContacted(true);
                                        pEntity->SetHasContacted(true);
                                    }
                                }
                            }

                            if (!GetHasContacted())
                            {
                                SetHasContacted(true);
                                m_vecMoveFriction = vecOldMoveFriction;
                                m_vecTurnFriction = vecOldTurnFriction;
                            }
                        }
                        else if (pEntity->GetHasContacted())
                        {
                            CVector vecOldMoveFriction = pPhysical->m_vecMoveFriction;
                            CVector vecOldTurnFriction = pPhysical->m_vecTurnFriction;

                            pEntity->SetHasContacted(false);
                            pPhysical->m_vecMoveFriction = CVector(0.0f, 0.0f, 0.0f);
                            pPhysical->m_vecTurnFriction = CVector(0.0f, 0.0f, 0.0f);

                            for (i = 0; i < nNoOfCollisions; i++)
                            {
                                if (bForceSoftCollision ||
                                    (aColPoints[i].GetPieceTypeA() >= COLPOINT_PIECETYPE_FRONTLEFTWHEEL &&
                                     aColPoints[i].GetPieceTypeA() <= COLPOINT_PIECETYPE_REARRIGHTWHEEL) ||
                                    (aColPoints[i].GetPieceTypeB() >= COLPOINT_PIECETYPE_FRONTLEFTWHEEL &&
                                     aColPoints[i].GetPieceTypeB() <= COLPOINT_PIECETYPE_REARRIGHTWHEEL))
                                {
                                    nNoOfSoftCollisions++;
                                    ApplySoftCollision(pPhysical, aColPoints[i], fImpulseMagnitudeA,
                                                       fImpulseMagnitudeB);
                                    if (aColPoints[i].GetPieceTypeB() >= COLPOINT_PIECETYPE_FRONTLEFTWHEEL &&
                                        aColPoints[i].GetPieceTypeB() <= COLPOINT_PIECETYPE_REARRIGHTWHEEL)
                                        pPhysical->SetDamagedPieceRecord(fImpulseMagnitudeB, this, aColPoints[i],
                                                                         -1.0f);
                                }
                                else if (ApplyCollision(pPhysical, aColPoints[i], fImpulseMagnitudeA,
                                                        fImpulseMagnitudeB))
                                {
                                    bDone = true;
                                    if (fImpulseMagnitudeA > fMaxImpulseA)
                                        fMaxImpulseA = fImpulseMagnitudeA;
                                    if (fImpulseMagnitudeB > fMaxImpulseB)
                                        fMaxImpulseB = fImpulseMagnitudeB;

                                    SetDamagedPieceRecord(fImpulseMagnitudeA, pEntity, aColPoints[i], 1.0f);
                                    pPhysical->SetDamagedPieceRecord(fImpulseMagnitudeB, this, aColPoints[i], -1.0f);

                                    float fAdhesiveLimit =
                                        g_surfaceInfos.GetAdhesiveLimit(aColPoints[i]) / nNoOfCollisions;

                                    if (GetIsTypeVehicle() && pEntity->GetIsTypeVehicle() &&
                                        (m_vecMoveSpeed.MagnitudeSqr() > PHYSICAL_CAR_FRICTION_SPEED_LIMSQR ||
                                         m_vecTurnSpeed.MagnitudeSqr() > PHYSICAL_CAR_FRICTION_TURN_LIMSQR))
                                        fAdhesiveLimit *= PHYSICAL_CARCAR_FRICTION_MULT * fImpulseMagnitudeA;

                                    if (pEntity->GetIsStatic())
                                    {
                                        if (ApplyFriction(fAdhesiveLimit, aColPoints[i]))
                                            SetHasContacted(true);
                                    }
                                    else if (ApplyFriction(pPhysical, fAdhesiveLimit, aColPoints[i]))
                                    {
                                        SetHasContacted(true);
                                        pEntity->SetHasContacted(true);
                                    }
                                }
                            }

                            if (!pEntity->GetHasContacted())
                            {
                                pEntity->SetHasContacted(true);
                                pPhysical->m_vecMoveFriction = vecOldMoveFriction;
                                pPhysical->m_vecTurnFriction = vecOldTurnFriction;
                            }
                        }
                        else
                        {
                            for (i = 0; i < nNoOfCollisions; i++)
                            {
                                if (bForceSoftCollision ||
                                    (aColPoints[i].GetPieceTypeA() >= COLPOINT_PIECETYPE_FRONTLEFTWHEEL &&
                                     aColPoints[i].GetPieceTypeA() <= COLPOINT_PIECETYPE_REARRIGHTWHEEL))
                                {
                                    nNoOfSoftCollisions++;
                                    ApplySoftCollision(pPhysical, aColPoints[i], fImpulseMagnitudeA,
                                                       fImpulseMagnitudeB);
                                    if (aColPoints[i].GetPieceTypeB() >= COLPOINT_PIECETYPE_FRONTLEFTWHEEL &&
                                        aColPoints[i].GetPieceTypeB() <= COLPOINT_PIECETYPE_REARRIGHTWHEEL)
                                        pPhysical->SetDamagedPieceRecord(fImpulseMagnitudeB, this, aColPoints[i],
                                                                         -1.0f);
                                }
                                else if (ApplyCollision(pPhysical, aColPoints[i], fImpulseMagnitudeA,
                                                        fImpulseMagnitudeB))
                                {
                                    bDone = true;
                                    if (fImpulseMagnitudeA > fMaxImpulseA)
                                        fMaxImpulseA = fImpulseMagnitudeA;
                                    if (fImpulseMagnitudeB > fMaxImpulseB)
                                        fMaxImpulseB = fImpulseMagnitudeB;

                                    SetDamagedPieceRecord(fImpulseMagnitudeA, pEntity, aColPoints[i], 1.0f);
                                    pPhysical->SetDamagedPieceRecord(fImpulseMagnitudeB, this, aColPoints[i], -1.0f);

                                    float fAdhesiveLimit =
                                        g_surfaceInfos.GetAdhesiveLimit(aColPoints[i]) / nNoOfCollisions;

                                    if (GetIsTypeVehicle() && pEntity->GetIsTypeVehicle() &&
                                        (m_vecMoveSpeed.MagnitudeSqr() > PHYSICAL_CAR_FRICTION_SPEED_LIMSQR ||
                                         m_vecTurnSpeed.MagnitudeSqr() > PHYSICAL_CAR_FRICTION_TURN_LIMSQR))
                                        fAdhesiveLimit *= PHYSICAL_CARCAR_FRICTION_MULT * fImpulseMagnitudeA;

                                    if (pEntity->GetIsStatic())
                                    {
                                        if (ApplyFriction(fAdhesiveLimit, aColPoints[i]))
                                            SetHasContacted(true);
                                    }
                                    else if (ApplyFriction(pPhysical, fAdhesiveLimit, aColPoints[i]))
                                    {
                                        SetHasContacted(true);
                                        pEntity->SetHasContacted(true);
                                    }
                                }
                            }
                        }

                        if (pEntity->GetIsTypePed() && GetIsTypeVehicle() &&
                            (!((CPed *)pEntity)->IsPlayer() ||
                             (pEntity->m_nFlags.bHasHitWall && m_vecMoveSpeed.MagnitudeSqr() > 0.05f * 0.05f)))

                            ((CPed *)pEntity)->KillPedWithCar((CVehicle *)this, fMaxImpulseB, false);
                        else if (GetIsTypePed() && pEntity->GetIsTypeVehicle() &&
                                 ((CVehicle *)pEntity)->GetVehicleType() == VEHICLE_TYPE_TRAIN &&
                                 (DotProduct(pPhysical->m_vecMoveSpeed, m_vecDamageNormal) > 0.2f ||
                                  (((CPed *)this)->m_nPedFlags.bFallenDown &&
                                   pPhysical->m_vecMoveSpeed.MagnitudeSqr() > 0.0005f)))
                            ((CPed *)this)->KillPedWithCar((CVehicle *)pEntity, 2.0f * fMaxImpulseA, false);
                        else if (pEntity->GetIsTypeObject() && pEntity->GetUsesCollision() && GetIsTypeVehicle())
                        {
                            if (((CObject *)pPhysical)->m_nCollisionDamageEffect && fMaxImpulseB > 20.0f)
                                ((CObject *)pPhysical)
                                    ->ObjectDamage(fMaxImpulseB, &aColPoints[0].m_vecPosition,
                                                   &aColPoints[0].m_vecNormal, this, WEAPONTYPE_RUNOVERBYCAR);
                            else if (((CObject *)pPhysical)->m_nCollisionDamageEffect >= D_EFFECT_SMASH_COMPLETELY)
                            {
                                // a car on top of the object smashes it. Here and below, vecCentre is the bounding
                                // box's size (max - min), not its centre (an original slip, unconfirmed)
                                CMatrix matInv;
                                CVector vecCentre =
                                    CModelInfo::GetModelInfo(pEntity->m_nModelIndex)
                                        ->GetBoundingBox()
                                        .GetBoundBoxMax() -
                                    CModelInfo::GetModelInfo(pEntity->m_nModelIndex)->GetBoundingBox().GetBoundBoxMin();
                                vecCentre = pPhysical->GetMatrix() * vecCentre;
                                if (GetPosition().z > vecCentre.z)
                                    ((CObject *)pEntity)
                                        ->ObjectDamage(50.0f, &aColPoints[0].m_vecPosition, &aColPoints[0].m_vecNormal,
                                                       this, WEAPONTYPE_RUNOVERBYCAR);
                                else
                                {
                                    matInv = Invert(GetMatrix(), matInv);
                                    if ((matInv * vecCentre).z < 0.0f)
                                        ((CObject *)pEntity)
                                            ->ObjectDamage(50.0f, &aColPoints[0].m_vecPosition,
                                                           &aColPoints[0].m_vecNormal, this, WEAPONTYPE_RUNOVERBYCAR);
                                }
                            }
                        }
                        else if (GetIsTypeObject() && GetUsesCollision() && pEntity->GetIsTypeVehicle())
                        {
                            if (((CObject *)this)->m_nCollisionDamageEffect && fMaxImpulseB > 20.0f)
                                ((CObject *)this)
                                    ->ObjectDamage(fMaxImpulseB, &aColPoints[0].m_vecPosition,
                                                   &aColPoints[0].m_vecNormal, pEntity, WEAPONTYPE_RUNOVERBYCAR);
                            // original bug: pPhysical is the vehicle here (this is the object), read as a CObject
                            else if (((CObject *)pPhysical)->m_nCollisionDamageEffect >= D_EFFECT_SMASH_COMPLETELY)
                            {
                                CMatrix matInv;
                                CVector vecCentre =
                                    CModelInfo::GetModelInfo(m_nModelIndex)->GetBoundingBox().GetBoundBoxMax() -
                                    CModelInfo::GetModelInfo(m_nModelIndex)->GetBoundingBox().GetBoundBoxMin();
                                vecCentre = GetMatrix() * vecCentre;
                                if (vecCentre.z < pEntity->GetPosition().z)
                                    ((CObject *)this)
                                        ->ObjectDamage(50.0f, &aColPoints[0].m_vecPosition, &aColPoints[0].m_vecNormal,
                                                       pEntity, WEAPONTYPE_RUNOVERBYCAR);
                                else
                                {
                                    matInv = Invert(pPhysical->GetMatrix(), matInv);
                                    if ((matInv * vecCentre).z < 0.0f)
                                        ((CObject *)this)
                                            ->ObjectDamage(50.0f, &aColPoints[0].m_vecPosition,
                                                           &aColPoints[0].m_vecNormal, pEntity,
                                                           WEAPONTYPE_RUNOVERBYCAR);
                                }
                            }
                        }

                        if (pEntity->GetStatus() == STATUS_SIMPLE)
                        {
                            pEntity->SetStatus(STATUS_PHYSICS);
                            if (pEntity->GetIsTypeVehicle())
                                CCarCtrl::SwitchVehicleToRealPhysics((CVehicle *)pEntity);
                        }

                        if (CWorld::bSecondShift)
                            bReturnTrueAtEnd = true;
                        else if (nNoOfCollisions > nNoOfSoftCollisions)
                            return true;
                    }
                }
            }
            else if (!bIsTouching)
            {
                if (m_pNOCollisionVehicle == pEntity && m_pAttachToEntity != pEntity)
                    m_pNOCollisionVehicle = NULL;
                if (pEntity->GetIsPhysical() && ((CPhysical *)pEntity)->m_pNOCollisionVehicle == this &&
                    ((CPhysical *)pEntity)->m_pAttachToEntity != this)
                    ((CPhysical *)pEntity)->m_pNOCollisionVehicle = NULL;
            }
        }
    }

    return bReturnTrueAtEnd;
}

bool CPhysical::ProcessShiftSectorList(Int32 x, Int32 y)
{
    CColPoint aColPoints[32];
    int32 count = 4;
    CVector vecShiftIncrement;
    CPtrList *pList = NULL;
    bool bApplyShift = false;
    bool bSkipTest = false;
    bool bSwitchOffCol = false;
    bool bTreatAsBuilding = false;

    bool bForceSoftCollision = false;
    bool bForceBuildingCol = false;

    CVector vecAveNormal(0.0f, 0.0f, 0.0f);
    uint32 nNumNormals = 0;
    float fDeepestCol = 0.0f;

    CEntity *pBoatToRedoProcessEntityCol = NULL;

    CVector centre;

    float radius = GetBoundRadius();

    GetBoundCentre(centre);

    CSector &sector = CWorld::GetSector(x, y);
    CRepeatSector &rsector = CWorld::GetRepeatSector(x, y);

    while (count--)
    {
        switch (count)
        {
        case 0:
            pList = &sector.GetOverlapBuildingPtrList();
            break;
        case 1:
            pList = &rsector.GetOverlapVehiclePtrList();
            break;
        case 2:
            pList = &rsector.GetOverlapPedPtrList();
            break;
        case 3:
            pList = &rsector.GetOverlapObjectPtrList();
            break;
        }

        CPtrNode *pNode = pList->GetHeadPtr();
        while (pNode)
        {
            CEntity *pEntity = (CEntity *)pNode->GetPtr();
            pNode = pNode->GetNextPtr();

            bSwitchOffCol = false;
            bSkipTest = false;

            if (pEntity->GetIsTypeBuilding() ||
                (pEntity->GetIsTypeObject() && ((CPhysical *)pEntity)->m_nPhysicalFlags.bInfiniteMass) ||
                (GetIsTypePed() && pEntity->GetIsTypeObject() && pEntity->GetIsStatic() &&
                 !((CObject *)pEntity)->m_nObjectFlags.bHasExploded))
                bTreatAsBuilding = true;
            else
                bTreatAsBuilding = false;

            if (pEntity != this && pEntity->GetScanCode() != CWorld::GetCurrentScanCode() &&
                pEntity->GetUsesCollision() && (!GetHasHitWall() || bTreatAsBuilding) &&
                pEntity->GetIsTouching(centre, radius))
            {
                if (pEntity->GetIsTypeBuilding())
                {
                    bSwitchOffCol = false;

                    if (m_nPhysicalFlags.bInfiniteMass &&
                        (!GetIsTypeVehicle() || ((CVehicle *)this)->GetVehicleType() == VEHICLE_TYPE_TRAIN))
                        bSkipTest = true;
                    else if (m_pAttachToEntity && m_pAttachToEntity->GetIsPhysical() &&
                             ((CPhysical *)m_pAttachToEntity)->m_nPhysicalFlags.bInfiniteMass)
                        bSkipTest = true;
                    else if (m_pNOCollisionVehicle == pEntity)
                        bSkipTest = true;
                    else if (m_nPhysicalFlags.bPoolBallPhysics && !m_nPhysicalFlags.bDoGravity)
                        bSkipTest = true;
                    else if (m_nPhysicalFlags.bFlyer && GetStatus() != STATUS_PLAYER &&
                             GetStatus() != STATUS_PLAYER_REMOTE && pEntity->DoesNotCollideWithFlyers())
                        bSkipTest = true;
                }
                else
                    SpecialEntityPreCollisionStuff((CPhysical *)pEntity, true, bSkipTest, bSwitchOffCol,
                                                   bForceBuildingCol, bForceSoftCollision);

                if (GetIsTypePed())
                    m_nPhysicalFlags.bSkipLineCol = true;

                if (!bSwitchOffCol && !bSkipTest)
                {
                    pEntity->SetScanCode(CWorld::GetCurrentScanCode());
                    int32 nNoOfCollisions = ProcessEntityCollision(pEntity, aColPoints);

                    if (nNoOfCollisions > 0)
                    {
                        for (int32 i = 0; i < nNoOfCollisions; i++)
                        {
                            if (aColPoints[i].GetDepth() > 0.0f &&
                                !(aColPoints[i].GetPieceTypeB() >= COLPOINT_PIECETYPE_FRONTLEFTWHEEL &&
                                  aColPoints[i].GetPieceTypeB() <= COLPOINT_PIECETYPE_REARRIGHTWHEEL))
                            {
                                nNumNormals++;

                                if (GetIsTypeVehicle() && pEntity->GetIsTypePed() && aColPoints[i].GetNormal().z < 0.0f)
                                    vecAveNormal += aColPoints[i].GetNormal() * CVector(1.0f, 1.0f, 0.0f);
                                else if (GetIsTypePed() && pEntity->GetIsTypeObject() &&
                                         ((CPhysical *)pEntity)->m_nPhysicalFlags.bDoorPhysics &&
                                         CMaths::Abs(aColPoints[i].GetNormal().z) > 0.1f)
                                    continue;
                                else
                                    vecAveNormal += aColPoints[i].GetNormal();

                                if (aColPoints[i].GetDepth() > fDeepestCol)
                                    fDeepestCol = aColPoints[i].GetDepth();
                            }
                        }
                    }
                }
            }
        }

        pList++;  // dead: the switch above sets pList again for the next list
    }

    if (nNumNormals > 0)
    {
        float fMagnitudeOfAverage = vecAveNormal.Magnitude();
        if (fMagnitudeOfAverage > 1.0f)
            vecAveNormal /= fMagnitudeOfAverage;

        static float SHIFT_DEPTH_MULT = 1.5f;
        static float SHIFT_DOWN_DEPTH_MULT = 0.75f;

        if (vecAveNormal.z < -0.5f)
            vecShiftIncrement = vecAveNormal * fDeepestCol * SHIFT_DOWN_DEPTH_MULT;
        else if (GetIsTypePed())
            vecShiftIncrement = vecAveNormal * CMaths::Min(0.3f, CMaths::Max(0.005f, fDeepestCol * SHIFT_DEPTH_MULT));
        else
            vecShiftIncrement = vecAveNormal * fDeepestCol * SHIFT_DEPTH_MULT;

        CVector vec = GetPosition() + vecShiftIncrement;
        SetPosition(vec);

        static float TEST_ADD_SPEED_IN_DIRN_SHIFT = 0.008f;
        if (GetIsTypeVehicle())
        {
            if (vecAveNormal.z < 0.0f)
                vecAveNormal.z = 0.0f;
            m_vecMoveSpeed += TEST_ADD_SPEED_IN_DIRN_SHIFT * vecAveNormal * CTimer::GetTimeStep();
        }

        return true;
    }

    return false;
}

bool CPhysical::ProcessCollisionSectorList_SimpleCar(CRepeatSector *pSectorList)
{
    static CColPoint aColPoints[32];
    CPtrList *pList = NULL;
    int32 count = 2;
    float fImpulseMagnitudeA = -1.0f, fImpulseMagnitudeB = -1.0f;
    Int32 nNoOfCollisions, i = 0;
    uint8 nAllHalfSpeedCollisions;
    bool bSwitchOffCol = false;

    if (!GetUsesCollision())
        return false;

    CVector centre;

    float radius = GetBoundRadius();

    GetBoundCentre(centre);

    while (count--)
    {
        switch (count)
        {
        case 0:
            pList = &pSectorList->GetOverlapVehiclePtrList();
            break;
        case 1:
            pList = &pSectorList->GetOverlapObjectPtrList();
            break;
        }

        for (CPtrNode *pNode = pList->GetHeadPtr(); pNode;)
        {
            CEntity *pEntity = (CEntity *)pNode->GetPtr();
            pNode = pNode->GetNextPtr();

            // a lamp post that's already been knocked over (leaning more than ~49 degrees) is skipped (an empty `if`
            // before the test: a `continue` instead changes the block layout)
            if (pEntity->GetIsTypeObject() && ((CObject *)pEntity)->m_nObjectFlags.bLampPostCollision &&
                pEntity->GetMatrix().GetUp().z < 0.66f)
            {
            }
            else if (pEntity != this && pEntity->GetScanCode() != CWorld::GetCurrentScanCode() &&
                     pEntity->GetUsesCollision() && pEntity->GetIsTouching(centre, radius))
            {
                pEntity->SetScanCode(CWorld::GetCurrentScanCode());

                nNoOfCollisions = ProcessEntityCollision(pEntity, aColPoints);

                CPhysical *pPhysical = (CPhysical *)pEntity;

                if (nNoOfCollisions > 0)
                {
                    bool bDone = false;

                    if (GetHasContacted() && pEntity->GetHasContacted())
                    {
                        for (i = 0; i < nNoOfCollisions; i++)
                        {
                            if (ApplyCollision(pPhysical, aColPoints[i], fImpulseMagnitudeA, fImpulseMagnitudeB))
                            {
                                bDone = true;
                                SetDamagedPieceRecord(fImpulseMagnitudeA, pEntity, aColPoints[i], 1.0f);
                                pPhysical->SetDamagedPieceRecord(fImpulseMagnitudeB, this, aColPoints[i], -1.0f);
                            }
                        }
                    }
                    else if (GetHasContacted())
                    {
                        CVector vecOldMoveFriction = m_vecMoveFriction;
                        CVector vecOldTurnFriction = m_vecTurnFriction;

                        SetHasContacted(false);
                        m_vecMoveFriction = CVector(0.0f, 0.0f, 0.0f);
                        m_vecTurnFriction = CVector(0.0f, 0.0f, 0.0f);

                        for (i = 0; i < nNoOfCollisions; i++)
                        {
                            if (ApplyCollision(pPhysical, aColPoints[i], fImpulseMagnitudeA, fImpulseMagnitudeB))
                            {
                                bDone = true;
                                SetDamagedPieceRecord(fImpulseMagnitudeA, pEntity, aColPoints[i], 1.0f);
                                pPhysical->SetDamagedPieceRecord(fImpulseMagnitudeB, this, aColPoints[i], -1.0f);

                                float fAdhesiveLimit = g_surfaceInfos.GetAdhesiveLimit(aColPoints[i]) / nNoOfCollisions;

                                if (ApplyFriction(pPhysical, fAdhesiveLimit, aColPoints[i]))
                                {
                                    SetHasContacted(true);
                                    pEntity->SetHasContacted(true);
                                }
                            }
                        }

                        if (!GetHasContacted())
                        {
                            SetHasContacted(true);
                            m_vecMoveFriction = vecOldMoveFriction;
                            m_vecTurnFriction = vecOldTurnFriction;
                        }
                    }
                    else if (pEntity->GetHasContacted())
                    {
                        CVector vecOldMoveFriction = pPhysical->m_vecMoveFriction;
                        CVector vecOldTurnFriction = pPhysical->m_vecTurnFriction;

                        pEntity->SetHasContacted(false);
                        pPhysical->m_vecMoveFriction = CVector(0.0f, 0.0f, 0.0f);
                        pPhysical->m_vecTurnFriction = CVector(0.0f, 0.0f, 0.0f);

                        for (i = 0; i < nNoOfCollisions; i++)
                        {
                            if (ApplyCollision(pPhysical, aColPoints[i], fImpulseMagnitudeA, fImpulseMagnitudeB))
                            {
                                bDone = true;
                                SetDamagedPieceRecord(fImpulseMagnitudeA, pEntity, aColPoints[i], 1.0f);
                                pPhysical->SetDamagedPieceRecord(fImpulseMagnitudeB, this, aColPoints[i], -1.0f);

                                float fAdhesiveLimit = g_surfaceInfos.GetAdhesiveLimit(aColPoints[i]) / nNoOfCollisions;

                                if (ApplyFriction(pPhysical, fAdhesiveLimit, aColPoints[i]))
                                {
                                    SetHasContacted(true);
                                    pEntity->SetHasContacted(true);
                                }
                            }
                        }

                        if (!pEntity->GetHasContacted())
                        {
                            pEntity->SetHasContacted(true);
                            pPhysical->m_vecMoveFriction = vecOldMoveFriction;
                            pPhysical->m_vecTurnFriction = vecOldTurnFriction;
                        }
                    }
                    else
                    {
                        for (i = 0; i < nNoOfCollisions; i++)
                        {
                            if (ApplyCollision(pPhysical, aColPoints[i], fImpulseMagnitudeA, fImpulseMagnitudeB))
                            {
                                bDone = true;
                                SetDamagedPieceRecord(fImpulseMagnitudeA, pEntity, aColPoints[i], 1.0f);
                                pPhysical->SetDamagedPieceRecord(fImpulseMagnitudeB, this, aColPoints[i], -1.0f);

                                float fAdhesiveLimit = g_surfaceInfos.GetAdhesiveLimit(aColPoints[i]) / nNoOfCollisions;

                                if (ApplyFriction(pPhysical, fAdhesiveLimit, aColPoints[i]))
                                {
                                    SetHasContacted(true);
                                    pEntity->SetHasContacted(true);
                                }
                            }
                        }
                    }

                    if (pEntity->GetStatus() == STATUS_SIMPLE)
                    {
                        pEntity->SetStatus(STATUS_PHYSICS);
                        if (pEntity->GetIsTypeVehicle())
                            CCarCtrl::SwitchVehicleToRealPhysics((CVehicle *)pEntity);
                    }

                    return true;
                }
            }
        }
    }

    return false;
}

int32 CPhysical::ProcessEntityCollision(CEntity *pEntity, CColPoint *aColPoints)
{
    // the body is a block of its own in the DWARF (nNoOfCollisions at depth 1, from the first instruction after the
    // prologue to the return)
    {
        int32 nNoOfCollisions =
            CCollision::ProcessColModels(GetMatrix(), CModelInfo::GetColModel(m_nModelIndex), pEntity->GetMatrix(),
                                         pEntity->GetColModel(), aColPoints, NULL, NULL, false);
        if (nNoOfCollisions > 0)
        {
            AddCollisionRecord(pEntity);
            if (!pEntity->GetIsTypeBuilding())
                ((CPhysical *)pEntity)->AddCollisionRecord(this);
            if (pEntity->GetIsTypeBuilding() || pEntity->GetIsStatic())
                SetHasHitWall(true);
        }

        return nNoOfCollisions;
    }
}

void CPhysical::RemoveRefsToEntity(CEntity *pEntity)
{
    Int16 C = 0, RemoveLoop;

    while (C < m_nNoOfCollisionRecords)
    {
        if (m_aCollisionRecordPtrs[C] == pEntity)
        {
            for (RemoveLoop = C; RemoveLoop < m_nNoOfCollisionRecords - 1; RemoveLoop++)
                m_aCollisionRecordPtrs[RemoveLoop] = m_aCollisionRecordPtrs[RemoveLoop + 1];
            m_nNoOfCollisionRecords--;
        }
        else
            C++;
    }
}

void CPhysical::PlacePhysicalRelativeToOtherPhysical(CPhysical *pBasePhysical, CPhysical *pToBePlacedPhysical,
                                                     CVector Offset)
{
    CVector NewCoors;
    NewCoors = pBasePhysical->GetMatrix() * Offset;
    NewCoors += pBasePhysical->GetMoveSpeed() * (CTimer::GetTimeStep() * 0.9f);

    CWorld::Remove(pToBePlacedPhysical);
    pToBePlacedPhysical->GetMatrix() = pBasePhysical->GetMatrix();
    pToBePlacedPhysical->SetPosition(NewCoors);
    pToBePlacedPhysical->SetMoveSpeed(pBasePhysical->GetMoveSpeed());
    pToBePlacedPhysical->UpdateRwMatrix();
    pToBePlacedPhysical->UpdateRwFrame();
    CWorld::Add(pToBePlacedPhysical);
}

float CPhysical::ApplyScriptCollision(CVector vecColNormal, float fElasticity, float fAdhesiveLimit,
                                      CVector *pVecColPos)
{
    float fTempImpulseMag = 0.0f;
    float fStoreElasticity = m_fElasticity;

    CVector vecColPt;
    CColPoint tempColPt;
    tempColPt.SetNormal(vecColNormal);

    if (pVecColPos)
        vecColPt = *pVecColPos;
    else
    {
        vecColPt = GetPosition();
        vecColPt -= vecColNormal * GetColModel().GetBoundRadius();
    }
    tempColPt.SetPosition(vecColPt);

    m_fElasticity = fElasticity;
    if (ApplyCollision(this, tempColPt, fTempImpulseMag) && fAdhesiveLimit > 0.0f)
        ApplyFriction(fAdhesiveLimit, tempColPt);
    m_fElasticity = fStoreElasticity;

    return fTempImpulseMag;
}

CEntity *CPhysical::AttachEntityToEntity(CEntity *pEnt, CVector vecPos, CVector vecTilt)
{
    if (!pEnt)
        return NULL;

    m_pAttachToEntity = pEnt;
    REGREF(m_pAttachToEntity, &m_pAttachToEntity);
    m_vecAttachPosnOffset = vecPos;
    if (m_nPhysicalFlags.bHangingPhysics)
        m_vecAttachTiltOffset = GetPosition();
    else
        m_vecAttachTiltOffset = vecTilt;
    m_AttachQuat.imag.x = 0.0f;
    m_AttachQuat.imag.y = 0.0f;
    m_AttachQuat.imag.z = 0.0f;
    m_AttachQuat.real = 0.0f;
    m_pNOCollisionVehicle = m_pAttachToEntity;

    if (m_nPhysicalFlags.bInfiniteMass)
        m_nPhysicalFlags.bInfiniteMassFixed = false;
    else if (pEnt->GetIsPhysical() && ((CPhysical *)pEnt)->m_nPhysicalFlags.bInfiniteMass && GetIsTypeObject() &&
             !m_nPhysicalFlags.bHangingPhysics)
    {
        m_nPhysicalFlags.bInfiniteMass = true;
        m_fMass = 99999.9f;
        m_fTurnMass = 99999.9f;
    }

    PositionAttachedEntity();
    return pEnt;
}

CEntity *CPhysical::AttachEntityToEntity(CEntity *pEnt, CVector *pVecPos, RtQuat *pQuat)
{
    if (!pEnt)
        return NULL;

    m_pAttachToEntity = pEnt;
    REGREF(m_pAttachToEntity, &m_pAttachToEntity);

    CMatrix sourceMatrix(pEnt->GetMatrix());
    if (GetIsTypeObject() && pEnt->GetModelIndex() == MODEL_FORKLIFT && ((CAutomobile *)pEnt)->m_aCarNodes[CAR_MISC_A])
        sourceMatrix.UpdateMatrix(RwFrameGetLTM(((CAutomobile *)pEnt)->m_aCarNodes[CAR_MISC_A]));

    if (pVecPos)
        m_vecAttachPosnOffset = *pVecPos;
    else
    {
        CVector vecOffset = GetPosition() - sourceMatrix.GetTranslate();
        m_vecAttachPosnOffset.x = DotProduct(vecOffset, sourceMatrix.GetRight());
        m_vecAttachPosnOffset.y = DotProduct(vecOffset, sourceMatrix.GetForward());
        m_vecAttachPosnOffset.z = DotProduct(vecOffset, sourceMatrix.GetUp());
    }

    if (pQuat)
        m_AttachQuat = *pQuat;
    else
    {
        CMatrix matAB;
        RwMatrix rwMatrixAB;
        Invert(sourceMatrix, matAB);
        matAB *= GetMatrix();
        matAB.CopyToRwMatrix(&rwMatrixAB);
        RtQuatConvertFromMatrix(&m_AttachQuat, &rwMatrixAB);
    }

    if (m_nPhysicalFlags.bInfiniteMass)
        m_nPhysicalFlags.bInfiniteMassFixed = false;
    else if (pEnt->GetIsPhysical() && ((CPhysical *)pEnt)->m_nPhysicalFlags.bInfiniteMass && GetIsTypeObject() &&
             !m_nPhysicalFlags.bHangingPhysics)
    {
        m_nPhysicalFlags.bInfiniteMass = true;
        m_fMass = 99999.9f;
        m_fTurnMass = 99999.9f;
    }

    if (m_nPhysicalFlags.bHangingPhysics)
        m_vecAttachTiltOffset = GetPosition();

    m_pNOCollisionVehicle = m_pAttachToEntity;
    PositionAttachedEntity();
    return pEnt;
}

void CPhysical::DettachEntityFromEntity(float height, float direction, float strength, bool bMakeSpin)
{
    CEntity *pTempEnt = m_pAttachToEntity;
    CVector vecTemp;
    CMatrix matTemp, matNew;
    CVector vecTempFront, vecTempRight, vecTempUp;

    if (GetIsTypeVehicle() && pTempEnt && pTempEnt->GetIsTypeVehicle())
    {
        CColModel &thisCol = GetColModel();
        CCollisionData *pColData = thisCol.GetCollisionData();
        if (pColData)
        {
            uint32 nNumLines = pColData->m_nNoOfLines;
            pColData->m_nNoOfLines = 0;
            if (CCollision::ProcessColModels(GetMatrix(), thisCol, pTempEnt->GetMatrix(), pTempEnt->GetColModel(),
                                             CWorld::m_aTempColPts, NULL, NULL, false))
                m_pNOCollisionVehicle = pTempEnt;
            else if (m_pNOCollisionVehicle == pTempEnt)
                m_pNOCollisionVehicle = NULL;
            pColData->m_nNoOfLines = nNumLines;
        }
        else if (m_pNOCollisionVehicle == pTempEnt)
            m_pNOCollisionVehicle = NULL;
    }
    else
        m_pNOCollisionVehicle = pTempEnt;

    matTemp.ResetOrientation();
    matTemp.RotateZ(direction);
    matTemp.RotateX(height);
    matNew = pTempEnt->GetMatrix();
    matNew *= matTemp;
    vecTemp = matNew.GetForward();
    vecTemp *= strength;

    CWorld::Remove(this);
    SetIsStatic(false);
    SetNeverGoStatic(false);
    CWorld::Add(this);

    if (m_nPhysicalFlags.bInfiniteMass)
    {
        if (GetIsTypeObject() && ((CObject *)this)->m_pObjectInfo->m_fMass < 99998.0f)
        {
            m_nPhysicalFlags.bInfiniteMass = false;
            m_fMass = ((CObject *)this)->m_pObjectInfo->m_fMass;
            m_fTurnMass = ((CObject *)this)->m_pObjectInfo->m_fTurnMass;
        }
        else
        {
            m_nPhysicalFlags.bInfiniteMassFixed = true;
            m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);
            m_vecMoveSpeed = m_vecTurnSpeed;
            bMakeSpin = false;
        }
    }

    if (!m_nPhysicalFlags.bInfiniteMass && m_pAttachToEntity->GetIsPhysical())
    {
        m_vecMoveSpeed = ((CPhysical *)m_pAttachToEntity)->m_vecMoveSpeed;
        m_vecMoveSpeed += vecTemp;
    }
    if (bMakeSpin)
        ApplyTurnForce(vecTemp, vecTemp / 2.0f);

    m_AttachQuat.imag.x = 0.0f;
    m_AttachQuat.imag.y = 0.0f;
    m_AttachQuat.imag.z = 0.0f;
    m_AttachQuat.real = 0.0f;
    m_pAttachToEntity = NULL;
    m_vecAttachPosnOffset = CVector(0.0f, 0.0f, 0.0f);
}

void CPhysical::DettachAutoAttachedEntity()
{
    SetIsStatic(false);
    m_nNoOfStaticFrames = 0;
    SetNeverGoStatic(false);

    if (m_nPhysicalFlags.bInfiniteMass)
    {
        m_nPhysicalFlags.bInfiniteMassFixed = true;
        m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);
        m_vecMoveSpeed = m_vecTurnSpeed;
    }
    else if (m_pAttachToEntity->GetIsTypeVehicle())
    {
        m_vecMoveSpeed = ((CPhysical *)m_pAttachToEntity)->m_vecMoveSpeed;
        m_vecTurnSpeed = ((CPhysical *)m_pAttachToEntity)->m_vecTurnSpeed;
    }

    m_pNOCollisionVehicle = NULL;
    m_pAttachToEntity = NULL;
    m_AttachQuat.imag.x = 0.0f;
    m_AttachQuat.imag.y = 0.0f;
    m_AttachQuat.imag.z = 0.0f;
    m_AttachQuat.real = 0.0f;
    m_vecAttachPosnOffset = CVector(0.0f, 0.0f, 0.0f);

    if (GetIsTypeObject())
        SetElasticity(((CObject *)this)->m_pObjectInfo->m_fElasticity);
}

static TweakFloat DUMPTRUCK_DETATCH_IMPULSE = 500.0f;
static TweakFloat DUMPTRUCK_DETATCH_MAXSPEED = 0.3f;
static TweakFloat FORKLIFT_DETACH_OBJECT_IMPULSE = 0.1f;

void CPhysical::PositionAttachedEntity()
{
    if (m_pAttachToEntity == NULL)
        return;

    CMatrix newMatrix;
    CMatrix tempMatrix;
    CMatrix sourceMatrix(m_pAttachToEntity->GetMatrix());
    if (m_pAttachToEntity->GetIsTypeVehicle() &&
        ((CVehicle *)m_pAttachToEntity)->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
    {
        ((CBike *)m_pAttachToEntity)->CalculateLeanMatrix();
        sourceMatrix = ((CBike *)m_pAttachToEntity)->m_LeanMatrix;
    }
    else if (GetIsTypeObject() && m_pAttachToEntity->GetModelIndex() == MODEL_FORKLIFT &&
             ((CAutomobile *)m_pAttachToEntity)->m_aCarNodes[CAR_MISC_A])
    {
        sourceMatrix.UpdateMatrix(RwFrameGetLTM(((CAutomobile *)m_pAttachToEntity)->m_aCarNodes[CAR_MISC_A]));
    }

    if (m_AttachQuat.imag.x != 0.0f || m_AttachQuat.imag.y != 0.0f || m_AttachQuat.imag.z != 0.0f)
    {
        RwMatrix rwNewMatrix;
        RtQuatConvertToMatrix(&m_AttachQuat, &rwNewMatrix);
        newMatrix.UpdateMatrix(&rwNewMatrix);
        newMatrix = sourceMatrix * newMatrix;

        CVector vecFinalPosition = sourceMatrix * m_vecAttachPosnOffset;
        newMatrix.SetTranslateOnly(vecFinalPosition);
    }
    else
    {
        if (m_nPhysicalFlags.bHangingPhysics)
            newMatrix = GetMatrix();
        else
        {
            tempMatrix.ResetOrientation();
            tempMatrix.Rotate(m_vecAttachTiltOffset);

            newMatrix = sourceMatrix;
            newMatrix *= tempMatrix;
        }

        CVector vecFinalPosition = Multiply3x3(sourceMatrix, m_vecAttachPosnOffset) + sourceMatrix.GetTranslate();
        newMatrix.tx = vecFinalPosition.x;
        newMatrix.ty = vecFinalPosition.y;
        newMatrix.tz = vecFinalPosition.z;
    }

    SetMatrix(newMatrix);

    if (GetIsTypeObject())
    {
        if (GetIsStatic())
            SetIsStatic(false);

        SetNeverGoStatic(true);
        m_nNoOfStaticFrames = 0;
    }

    if (m_pAttachToEntity->GetIsTypeVehicle() && (GetIsTypeObject() || GetIsTypeVehicle()))
    {
        if (m_pAttachToEntity->GetModelIndex() == MODEL_FORKLIFT || m_pAttachToEntity->GetModelIndex() == MODEL_DUMPER)
        {
            CAutomobile *pParentCar = (CAutomobile *)m_pAttachToEntity;
            bool bForceDetach = false;

            if (m_pAttachToEntity->GetModelIndex() == MODEL_DUMPER)
            {
                if (pParentCar->m_nSuspensionHydraulics != 0 &&
                    pParentCar->m_nSuspensionHydraulics != pParentCar->m_nOldSuspensionHydraulics)
                    bForceDetach = true;
                else if (GetDamageImpulseMagnitude() > 0.0f && GetDamageEntity() &&
                         GetDamageEntity()->GetIsTypeBuilding())
                    bForceDetach = true;
            }
            else if (m_pAttachToEntity->GetModelIndex() == MODEL_FORKLIFT)
            {
                if (pParentCar->m_nSuspensionHydraulics == 0 && pParentCar->m_nOldSuspensionHydraulics != 0)
                    bForceDetach = true;
                else if (GetDamageImpulseMagnitude() > FORKLIFT_DETACH_OBJECT_IMPULSE * m_fMass && GetDamageEntity() &&
                         GetDamageEntity()->GetIsTypeBuilding())
                    bForceDetach = true;
            }

            if (bForceDetach ||
                (pParentCar->GetDamageImpulseMagnitude() > 0.0f && pParentCar->GetMatrix().GetUp().z < 0.1f) ||
                (pParentCar->GetDamageImpulseMagnitude() > 1.0f && pParentCar->GetMatrix().GetForward().z > 0.87f) ||
                (pParentCar->GetDamageImpulseMagnitude() > DUMPTRUCK_DETATCH_IMPULSE &&
                 DotProduct(pParentCar->m_vecDamageNormal, pParentCar->GetMatrix().GetUp()) < 0.7f &&
                 pParentCar->m_vecMoveSpeed.MagnitudeSqr() < DUMPTRUCK_DETATCH_MAXSPEED * DUMPTRUCK_DETATCH_MAXSPEED))
            {
                CEntity *pTempEnt = m_pAttachToEntity;
                DettachAutoAttachedEntity();
                if (!m_nPhysicalFlags.bInfiniteMass)
                {
                    float fRandomDirection = CGeneral::GetRandomNumberInRange(-1.0f, 1.0f);
                    ApplyMoveForce(0.01f * m_fMass *
                                   (fRandomDirection * pTempEnt->GetMatrix().GetForward() +
                                    fRandomDirection * pTempEnt->GetMatrix().GetRight()));
                    if (((CAutomobile *)pTempEnt)->m_nSuspensionHydraulics >
                        ((CAutomobile *)pTempEnt)->m_nOldSuspensionHydraulics)
                        ApplyMoveForce(0.02f * m_fMass * pTempEnt->GetMatrix().GetUp());
                }
                return;
            }
        }
        else if (GetIsTypeVehicle())
        {
            if (CMaths::Abs(m_pAttachToEntity->GetMatrix().GetRight().z) > 0.707f ||
                CMaths::Abs(m_pAttachToEntity->GetMatrix().GetForward().z) > 0.707f)
            {
                DettachEntityFromEntity(0.0f, 0.0f, 1.0f, false);
                return;
            }
        }
    }
    else if (GetModelIndex() == MODEL_SATCHEL && m_pAttachToEntity->GetIsTypeObject())
    {
        if (!m_pAttachToEntity->GetUsesCollision())
        {
            DettachAutoAttachedEntity();
            SetUsesCollision(true);
            return;
        }
    }

    if (m_nPhysicalFlags.bHangingPhysics)
    {
        CVector vecOrigVel = m_vecMoveSpeed;
        CVector vecDelta = GetPosition() - m_vecAttachTiltOffset;

        m_vecAttachTiltOffset = GetPosition();

        if (vecDelta.MagnitudeSqr() > 4.0f)
            vecDelta *= 2.0f / vecDelta.Magnitude();

        CVector vecNewVel = vecDelta / CMaths::Max(1.0f, CTimer::GetTimeStep());
        vecDelta = vecNewVel - m_vecMoveSpeed;
        SetMoveSpeed(vecNewVel);

        vecDelta *= -m_fMass;

        CVector vecPos = Multiply3x3(GetMatrix(), m_vecCOM);
        ApplyForce(vecDelta, vecPos, true);

        if (m_pAttachToEntity->GetIsTypeVehicle() || m_pAttachToEntity->GetIsTypeObject())
        {
            if (m_pAttachToEntity->GetUsesCollision() &&
                !((CPhysical *)m_pAttachToEntity)->m_nPhysicalFlags.bInfiniteMass)
                ((CPhysical *)m_pAttachToEntity)
                    ->ApplyForce(-vecDelta, vecPos + GetPosition() - m_pAttachToEntity->GetPosition(), true);

            static float HANGING_ATTACH_APPLY_TURNSPEED_MULT = 0.00001f;
            static float HANGING_ATTACH_APPLY_TURNSPEED_CAP = 0.5f;
            float fHeadingDiff = m_pAttachToEntity->GetHeading() - GetHeading();

            if (fHeadingDiff > PI)
                fHeadingDiff -= 2.0f * PI;
            else if (fHeadingDiff < -PI)
                fHeadingDiff += 2.0f * PI;

            if (fHeadingDiff > HANGING_ATTACH_APPLY_TURNSPEED_CAP)
                fHeadingDiff = HANGING_ATTACH_APPLY_TURNSPEED_CAP;
            else if (fHeadingDiff < -HANGING_ATTACH_APPLY_TURNSPEED_CAP)
                fHeadingDiff = -HANGING_ATTACH_APPLY_TURNSPEED_CAP;

            m_vecTurnSpeed.z += fHeadingDiff * m_fMass * HANGING_ATTACH_APPLY_TURNSPEED_MULT;
        }
    }
    else if (m_pAttachToEntity->GetIsTypeVehicle() || m_pAttachToEntity->GetIsTypeObject())
    {
        m_vecMoveSpeed = ((CPhysical *)m_pAttachToEntity)->GetSpeed(GetPosition() - m_pAttachToEntity->GetPosition());
        m_vecTurnSpeed = ((CPhysical *)m_pAttachToEntity)->m_vecTurnSpeed;
    }
}

float CPhysical::GetLightingFromCol(bool bLightForRender) const
{
    float fLight = m_lightingFromCollision;
    float fAmbientLight =
        (CTimeCycle::GetAmbientRed_BeforeBrightness() + CTimeCycle::GetAmbientGreen_BeforeBrightness() +
         CTimeCycle::GetAmbientBlue_BeforeBrightness()) *
        0.333333f;
    fLight += fAmbientLight;

    if (!bLightForRender)
    {
        fAmbientLight =
            (CTimeCycle::GetPostFx1Red() + CTimeCycle::GetPostFx1Green() + CTimeCycle::GetPostFx1Blue()) / 765.0f;
        fLight *= (1.0f - TEST_ADD_AMBIENT_LIGHT_FRAC) + TEST_ADD_AMBIENT_LIGHT_FRAC * fAmbientLight;

        fAmbientLight =
            (CTimeCycle::GetPostFx2Red() + CTimeCycle::GetPostFx2Green() + CTimeCycle::GetPostFx2Blue()) / 765.0f;
        fLight += TEST_ADD_AMBIENT_LIGHT_FRAC * fAmbientLight;
    }

    return fLight;
}

float CPhysical::GetLightingTotal() const
{
    bool bIgnorePostFxLights = false;
    if (m_areaCode != AREA_MAIN_MAP)
        bIgnorePostFxLights = true;
    else if (GetIsTypePed() && ((CPed *)this)->GetPlayerData() &&
             (CGame::currArea != AREA_MAIN_MAP || ((CPed *)this)->GetPlayerData()->m_bForceInteriorLighting))
        bIgnorePostFxLights = true;

    float fBaseLight = GetLightingFromCol(bIgnorePostFxLights);
    return fBaseLight + m_lightingFromPointLights;
}

Bool8 CPhysical::CanPhysicalBeDamaged(eWeaponType WeaponUsed, Bool8 *pBeingShotAt)
{
    if (pBeingShotAt)
        *pBeingShotAt = false;

    switch (WeaponUsed)
    {
    case WEAPONTYPE_UNARMED:
    case WEAPONTYPE_BRASSKNUCKLE:
    case WEAPONTYPE_GOLFCLUB:
    case WEAPONTYPE_NIGHTSTICK:
    case WEAPONTYPE_KNIFE:
    case WEAPONTYPE_BASEBALLBAT:
    case WEAPONTYPE_SHOVEL:
    case WEAPONTYPE_POOL_CUE:
    case WEAPONTYPE_KATANA:
    case WEAPONTYPE_CHAINSAW:
    case WEAPONTYPE_DILDO1:
    case WEAPONTYPE_DILDO2:
    case WEAPONTYPE_VIBE1:
    case WEAPONTYPE_VIBE2:
    case WEAPONTYPE_FLOWERS:
    case WEAPONTYPE_CANE:
        if (m_nPhysicalFlags.bNotDamagedByMelee)
            return false;
        break;
    case WEAPONTYPE_PISTOL:
    case WEAPONTYPE_PISTOL_SILENCED:
    case WEAPONTYPE_DESERT_EAGLE:
    case WEAPONTYPE_SHOTGUN:
    case WEAPONTYPE_SAWNOFF_SHOTGUN:
    case WEAPONTYPE_SPAS12_SHOTGUN:
    case WEAPONTYPE_MICRO_UZI:
    case WEAPONTYPE_MP5:
    case WEAPONTYPE_AK47:
    case WEAPONTYPE_M4:
    case WEAPONTYPE_TEC9:
    case WEAPONTYPE_COUNTRYRIFLE:
    case WEAPONTYPE_SNIPERRIFLE:
    case WEAPONTYPE_MINIGUN:
    case WEAPONTYPE_UZI_DRIVEBY:
        if (m_nPhysicalFlags.bNotDamagedByBullets)
            return false;
        if (pBeingShotAt)
            *pBeingShotAt = true;
        break;
    case WEAPONTYPE_FLAMETHROWER:
        if (m_nPhysicalFlags.bNotDamagedByFlames)
            return false;
        break;
    case WEAPONTYPE_GRENADE:
    case WEAPONTYPE_ROCKET:
    case WEAPONTYPE_ROCKET_HS:
    case WEAPONTYPE_FREEFALL_BOMB:
    case WEAPONTYPE_ROCKETLAUNCHER:
    case WEAPONTYPE_ROCKETLAUNCHER_HS:
    case WEAPONTYPE_REMOTE_SATCHEL_CHARGE:
    case WEAPONTYPE_DETONATOR:
    case WEAPONTYPE_EXPLOSION:
        if (m_nPhysicalFlags.bIgnoresExplosions)
            return false;
        if (pBeingShotAt)
            *pBeingShotAt = true;
        break;
    case WEAPONTYPE_MOLOTOV:
        if (m_nPhysicalFlags.bNotDamagedByFlames || m_nPhysicalFlags.bIgnoresExplosions)
            return false;
        if (pBeingShotAt)
            *pBeingShotAt = true;
        break;
    case WEAPONTYPE_RAMMEDBYCAR:
    case WEAPONTYPE_RUNOVERBYCAR:
    case WEAPONTYPE_FALL:
        if (m_nPhysicalFlags.bNotDamagedByCollisions)
            return false;
        break;
    default:
        break;
    }

    return true;
}
