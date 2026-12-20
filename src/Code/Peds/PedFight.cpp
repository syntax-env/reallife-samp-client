#include "Ped.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "../Audio/PC/GlobalSpeechContexts.h"
#include "../Core/Crime.h"
#include "../Core/Pad.h"
#include "../Core/player.h"
#include "../Core/Timer.h"
#include "../Core/General.h"
#include "../Collision/ColModel.h"
#include "../Event/Events.h"
#include "PedIntelligence.h"
#include "PedType.h"
#include "../Task/TaskAttack.h"
#include "../Task/TaskTypes.h"
#include "../Vehicles/Automobile.h"
#include "../Vehicles/Vehicle.h"
#include "../Vehicles/handlingMgr.h"
#include "../Weapons/WeaponInfo.h"
#include "../ModelInfo/PedModelInfo.h"
#include "../Animation/AnimBlendAssociation.h"
#include "../Animation/AnimBlendClumpData.h"
#include "../Animation/AnimManager.h"
#include "../Animation/RpAnimBlend.h"
#include "../Collision/ColPoint.h"
#include "../Core/localisation.h"
#include "../RwStuff/VisibilityPlugins.h"
#include "../Renderer/specialfx.h"
#include "../RwStuff/handy.h"

// unconfirmed: not in the DWARF; the index the original reads
#define PED_FRAME_HEAD 2

// KillPedWithCar's nUDLR: which way the car sends the ped (0 when none applies yet) (names ours, not the original's
// (unconfirmed))
#define CAR_HIT_UP 1  // knocked up into the air, over the car
#define CAR_HIT_DOWN 2  // run over
#define CAR_HIT_LEFT 3  // off the car's left side
#define CAR_HIT_RIGHT 4  // off its right side

RpClump *pNastyClump;
float gArse1 = 0.35f;
float gOldArse = 300.0f;
float gArse2 = 30.0f;

RwObject *SetPedAtomicVisibilityCB(RwObject *pObject, void *pData)
{
    // pData is a flag passed as a pointer: the arm64 original tests its low 32 bits (cbz w1); the spelling of the
    // cast is unconfirmed
    if ((RwBool)(uintptr_t)pData == FALSE)
        rwObjectSetFlags(pObject, 0);
    return pObject;
}

RwFrame *RecurseFrameChildrenVisibilityCB(RwFrame *pFrame, void *pData)
{
    RwFrameForAllObjects(pFrame, SetPedAtomicVisibilityCB, pData);
    RwFrameForAllChildren(pFrame, RecurseFrameChildrenVisibilityCB, NULL);
    return pFrame;
}

RwObject *CloneAtomicToFrameCB(RwObject *pObject, void *pData)
{
    RpAtomic *pCurrentAtomic = RpAtomicClone((RpAtomic *)pObject);
    RpAtomicSetFrame(pCurrentAtomic, (RwFrame *)pData);
    RpClumpAddAtomic(pNastyClump, pCurrentAtomic);
    CVisibilityPlugins::SetAtomicRenderCallback(pCurrentAtomic, NULL);
    return pObject;
}

RwFrame *RecurseFrameChildrenToCloneCB(RwFrame *pFrame, void *pData)
{
    RwFrame *pParentCloneFrame = (RwFrame *)pData;
    RwFrame *pNewCloneFrame = RwFrameCreate();
    RwFrameAddChild(pParentCloneFrame, pNewCloneFrame);
    RwMatrix *pMatrix = RwFrameGetMatrix(pFrame);
    RwFrameTransform(pNewCloneFrame, pMatrix, rwCOMBINEREPLACE);
    RwFrameForAllObjects(pFrame, CloneAtomicToFrameCB, pNewCloneFrame);
    RwFrameForAllChildren(pFrame, RecurseFrameChildrenToCloneCB, pNewCloneFrame);
    return pNewCloneFrame;
}

void CPed::RemoveBodyPart(int32 index, int8 dirn)
{
    if (m_aPedFrames[index]->pFrame)
    {
        if (CLocalisation::ShootLimbs())
        {
            m_nPedFlags.bRemoveHead = true;
            m_nLimbRemoveIndex = index;
        }
    }
}

void CPed::SpawnFlyingComponent(int32 index, int8 dirn)
{
}

uint8 CPed::DoesLOSBulletHitPed(CColPoint &colPoint)
{
    CVector vec(0.0f, 0.0f, 0.0f);
    RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump((RpClump *)m_pRwObject);
    int32 bone = RpHAnimIDGetIndex(pHierarchy, m_aPedFrames[PED_FRAME_HEAD]->boneTag);
    RwMatrix *pMatrix = RpHAnimHierarchyGetMatrixArray(pHierarchy) + bone;
    RwV3dTransformPoints((RwV3d *)&vec, (RwV3d *)&vec, 1, pMatrix);

    if (m_nPedState != PED_FALL)
    {
        if (colPoint.GetPosition().z < vec.z)
            return PED_BODY_HIT;
        else if (colPoint.GetPosition().z < vec.z + 0.2f)
            return PED_HEAD_HIT;
        else
            return PED_MISS_HIT;
    }
    return PED_BODY_HIT;
}

uint8 CPed::IsPedHeadAbovePos(float fTestHeight)
{
    CVector vec(0.0f, 0.0f, 0.0f);
    RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump((RpClump *)m_pRwObject);
    int32 bone = RpHAnimIDGetIndex(pHierarchy, m_aPedFrames[PED_FRAME_HEAD]->boneTag);
    RwMatrix *pMatrix = RpHAnimHierarchyGetMatrixArray(pHierarchy) + bone;
    RwV3dTransformPoints((RwV3d *)&vec, (RwV3d *)&vec, 1, pMatrix);

    if (vec.z > GetPosition().z + fTestHeight)
        return true;
    return false;
}

// From the DWARF: fPedSidePos and fPedRelativeHeight are initialised with their DotProducts on their declaration
// lines (420, 421; the knock-up test reuses the height), nHitType starts as WEAPONTYPE_RAMMEDBYCAR and nUDLR as 0
// (their first location-list entries), fAnimBlendSpeed/fAnimPlaySpeed start as 8 and 1 and the blend speed's + 4 is
// in each arm, bAffectsPed is a flag set in the AffectsPed branch, and the fScale constants are statics (float, no
// location, listed before every local).
void CPed::KillPedWithCar(CVehicle *pVehicle, float fImpulse, bool bAddAnims)
{
    int nActiveTaskType;
    if (GetPedIntelligence()->GetTaskActiveSimplest())
    {
        nActiveTaskType = GetPedIntelligence()->GetTaskActiveSimplest()->GetTaskType();

        if (nActiveTaskType == CTaskTypes::TASK_SIMPLE_FALL || nActiveTaskType == CTaskTypes::TASK_SIMPLE_DIE)
        {
            if (m_pNOCollisionVehicle == NULL || pVehicle->GetStatus() == STATUS_PLAYER)
                m_pNOCollisionVehicle = pVehicle;
            return;
        }
        else if (nActiveTaskType == CTaskTypes::TASK_SIMPLE_DEAD)
            return;
    }

    if (m_pEntityStandingOn && m_pEntityStandingOn->GetIsTypeVehicle())
    {
        if (((CVehicle *)m_pEntityStandingOn)->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
            return;
        if (IsPlayer())
            return;
    }
    else if (m_pMyVehicle && m_pMyVehicle == pVehicle &&
             (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BOAT || pVehicle->GetVehicleType() == VEHICLE_TYPE_PLANE))
        return;

    CTaskComplexDestroyCarMelee *taskDestroyCar =
        (CTaskComplexDestroyCarMelee *)GetPedIntelligence()->FindTaskActiveByType(
            CTaskTypes::TASK_COMPLEX_DESTROY_CAR_MELEE);
    if (taskDestroyCar)
    {
        if (taskDestroyCar->GetVehicle() == pVehicle)
        {
            CVector moveSpeed = pVehicle->m_vecMoveSpeed;
            if (moveSpeed.MagnitudeSqr() < 0.0225f)
                return;
        }
    }

    CVector vecDelta = GetPosition() - pVehicle->GetPosition();
    AnimationId nAnim = ANIM_STD_NUM;
    float fAnimBlendSpeed = 8.0f;
    float fAnimPlaySpeed = 1.0f;
    bool bApplyForceToVehicle = false;

    if (fImpulse > 12.0f && !IsPlayer())
    {
        // how the car hits the ped: 1 knocked up over it, 2 run over (under it), 3 and 4 off its left and right
        // sides. dirOffset is the side of the ped hit (GetLocalDirection: 0 front, 1 left, 2 back, 3 right)
        uint8 nUDLR = 0;
        uint8 nForceUD = CGeneral::GetRandomNumber() & 3;
        eWeaponType nHitType = WEAPONTYPE_RAMMEDBYCAR;

        if (FindPlayerVehicle(-1, false) == pVehicle)
        {
            uint8 nFreq =
                MIN(pVehicle->m_vecMoveSpeed.Magnitude() * 100.0f * 2000.0f / pVehicle->m_fMass + 80.0f, 250.0f);
            uint16 nLength = 40000 / nFreq;
            CPad::GetPad(0)->StartShake(nLength, nFreq, 0);
        }

        SetIsStanding(false);

        CVector2D dir2d(-pVehicle->m_vecMoveSpeed.x, -pVehicle->m_vecMoveSpeed.y);
        int32 dirOffset = GetLocalDirection(dir2d);

        float fCarRightSize = pVehicle->GetColModel().GetBoundBox().m_vecMax.x;
        float fPedSidePos = DotProduct(vecDelta, pVehicle->GetMatrix().GetRight());
        float fPedRelativeHeight = DotProduct(vecDelta, pVehicle->GetMatrix().GetUp());

        if (pVehicle->GetVehicleType() == VEHICLE_TYPE_TRAIN)
        {
            nUDLR = CAR_HIT_DOWN;
            m_vecMoveSpeed = pVehicle->m_vecMoveSpeed * 0.9f;
            m_vecMoveSpeed.z = 0.0f;
            if (dirOffset == 1 || dirOffset == 3)
                dirOffset = 2;
            if (CLocalisation::KnockDownPeds())
                pVehicle->m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_CRUNCH, 0.0f);
            nHitType = WEAPONTYPE_RUNOVERBYCAR;
        }
        else if (DotProduct(pVehicle->m_vecMoveSpeed, pVehicle->GetMatrix().GetForward()) < 0.0f)
        {
            if (CLocalisation::KnockDownPeds())
                pVehicle->m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_CRUNCH, 0.0f);
        }
        else
        {
            if (CMaths::Abs(fPedSidePos) > fCarRightSize * 0.99f)
            {
                if (fPedSidePos > 0.0f)
                    nUDLR = CAR_HIT_RIGHT;
                else
                    nUDLR = CAR_HIT_LEFT;

                if (ABS(DotProduct(vecDelta, pVehicle->GetMatrix().GetForward())) <
                    pVehicle->GetColModel().GetBoundBox().m_vecMax.y * 0.85f)
                {
                    m_vecMoveSpeed = pVehicle->m_vecMoveSpeed * 0.9f;
                    m_vecMoveSpeed.z = 0.0f;
                    nHitType = WEAPONTYPE_RUNOVERBYCAR;
                    if (dirOffset == 1 || dirOffset == 3)
                        dirOffset = 2;
                }
                else
                    nHitType = WEAPONTYPE_RAMMEDBYCAR;

                if (CLocalisation::KnockDownPeds())
                    pVehicle->m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_CRUNCH, 0.0f);
            }
            else if ((nForceUD == 0 || (nForceUD != 1 && fPedRelativeHeight > 0.1f)) &&
                     !(pVehicle->pHandling->mFlags & MF_IS_BIG))
            {
                nUDLR = CAR_HIT_UP;
                float fVehicleFront = pVehicle->GetColModel().GetBoundBox().m_vecMax.y;
                float fVehicleRear = pVehicle->GetColModel().GetBoundBox().m_vecMin.y;
                float fVehicleTop = pVehicle->GetColModel().GetBoundBox().m_vecMax.z;

                if (pVehicle->GetMatrix().GetForward().z < -0.2f)
                {
                    fPedRelativeHeight = (fVehicleRear * pVehicle->GetMatrix().GetForward() +
                                          (pVehicle->GetPosition() + fVehicleTop * pVehicle->GetMatrix().GetUp()))
                                             .z;
                    fVehicleFront -= fVehicleRear;
                }
                else
                {
                    fPedRelativeHeight = (pVehicle->GetPosition() + fVehicleTop * pVehicle->GetMatrix().GetUp()).z;
                    if (pVehicle->GetMatrix().GetForward().z > 0.1f)
                    {
                        fPedRelativeHeight =
                            (fVehicleFront * pVehicle->GetMatrix().GetForward()).z + fPedRelativeHeight;
                        if (fPedRelativeHeight - GetPosition().z > 0.0f)
                        {
                            GetMatrix().tz += (fPedRelativeHeight - GetPosition().z) * 0.5f;
                            fPedRelativeHeight += (fPedRelativeHeight - GetPosition().z) * 0.25f;
                        }
                    }
                    else
                        fVehicleFront = pVehicle->GetColModel().GetBoundBox().m_vecMax.y;
                }

                float fRiseTime = fVehicleFront / pVehicle->m_vecMoveSpeed.Magnitude();
                float fReqRiseSpeed = (fPedRelativeHeight - GetPosition().z) / fRiseTime;
                fReqRiseSpeed *= (uint8)CGeneral::GetRandomNumber() * 0.002 + 1.5;
                vecDelta = pVehicle->GetMoveSpeed();
                vecDelta.Normalise();
                vecDelta = fReqRiseSpeed * 0.2f * vecDelta;
                vecDelta.z += fReqRiseSpeed;
                m_vecMoveSpeed = vecDelta;

                if (dirOffset > 1)
                    dirOffset -= 2;
                else
                    dirOffset += 2;

                if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
                {
                    CPhysical *pBonnet = ((CAutomobile *)pVehicle)->RemoveBonnetInPedCollision();
                    if (pBonnet)
                    {
                        // Both arms start with GetMoveSpeed(): the original hoists the `0.1f * GetRight()` products
                        // and the load of m_vecMoveSpeed.x above the test (arm64), which SimplifyCFG only does while
                        // the two arms' instructions agree one by one from the start.
                        if (CGeneral::GetRandomNumber() & 1)
                            pBonnet->SetMoveSpeed(GetMoveSpeed() + 0.1f * pVehicle->GetMatrix().GetRight() +
                                                  0.5f * pVehicle->GetMatrix().GetUp());
                        else
                            pBonnet->SetMoveSpeed(GetMoveSpeed() - 0.1f * pVehicle->GetMatrix().GetRight() +
                                                  0.5f * pVehicle->GetMatrix().GetUp());
                        pBonnet->ApplyTurnForce(10.0f * pVehicle->GetMatrix().GetUp(),
                                                pVehicle->GetMatrix().GetForward());
                    }
                }

                vecDelta = GetPosition() - pVehicle->GetPosition();
                if (CLocalisation::KnockDownPeds())
                    pVehicle->m_VehicleAudioEntity.AddAudioEvent(122, 0.0f);
                nHitType = WEAPONTYPE_RAMMEDBYCAR;
            }
            else
            {
                nUDLR = CAR_HIT_DOWN;
                m_vecMoveSpeed = pVehicle->m_vecMoveSpeed * 0.9f;
                m_vecMoveSpeed.z = 0.0f;
                if (dirOffset == 1 || dirOffset == 3)
                    dirOffset = 2;
                if (CLocalisation::KnockDownPeds())
                    pVehicle->m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_CRUNCH, 0.0f);
                nHitType = WEAPONTYPE_RUNOVERBYCAR;
            }
        }

        if (pVehicle->pDriver)
        {
            if (GetPedType() == PEDTYPE_COP)
                CCrime::ReportCrime(CRIME_RUNOVER_COP, this, pVehicle->pDriver);
            else
                CCrime::ReportCrime(CRIME_RUNOVER_PED, this, pVehicle->pDriver);
        }

        CPedDamageResponseCalculator damageResponseCalculator(pVehicle, 1000.0f, nHitType, PED_SPHERE_CHEST, false);
        CEventDamage event(pVehicle, CTimer::GetTimeInMilliseconds(), nHitType, PED_SPHERE_CHEST, dirOffset, false,
                           m_nPedFlags.bInVehicle);

        uint8 nRand = CGeneral::GetRandomNumber() & 3;
        switch (dirOffset)
        {
        case 0:
            if (nUDLR == CAR_HIT_LEFT && nRand > 1)
                nAnim = ANIM_STD_HIGHIMPACT_LEFT;
            else if (nUDLR == CAR_HIT_RIGHT && nRand > 1)
                nAnim = ANIM_STD_HIGHIMPACT_RIGHT;
            else
                nAnim = ANIM_STD_HIGHIMPACT_FRONT;
            break;
        case 1:
            nAnim = ANIM_STD_SPINFORWARD_LEFT;
            break;
        case 2:
            if (nUDLR == CAR_HIT_LEFT && nRand > 1)
                nAnim = ANIM_STD_SPINFORWARD_LEFT;
            else if (nUDLR == CAR_HIT_RIGHT && nRand > 1)
                nAnim = ANIM_STD_SPINFORWARD_RIGHT;
            else
                nAnim = ANIM_STD_HIGHIMPACT_BACK;
            break;
        case 3:
            nAnim = ANIM_STD_SPINFORWARD_RIGHT;
            break;
        }

        if (event.AffectsPed(this))
        {
            if (nHitType == WEAPONTYPE_RAMMEDBYCAR)
                fAnimBlendSpeed = pVehicle->m_vecMoveSpeed.Magnitude() * 8.0f + 4.0f;
            else
            {
                fAnimBlendSpeed = pVehicle->m_vecMoveSpeed.Magnitude() * 12.0f + 4.0f;
                fAnimPlaySpeed = pVehicle->m_vecMoveSpeed.Magnitude() * 16.0f + 1.0f;
            }

            damageResponseCalculator.ComputeDamageResponse(this, event.GetDamageResponseData(), true);
            event.SetAnimInfo(ANIM_STD_PED, nAnim, fAnimBlendSpeed, fAnimPlaySpeed);
            if (bAddAnims)
            {
                CAnimBlendAssociation *pAnim =
                    CAnimManager::BlendAnimation((RpClump *)m_pRwObject, ANIM_STD_PED, nAnim, fAnimBlendSpeed);
                pAnim->SetSpeed(fAnimPlaySpeed);
                event.SetAnimAdded();
            }
            GetPedIntelligence()->AddEvent(event, false);

            if (m_pNOCollisionVehicle == NULL)
                m_pNOCollisionVehicle = pVehicle;

            if (nUDLR == CAR_HIT_UP)
                m_nPedFlags.bKnockedUpIntoAir = true;
            else
                m_nPedFlags.bKnockedUpIntoAir = false;

            GetPedIntelligence()->m_collisionEventScanner.SetHitByCar();
        }
        else
            m_nPedFlags.bKnockedUpIntoAir = false;

        Say(CONTEXT_GLOBAL_PAIN_DEATH_HIGH, 0, 1.0f, false, false, false);
        bApplyForceToVehicle = true;
    }
    // The member test first: the original loads m_vecDamageNormal.z before testing fImpulse > 3.0f, which lays the
    // (fImpulse > 6.0f ...) half out after the body; written fImpulse first, ours is 8 bytes shorter
    else if ((m_vecDamageNormal.z < -0.8f && fImpulse > 3.0f) || (fImpulse > 6.0f && (!IsPlayer() || fImpulse > 10.0f)))
    {
        SetIsStanding(false);

        CVector2D dir2d(-pVehicle->m_vecMoveSpeed.x, -pVehicle->m_vecMoveSpeed.y);
        int32 dirOffset = GetLocalDirection(dir2d);

        float fDamage = 30.0f;
        if (IsPlayer() && pVehicle->GetVehicleType() == VEHICLE_TYPE_TRAIN)
            fDamage = 150.0f;

        CPedDamageResponseCalculator damageResponseCalculator(pVehicle, fDamage, WEAPONTYPE_RAMMEDBYCAR,
                                                              PED_SPHERE_CHEST, false);
        CEventDamage event(pVehicle, CTimer::GetTimeInMilliseconds(), WEAPONTYPE_RAMMEDBYCAR, PED_SPHERE_CHEST,
                           dirOffset, false, m_nPedFlags.bInVehicle);
        nAnim = (AnimationId)(ANIM_STD_HIGHIMPACT_FRONT + dirOffset);

        bool bAffectsPed = false;
        if (event.AffectsPed(this) == true)
        {
            bAffectsPed = true;
            damageResponseCalculator.ComputeDamageResponse(this, event.GetDamageResponseData(), true);
            event.SetAnimInfo(ANIM_STD_PED, nAnim, 8.0f, 1.0f);
            if (bAddAnims)
            {
                CAnimBlendAssociation *pAnim =
                    CAnimManager::BlendAnimation((RpClump *)m_pRwObject, ANIM_STD_PED, nAnim, 8.0f);
                pAnim->SetSpeed(1.0f);
                event.SetAnimAdded();
            }
            GetPedIntelligence()->AddEvent(event, false);

            if (!IsPlayer() || m_nFlags.bHasHitWall || pVehicle->GetVehicleType() == VEHICLE_TYPE_TRAIN ||
                m_vecDamageNormal.z < -0.8f)
                m_pNOCollisionVehicle = pVehicle;
            GetPedIntelligence()->m_collisionEventScanner.SetHitByCar();
        }

        m_nPedFlags.bKnockedUpIntoAir = false;

        if (pVehicle->GetVehicleType() == VEHICLE_TYPE_TRAIN)
        {
            if (m_nFlags.bHasHitWall)
                m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
            else
            {
                CVector vecTrainMove = pVehicle->GetMoveSpeed();
                vecTrainMove.Normalise();
                m_vecMoveSpeed -= DotProduct(m_vecMoveSpeed, vecTrainMove) * vecTrainMove;
                m_vecMoveSpeed += pVehicle->m_vecMoveSpeed * 0.3f;
            }
        }
        else if (!m_nFlags.bHasHitWall)
            m_vecMoveSpeed = pVehicle->m_vecMoveSpeed * 0.75f;
        m_vecMoveSpeed.z = 0.0f;

        if (CLocalisation::KnockDownPeds())
            pVehicle->m_VehicleAudioEntity.AddAudioEvent(121, 0.0f);

        Say(CONTEXT_GLOBAL_PAIN_LOW, 0, 1.0f, false, false, false);
        bApplyForceToVehicle = true;
    }

    static float fScaleMass = 1600.0f;
    static float fScaleImpact = -0.5f;
    static float fScaleImpactBikes = -0.75f;
    static float fScaleOffset = 0.25f;

    if (bApplyForceToVehicle)
    {
        vecDelta -= DotProduct(vecDelta, pVehicle->GetMatrix().GetUp()) * pVehicle->GetMatrix().GetUp();
        CVector vecImpact = vecDelta;
        vecImpact.Normalise();
        float fImpactSpeed = DotProduct(vecImpact, pVehicle->m_vecMoveSpeed);
        if (!m_nPedFlags.bKnockedUpIntoAir)
            vecImpact.z -= 0.2f;

        fImpactSpeed *= pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE ? fScaleImpactBikes : fScaleImpact;
        pVehicle->ApplyForce(vecImpact * (CMaths::Min(pVehicle->m_fMass, fScaleMass) * fImpactSpeed *
                                          CMaths::Min(pVehicle->m_fMass / fScaleMass, 1.0f)),
                             vecDelta * fScaleOffset, true);
    }
}

void CPed::RemoveWeaponAnims(int32 nWeaponType, float fBlendDelta)
{
    CAnimBlendAssociation *pAnim;
    bool bFoundNonPartial = false;

    for (int32 i = 0; i < 34; i++)
    {
        pAnim = RpAnimBlendClumpGetAssociation((RpClump *)m_pRwObject, ANIM_WEAPON_ATTACK);
        if (pAnim)
        {
            pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
            if (pAnim->IsFlagSet(ABA_FLAG_ISPARTIAL))
                pAnim->SetBlendDelta(fBlendDelta);
            else
                bFoundNonPartial = true;
        }
    }

    if (bFoundNonPartial)
        CAnimManager::BlendAnimation((RpClump *)m_pRwObject, m_motionAnimGroup, ANIM_STD_IDLE, -fBlendDelta);
}
