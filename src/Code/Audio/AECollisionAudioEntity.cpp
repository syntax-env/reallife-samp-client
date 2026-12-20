#include "AECollisionAudioEntity.h"
#include "PC/GameAudioEvents.h"
#include "PC/SoundBankSlots.h"
#include "PC/SoundBanks.h"
#include "PC/Sounds.h"
#include "AEAudioHardware.h"
#include "AEAudioUtility.h"
#include "AESoundManager.h"
#include "AudioEngine.h"
#include "CollisionLookup.h"
#include "../Collision/ColModel.h"
#include "../Collision/ColTriangle.h"
#include "../Core/Entity.h"
#include "../Core/ModelIndices.h"
#include "../Core/Physical.h"
#include "../Core/SurfaceTable.h"
#include "../Core/Timer.h"
#include "../Maths/Maths.h"
#include "../Maths/Vector.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Vehicles/Vehicle.h"
#include "../Core/ModelIds.h"

// name ours, not the original's (unconfirmed)
#define COLLISION_LOOP_STOP_DELAY_MS 100  // a looping collision sound stops this long after its last report
// a water splash's two sounds carry their own audio events: the splash, then the "oosh" after it (light or heavy),
// which waits at frequency 0 until its start time and then plays at its own frequency
#define AUDIO_EVENT_SPLASH 1
#define AUDIO_EVENT_SPLASH_OOSH_LIGHT 2
#define AUDIO_EVENT_SPLASH_OOSH_HEAVY 3
#define SPLASH_OOSH_LIGHT_DELAY_MS 166
#define SPLASH_OOSH_HEAVY_DELAY_MS 248
#define SPLASH_OOSH_LIGHT_FREQUENCY 1.26f
#define SPLASH_OOSH_HEAVY_FREQUENCY 0.94f
#define GLASS_HIT_GROUND_SLOW_FREQUENCY 0.56f

// one row per surface: first sound ID, last sound ID, max start percentage, hardness
// clang-format off
int gCollisionLookup[195][4] = {
    {34, 34, 70, 100},
    {34, 34, 70, 100},
    {34, 34, 70, 100},
    {34, 34, 70, 100},
    {34, 34, 70, 100},
    {34, 34, 70, 100},
    {34, 34, 70, 100},
    {34, 34, 70, 100},
    {34, 34, 70, 100},
    {31, 31, 0, 20},
    {31, 31, 0, 20},
    {31, 31, 0, 20},
    {31, 31, 0, 20},
    {31, 31, 0, 20},
    {31, 31, 0, 20},
    {31, 31, 0, 20},
    {31, 31, 0, 20},
    {31, 31, 0, 20},
    {34, 34, 70, 100},
    {31, 31, 0, 20},
    {31, 31, 0, 20},
    {34, 34, 70, 100},
    {31, 31, 0, 20},
    {31, 31, 0, 20},
    {31, 31, 0, 20},
    {31, 31, 0, 20},
    {34, 34, 70, 100},
    {34, 34, 70, 100},
    {31, 31, 0, 20},
    {31, 31, 0, 20},
    {31, 31, 0, 20},
    {31, 31, 0, 20},
    {31, 31, 0, 20},
    {31, 31, 0, 20},
    {34, 34, 70, 100},
    {34, 34, 70, 100},
    {34, 34, 70, 100},
    {34, 34, 70, 100},
    {-1, -1, 0, 20},
    {-1, -1, 0, 20},
    {31, 31, 0, 20},
    {31, 31, 0, 20},
    {35, 37, 90, 50},
    {33, 33, 0, 50},
    {40, 40, 60, 40},
    {-1, -1, 0, 30},
    {-1, -1, 0, 30},
    {-1, -1, 0, 30},
    {-1, -1, 0, 0},
    {-1, -1, 0, 0},
    {46, 46, 90, 80},
    {65, 65, 60, 100},
    {62, 62, 80, 100},
    {32, 32, 40, 100},
    {69, 71, 80, 40},
    {69, 71, 80, 40},
    {65, 65, 60, 100},
    {54, 54, 50, 100},
    {30, 30, 60, 100},
    {38, 38, 70, 60},
    {60, 60, 0, 30},
    {12, 14, 0, 40},
    {-1, -1, 0, 20},
    {20, 28, 90, 100},
    {20, 28, 90, 100},
    {20, 28, 90, 100},
    {-1, -1, 1, 20},
    {60, 60, 0, 30},
    {4, 4, 60, 30},
    {34, 34, 70, 100},
    {19, 19, 80, 50},
    {31, 31, 0, 20},
    {33, 33, 0, 50},
    {33, 33, 0, 50},
    {31, 31, 0, 20},
    {31, 31, 0, 20},
    {31, 31, 0, 20},
    {31, 31, 0, 20},
    {31, 31, 0, 20},
    {31, 31, 0, 20},
    {31, 31, 0, 20},
    {31, 31, 0, 20},
    {31, 31, 0, 20},
    {31, 31, 0, 20},
    {31, 31, 0, 20},
    {34, 34, 70, 100},
    {34, 34, 70, 100},
    {31, 31, 0, 20},
    {34, 34, 70, 100},
    {34, 34, 70, 100},
    {33, 33, 0, 50},
    {33, 33, 0, 50},
    {33, 33, 0, 50},
    {33, 33, 0, 50},
    {33, 33, 0, 50},
    {33, 33, 0, 50},
    {-1, -1, 0, 20},
    {-1, -1, 0, 20},
    {-1, -1, 0, 20},
    {-1, -1, 0, 20},
    {-1, -1, 0, 20},
    {34, 34, 70, 100},
    {33, 33, 0, 50},
    {34, 34, 70, 100},
    {33, 33, 0, 50},
    {33, 33, 0, 50},
    {34, 34, 70, 100},
    {34, 34, 70, 100},
    {34, 34, 70, 100},
    {34, 34, 70, 100},
    {31, 31, 0, 20},
    {31, 31, 0, 20},
    {31, 31, 0, 20},
    {31, 31, 0, 20},
    {31, 31, 0, 20},
    {31, 31, 0, 20},
    {31, 31, 0, 20},
    {31, 31, 0, 20},
    {31, 31, 0, 20},
    {31, 31, 0, 20},
    {31, 31, 0, 20},
    {31, 31, 0, 20},
    {31, 31, 0, 20},
    {34, 34, 70, 100},
    {31, 31, 0, 20},
    {31, 31, 0, 20},
    {31, 31, 0, 20},
    {34, 34, 70, 100},
    {31, 31, 0, 20},
    {31, 31, 0, 20},
    {31, 31, 0, 20},
    {34, 34, 70, 100},
    {31, 31, 0, 20},
    {31, 31, 0, 20},
    {34, 34, 70, 100},
    {34, 34, 70, 100},
    {34, 34, 70, 100},
    {33, 33, 0, 50},
    {34, 34, 70, 100},
    {34, 34, 70, 100},
    {34, 34, 70, 100},
    {34, 34, 70, 100},
    {34, 34, 70, 100},
    {31, 31, 0, 20},
    {34, 34, 70, 100},
    {31, 31, 0, 20},
    {31, 31, 0, 20},
    {31, 31, 0, 20},
    {31, 31, 0, 20},
    {31, 31, 0, 20},
    {31, 31, 0, 20},
    {31, 31, 0, 20},
    {31, 31, 0, 20},
    {31, 31, 0, 20},
    {-1, -1, 0, 20},
    {-1, -1, 0, 20},
    {-1, -1, 0, 20},
    {31, 31, 0, 20},
    {33, 33, 0, 70},
    {4, 4, 60, 30},
    {31, 31, 0, 20},
    {34, 34, 70, 100},
    {65, 65, 60, 100},
    {31, 31, 0, 20},
    {65, 65, 60, 100},
    {34, 34, 70, 100},
    {10, 10, 40, 10},
    {63, 64, 50, 80},
    {55, 55, 60, 80},
    {59, 59, 30, 20},
    {4, 4, 60, 30},
    {39, 39, 50, 80},
    {45, 45, 70, 40},
    {40, 40, 70, 50},
    {40, 40, 70, 50},
    {51, 51, 30, 50},
    {52, 52, 50, 20},
    {47, 49, 30, 20},
    {65, 65, 60, 100},
    {-1, -1, 0, 0},
    {-1, -1, 0, 0},
    {-1, -1, 0, 0},
    {-1, -1, 0, 0},
    {-1, -1, 0, 0},
    {-1, -1, 0, 0},
    {-1, -1, 0, 0},
    {-1, -1, 0, 0},
    {-1, -1, 0, 0},
    {5, 9, 90, 60},
    {11, 11, 0, 30},
    {61, 61, 0, 40},
    {50, 50, 0, 30},
    {0, 2, 0, 70},
    {0, 2, 0, 30},
    {4, 6, 0, 40},
};
// clang-format on

void CAECollisionAudioEntity::InitialisePostLoading()
{
    AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_COLLISIONS, SND_BANK_SLOT_COLLISIONS);
    AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_BULLET_HITS, SND_BANK_SLOT_BULLET_HITS);
}

void CAECollisionAudioEntity::ReportCollision(CEntity *pEntityA, CEntity *pEntityB, UInt8 SurfaceA, UInt8 SurfaceB,
                                              CVector &vPosition, CVector *pvNormal, float fImpulseMagnitude,
                                              float fRelVelSqr, Bool8 bForceOneShot, Bool8 bForceLooping)
{
    Bool8 bBottomedOut;
    int CollisionIndex;
    CVector vEntityPositions[2];
    CEntity *pEntity, *pOtherEntity;

    if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_COLLISIONS, SND_BANK_SLOT_COLLISIONS))
        return;

    if (m_nActiveCollisionSounds != MAX_COLLISION_SOUNDS && fRelVelSqr > 0.0f)
    {
        for (int i = 0; i < 2; i++)
        {
            if (i == 0)
            {
                pEntity = pEntityA;
                pOtherEntity = pEntityB;
            }
            else
            {
                pEntity = pEntityB;
                pOtherEntity = pEntityA;
            }

            if (pEntity->GetIsTypeVehicle())
            {
                CVehicle *pVehicle = (CVehicle *)pEntity;

                if (pOtherEntity && pOtherEntity->GetIsTypeBuilding() && pvNormal &&
                    DotProduct(*pvNormal, pVehicle->GetMatrix().GetUp()) > 0.6f &&
                    pVehicle->GetVehicleType() != VEHICLE_TYPE_BMX)
                {
                    if ((i == 0) && (g_surfaceInfos.GetFrictionEffect(SurfaceB) != FRICTION_FX_SPARKS))
                    {
                        SurfaceA = SURFACE_TYPE_RUBBER;
                        continue;
                    }
                    else if ((i == 1) && (g_surfaceInfos.GetFrictionEffect(SurfaceA) != FRICTION_FX_SPARKS))
                    {
                        SurfaceB = SURFACE_TYPE_RUBBER;
                        continue;
                    }
                }

                if (pVehicle->GetVehicleType() == VEHICLE_TYPE_BMX)
                {
                    if (i == 0)
                        SurfaceA = AE_SURFACE_TYPE_BMX;
                    else
                        SurfaceB = AE_SURFACE_TYPE_BMX;
                    continue;
                }
                else
                {
                    if (i == 0)
                        SurfaceA = SURFACE_TYPE_CAR;
                    else
                        SurfaceB = SURFACE_TYPE_CAR;
                    continue;
                }
            }
            else if (pEntity->GetModelIndex() == MODEL_MOLOTOV)
            {
                if (i == 0)
                    SurfaceA = SURFACE_TYPE_GLASS;
                else
                    SurfaceB = SURFACE_TYPE_GLASS;
            }
            else if (pEntity->GetModelIndex() == MODEL_SATCHEL)
            {
                if (i == 0)
                    SurfaceA = AE_SURFACE_TYPE_SATCHEL_CHARGE;
                else
                    SurfaceB = AE_SURFACE_TYPE_SATCHEL_CHARGE;
            }
            else if (pEntity->GetModelIndex() == MODEL_GRENADE || pEntity->GetModelIndex() == MODEL_TEARGAS ||
                     pEntity->GetModelIndex() == MODEL_BOMB)
            {
                if (i == 0)
                    SurfaceA = AE_SURFACE_TYPE_GRENADE;
                else
                    SurfaceB = AE_SURFACE_TYPE_GRENADE;
            }
            else if (pEntity->GetModelIndex() == MI_BASKETBALL)
            {
                if (i == 0)
                    SurfaceA = AE_SURFACE_TYPE_BASKETBALL;
                else
                    SurfaceB = AE_SURFACE_TYPE_BASKETBALL;
            }
            else if (pEntity->GetModelIndex() == MI_PUNCHBAG)
            {
                if (i == 0)
                    SurfaceA = AE_SURFACE_TYPE_PUNCHBAG;
                else
                    SurfaceB = AE_SURFACE_TYPE_PUNCHBAG;
            }
            else if (pEntity->GetModelIndex() == MI_GRASSHOUSE)
            {
                if (i == 0)
                    SurfaceA = SURFACE_TYPE_UNBREAKABLE_GLASS;
                else
                    SurfaceB = SURFACE_TYPE_UNBREAKABLE_GLASS;
            }
            else if (pEntity->GetModelIndex() == MI_IMY_GRAY_CRATE)
            {
                if (i == 0)
                    SurfaceA = SURFACE_TYPE_WOOD_SOLID;
                else
                    SurfaceB = SURFACE_TYPE_WOOD_SOLID;
            }
            else if (pEntity->GetIsPhysical() && ((CPhysical *)pEntity)->m_nPhysicalFlags.bPoolBallPhysics)
            {
                if (i == 0)
                    SurfaceA = AE_SURFACE_TYPE_POOL_BALL;
                else
                    SurfaceB = AE_SURFACE_TYPE_POOL_BALL;
            }
        }

        if (bForceOneShot)
            PlayOneShotCollisionSound(pEntityA, pEntityB, SurfaceA, SurfaceB, fImpulseMagnitude, vPosition);
        else if (bForceLooping)
        {
            if (GetCollisionSoundStatus(pEntityA, pEntityB, SurfaceA, SurfaceB, &CollisionIndex) ==
                COLLISION_SOUND_LOOPING)
            {
                m_CollisionSoundList[CollisionIndex].LoopStopTimeMs =
                    CTimer::GetTimeInMilliseconds() + COLLISION_LOOP_STOP_DELAY_MS;

                if (m_CollisionSoundList[CollisionIndex].pSound)
                    UpdateLoopingCollisionSound(
                        m_CollisionSoundList[CollisionIndex].pSound, m_CollisionSoundList[CollisionIndex].pEntityA,
                        m_CollisionSoundList[CollisionIndex].pEntityB, m_CollisionSoundList[CollisionIndex].SurfaceA,
                        m_CollisionSoundList[CollisionIndex].SurfaceB, fImpulseMagnitude, vPosition, bForceLooping);
            }
            else
                PlayLoopingCollisionSound(pEntityA, pEntityB, SurfaceA, SurfaceB, fImpulseMagnitude, vPosition,
                                          bForceLooping);
        }
        else
        {
            switch (GetCollisionSoundStatus(pEntityA, pEntityB, SurfaceA, SurfaceB, &CollisionIndex))
            {
            case COLLISION_SOUND_ONE_SHOT:
                PlayLoopingCollisionSound(pEntityA, pEntityB, SurfaceA, SurfaceB, fImpulseMagnitude, vPosition, false);
                break;
            case COLLISION_SOUND_LOOPING:
                m_CollisionSoundList[CollisionIndex].LoopStopTimeMs =
                    CTimer::GetTimeInMilliseconds() + COLLISION_LOOP_STOP_DELAY_MS;

                if (m_CollisionSoundList[CollisionIndex].pSound)
                    UpdateLoopingCollisionSound(
                        m_CollisionSoundList[CollisionIndex].pSound, m_CollisionSoundList[CollisionIndex].pEntityA,
                        m_CollisionSoundList[CollisionIndex].pEntityB, m_CollisionSoundList[CollisionIndex].SurfaceA,
                        m_CollisionSoundList[CollisionIndex].SurfaceB, fImpulseMagnitude, vPosition, false);
                break;
            default:
                PlayOneShotCollisionSound(pEntityA, pEntityB, SurfaceA, SurfaceB, fImpulseMagnitude, vPosition);
                break;
            }
        }
    }
}

void CAECollisionAudioEntity::ReportBulletHit(CEntity *pHitEntity, UInt8 HitSurface, CVector &vPosition,
                                              float fAngleOfIncidence)
{
    if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_BULLET_HITS, SND_BANK_SLOT_BULLET_HITS))
        return;

    if (pHitEntity && pHitEntity->GetIsTypeVehicle())
    {
        CVehicle *pVehicle = (CVehicle *)pHitEntity;

        if (pVehicle->GetVehicleType() == VEHICLE_TYPE_BMX)
            HitSurface = AE_SURFACE_TYPE_BMX;
        else
            HitSurface = SURFACE_TYPE_CAR;
    }

    PlayBulletHitCollisionSound(HitSurface, vPosition, fAngleOfIncidence);
}

void CAECollisionAudioEntity::ReportObjectDestruction(CEntity *pEntity)
{
    UInt8 Surface;
    short SoundID = -1;
    float fEventVolume, fFrequencyScaling;

    if (!pEntity)
        return;

    if (pEntity->GetModelIndex() == MODEL_MOLOTOV)
        Surface = SURFACE_TYPE_GLASS;
    else if (pEntity->GetModelIndex() == MI_GRASSHOUSE)
    {
        ReportGlassCollisionEvent(AUDIO_EVENT_GLASS_BREAK_SLOW, pEntity->GetPosition(), 0);
        ReportGlassCollisionEvent(AUDIO_EVENT_GLASS_HIT_GROUND_SLOW, pEntity->GetPosition(), 600);
        return;
    }
    else
    {
        CColModel &ColModel = CModelInfo::GetModelInfo(pEntity->GetModelIndex())->GetColModel();
        CCollisionData *pColData = ColModel.GetCollisionData();

        if (!pColData)
            return;

        if (pColData->m_nNoOfSpheres > 0)
            Surface = pColData->m_pSphereArray[0].m_data.m_nSurfaceType;
        else if (pColData->m_nNoOfBoxes > 0)
            Surface = pColData->m_pBoxArray[0].m_data.m_nSurfaceType;
        else if (pColData->m_nNoOfTriangles > 0)
            Surface = pColData->m_pTriangleArray[0].m_nSurfaceType;
        else
            return;
    }

    switch (Surface)
    {
    case SURFACE_TYPE_GLASS:
        SoundID = SND_GENRL_COLLISIONS_BOTTLE_SMASH;
        break;
    case SURFACE_TYPE_WOOD_CRATES:
    case SURFACE_TYPE_WOOD_BENCH:
    case SURFACE_TYPE_WOOD_PICKET_FENCE:
    case SURFACE_TYPE_WOOD_SLATTED_FENCE:
    case SURFACE_TYPE_WOOD_RANCH_FENCE:
        SoundID = CAEAudioUtility::GetRandomNumberInRange(SND_GENRL_COLLISIONS_FENCE_PARTICLES1,
                                                          SND_GENRL_COLLISIONS_FENCE_PARTICLES4);
        break;
    }

    if (SoundID >= 0)
    {
        fEventVolume = m_pAudioEventVolumes[AUDIO_EVENT_GENERAL_COLLISION];
        fFrequencyScaling = 1.0f;
        ScratchSound.Initialise(SND_BANK_SLOT_COLLISIONS, SoundID, this, pEntity->GetPosition(), fEventVolume, 2.0f,
                                fFrequencyScaling, 1.0f, 0, 0, 0.0588f, 0);
        AESoundManager.RequestNewSound(&ScratchSound);
    }
}

void CAECollisionAudioEntity::ReportGlassCollisionEvent(tAudioEvent AudioEvent, CVector &vPosition, UInt32 PlayDelayMs)
{
    short SoundID;
    float fEventVolume, fFrequencyScaling = 1.0f;

    switch (AudioEvent)
    {
    case AUDIO_EVENT_GLASS_HIT:
        SoundID = SND_GENRL_COLLISIONS_HARD_GLASS;
        break;
    case AUDIO_EVENT_GLASS_CRACK:
        SoundID = SND_GENRL_COLLISIONS_WINDSCREEN;
        break;
    case AUDIO_EVENT_GLASS_BREAK_SLOW:
        SoundID = SND_GENRL_COLLISIONS_PANE_BREAK;
        fFrequencyScaling = 0.75f;
        break;
    case AUDIO_EVENT_GLASS_BREAK_FAST:
        SoundID = SND_GENRL_COLLISIONS_PANE_BREAK;
        break;
    case AUDIO_EVENT_GLASS_HIT_GROUND:
        SoundID = CAEAudioUtility::GetRandomNumberInRange(SND_GENRL_COLLISIONS_COL_GLASS_TINK1,
                                                          SND_GENRL_COLLISIONS_COL_GLASS_TINK4);
        break;
    case AUDIO_EVENT_GLASS_HIT_GROUND_SLOW:
        SoundID = CAEAudioUtility::GetRandomNumberInRange(SND_GENRL_COLLISIONS_COL_GLASS_TINK1,
                                                          SND_GENRL_COLLISIONS_COL_GLASS_TINK4);
        fFrequencyScaling = GLASS_HIT_GROUND_SLOW_FREQUENCY;
        break;
    default:
        return;
    }

    fEventVolume = m_pAudioEventVolumes[AudioEvent];
    ScratchSound.Initialise(SND_BANK_SLOT_COLLISIONS, SoundID, this, vPosition, fEventVolume, 1.5f, fFrequencyScaling,
                            1.0f, 0, 0, 0.0f, 0);

    if (PlayDelayMs)
    {
        ScratchSound.SetRelativeFrequency(0.0f);
        ScratchSound.SetClientVariable(CTimer::GetTimeInMilliseconds() + PlayDelayMs);
        ScratchSound.SetAudioEvent(AudioEvent);
        ScratchSound.SetEnvironment(SOUND_REQUEST_UPDATES);
    }

    AESoundManager.RequestNewSound(&ScratchSound);
}

void CAECollisionAudioEntity::ReportWaterSplash(CPhysical *pPhysical, float fForcedVolumeOffsetdB, Bool8 bForceSplash)
{
    float fEventVolume, fFrequencyScaling;
    int OsshCategory;
    UInt32 OoshTimeMs;

    // The line table puts the z test first (the member at column 32); the other two tests' order is the one that
    // matches
    if (pPhysical->m_vecMoveSpeed.z > -0.1f && fForcedVolumeOffsetdB == AE_VOLUME_SILENT_DB && !bForceSplash)
        return;

    if (!bForceSplash &&
        (AESoundManager.AreSoundsOfThisEventPlayingForThisEntityAndPhysical(AUDIO_EVENT_SPLASH, this, pPhysical) ||
         AESoundManager.AreSoundsOfThisEventPlayingForThisEntityAndPhysical(AUDIO_EVENT_SPLASH_OOSH_LIGHT, this,
                                                                            pPhysical) ||
         AESoundManager.AreSoundsOfThisEventPlayingForThisEntityAndPhysical(AUDIO_EVENT_SPLASH_OOSH_HEAVY, this,
                                                                            pPhysical)))
        return;

    if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_COLLISIONS, SND_BANK_SLOT_COLLISIONS))
    {
        if (!AudioEngine.IsLoadingTuneActive())
            AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_COLLISIONS, SND_BANK_SLOT_COLLISIONS);
        return;
    }

    fEventVolume = m_pAudioEventVolumes[AUDIO_EVENT_WATER_SPLASH];
    OoshTimeMs = CTimer::GetTimeInMilliseconds();

    if (pPhysical->GetIsTypePed())
    {
        if (!bForceSplash)
            return;
        if (((CPed *)pPhysical)->GetPedIntelligence()->GetTaskSwim())
            return;
        fFrequencyScaling = SPLASH_OOSH_LIGHT_FREQUENCY;
        OoshTimeMs += SPLASH_OOSH_LIGHT_DELAY_MS;
        OsshCategory = AUDIO_EVENT_SPLASH_OOSH_LIGHT;
        fEventVolume += -6.0f;
    }
    else if (pPhysical->GetIsTypeVehicle())
    {
        fFrequencyScaling = SPLASH_OOSH_HEAVY_FREQUENCY;
        OoshTimeMs += SPLASH_OOSH_HEAVY_DELAY_MS;
        OsshCategory = AUDIO_EVENT_SPLASH_OOSH_HEAVY;
    }
    else
    {
        fFrequencyScaling = SPLASH_OOSH_LIGHT_FREQUENCY;
        OoshTimeMs += SPLASH_OOSH_LIGHT_DELAY_MS;
        OsshCategory = AUDIO_EVENT_SPLASH_OOSH_LIGHT;
        fEventVolume += -12.0f;
    }

    if (fForcedVolumeOffsetdB > AE_VOLUME_SILENT_DB)
        fEventVolume += fForcedVolumeOffsetdB;
    else
        fEventVolume += MAX(CMaths::Log10(MIN(pPhysical->m_vecMoveSpeed.Magnitude(), 0.6f) / 0.6f) * 20.0f, -18.0f);

    ScratchSound.Initialise(SND_BANK_SLOT_COLLISIONS, SND_GENRL_COLLISIONS_SPLASH_START, this, pPhysical->GetPosition(),
                            fEventVolume, 2.5f, fFrequencyScaling, 1.0f, 0,
                            SOUND_REQUEST_UPDATES | SOUND_LIFESPAN_TIED_TO_PHYSICAL_ENTITY, 0.0f, 0);
    ScratchSound.RegisterWithPhysicalEntity(pPhysical);
    ScratchSound.SetAudioEvent(AUDIO_EVENT_SPLASH);
    AESoundManager.RequestNewSound(&ScratchSound);

    ScratchSound.Initialise(SND_BANK_SLOT_COLLISIONS, SND_GENRL_COLLISIONS_SPLASH_END, this, pPhysical->GetPosition(),
                            fEventVolume, 2.5f, 0.0f, 1.0f, 0,
                            SOUND_REQUEST_UPDATES | SOUND_LIFESPAN_TIED_TO_PHYSICAL_ENTITY, 0.0f, 0);
    ScratchSound.RegisterWithPhysicalEntity(pPhysical);
    ScratchSound.SetAudioEvent(OsshCategory);
    ScratchSound.SetClientVariable(OoshTimeMs);
    AESoundManager.RequestNewSound(&ScratchSound);
}

void CAECollisionAudioEntity::ReportWaterSplash(CVector vPosition, float fForcedVolumeOffsetdB)
{
    float fEventVolume;

    if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_COLLISIONS, SND_BANK_SLOT_COLLISIONS))
    {
        if (!AudioEngine.IsLoadingTuneActive())
            AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_COLLISIONS, SND_BANK_SLOT_COLLISIONS);
        return;
    }

    fEventVolume = m_pAudioEventVolumes[AUDIO_EVENT_WATER_SPLASH] + fForcedVolumeOffsetdB;

    ScratchSound.Initialise(SND_BANK_SLOT_COLLISIONS, SND_GENRL_COLLISIONS_SPLASH_START, this, vPosition, fEventVolume,
                            2.5f, SPLASH_OOSH_LIGHT_FREQUENCY, 1.0f, 0, SOUND_REQUEST_UPDATES, 0.0f, 0);
    ScratchSound.SetAudioEvent(AUDIO_EVENT_SPLASH);
    AESoundManager.RequestNewSound(&ScratchSound);

    ScratchSound.Initialise(SND_BANK_SLOT_COLLISIONS, SND_GENRL_COLLISIONS_SPLASH_END, this, vPosition, fEventVolume,
                            2.5f, 0.0f, 1.0f, 0, SOUND_REQUEST_UPDATES, 0.0f, 0);
    ScratchSound.SetAudioEvent(AUDIO_EVENT_SPLASH_OOSH_LIGHT);
    ScratchSound.SetClientVariable(CTimer::GetTimeInMilliseconds() + SPLASH_OOSH_LIGHT_DELAY_MS);
    AESoundManager.RequestNewSound(&ScratchSound);
}

void CAECollisionAudioEntity::Service()
{
    UInt32 CurrentTimeMs = CTimer::GetTimeInMilliseconds();

    for (int CollisionIndex = 0; CollisionIndex < MAX_COLLISION_SOUNDS; CollisionIndex++)
    {
        if (m_CollisionSoundList[CollisionIndex].SoundStatus == COLLISION_SOUND_LOOPING &&
            CurrentTimeMs >= m_CollisionSoundList[CollisionIndex].LoopStopTimeMs)
        {
            if (m_CollisionSoundList[CollisionIndex].pSound)
                m_CollisionSoundList[CollisionIndex].pSound->StopSoundAndForget();

            m_CollisionSoundList[CollisionIndex].pEntityA = NULL;
            m_CollisionSoundList[CollisionIndex].pEntityB = NULL;
            m_CollisionSoundList[CollisionIndex].SurfaceA = AE_SURFACE_TYPE_LAST;
            m_CollisionSoundList[CollisionIndex].SurfaceB = AE_SURFACE_TYPE_LAST;
            m_CollisionSoundList[CollisionIndex].pSound = NULL;

            m_CollisionSoundList[CollisionIndex].SoundStatus = COLLISION_SOUND_INACTIVE;

            m_nActiveCollisionSounds--;
        }
    }
}

void CAECollisionAudioEntity::Reset()
{
    for (int CollisionIndex = 0; CollisionIndex < MAX_COLLISION_SOUNDS; CollisionIndex++)
    {
        if (m_CollisionSoundList[CollisionIndex].SoundStatus == COLLISION_SOUND_LOOPING)
        {
            if (m_CollisionSoundList[CollisionIndex].pSound)
                m_CollisionSoundList[CollisionIndex].pSound->StopSoundAndForget();

            m_CollisionSoundList[CollisionIndex].pEntityA = NULL;
            m_CollisionSoundList[CollisionIndex].pEntityB = NULL;
            m_CollisionSoundList[CollisionIndex].SurfaceA = AE_SURFACE_TYPE_LAST;
            m_CollisionSoundList[CollisionIndex].SurfaceB = AE_SURFACE_TYPE_LAST;
            m_CollisionSoundList[CollisionIndex].pSound = NULL;

            m_CollisionSoundList[CollisionIndex].SoundStatus = COLLISION_SOUND_INACTIVE;

            m_nActiveCollisionSounds--;
        }
    }
}

void CAECollisionAudioEntity::UpdateParameters(CAESound *pSound, Int16 PlayTime)
{
    // a delayed sound starts at frequency 0 and gets its own once its start time (the client variable) has passed: the
    // slow glass-on-ground hit, and the splashes' "oosh"
    switch (pSound->GetAudioEvent())
    {
    case AUDIO_EVENT_GLASS_HIT_GROUND_SLOW:
        if (PlayTime > -1)
        {
            if (CTimer::GetTimeInMilliseconds() >= (UInt32)pSound->GetClientVariable())
                pSound->SetRelativeFrequency(GLASS_HIT_GROUND_SLOW_FREQUENCY);
        }
        break;
    case AUDIO_EVENT_SPLASH:
        break;
    case AUDIO_EVENT_SPLASH_OOSH_LIGHT:
        if (PlayTime > -1)
        {
            if (CTimer::GetTimeInMilliseconds() >= (UInt32)pSound->GetClientVariable())
                pSound->SetRelativeFrequency(SPLASH_OOSH_LIGHT_FREQUENCY);
        }
        break;
    case AUDIO_EVENT_SPLASH_OOSH_HEAVY:
        if (PlayTime > -1)
        {
            if (CTimer::GetTimeInMilliseconds() >= (UInt32)pSound->GetClientVariable())
                pSound->SetRelativeFrequency(SPLASH_OOSH_HEAVY_FREQUENCY);
        }
        break;
    default:
        if (PlayTime == -1)
        {
            for (int CollisionIndex = 0; CollisionIndex < MAX_COLLISION_SOUNDS; CollisionIndex++)
            {
                if (m_CollisionSoundList[CollisionIndex].pSound == pSound)
                {
                    m_CollisionSoundList[CollisionIndex].pEntityA = NULL;
                    m_CollisionSoundList[CollisionIndex].pEntityB = NULL;
                    m_CollisionSoundList[CollisionIndex].SurfaceA = AE_SURFACE_TYPE_LAST;
                    m_CollisionSoundList[CollisionIndex].SurfaceB = AE_SURFACE_TYPE_LAST;
                    m_CollisionSoundList[CollisionIndex].pSound = NULL;

                    m_CollisionSoundList[CollisionIndex].SoundStatus = COLLISION_SOUND_INACTIVE;

                    m_nActiveCollisionSounds--;
                    return;
                }
            }
        }
        break;
    }
}

float CAECollisionAudioEntity::GetSurfaceHardnessVolumeOffset(UInt8 Surface)
{
    return CMaths::Log10(gCollisionLookup[Surface][AE_COLLISION_SURFACE_HARDNESS] / 100.0f) * 20.0f;
}

void CAECollisionAudioEntity::PlayOneShotCollisionSound(CEntity *pEntityA, CEntity *pEntityB, UInt8 SurfaceA,
                                                        UInt8 SurfaceB, float fImpulseMagnitude, CVector &vPosition)
{
    UInt8 Surface, OtherSurface;
    short SoundID, BankSlotID;
    Int16 PlayPercentage;
    float fVolume, fSurfaceImpulseMagnitude;
    CEntity *pEntity, *pOtherEntity;
    CAESound newSound;
    CAESound *pSound;

    for (int i = 0; i < 2; i++)
    {
        if (i == 0)
        {
            Surface = SurfaceA;
            OtherSurface = SurfaceB;
            pEntity = pEntityA;
            pOtherEntity = pEntityB;
        }
        else
        {
            Surface = SurfaceB;
            OtherSurface = SurfaceA;
            pEntity = pEntityB;
            pOtherEntity = pEntityA;
        }

        if (Surface >= AE_SURFACE_TYPE_LAST)
            continue;

        BankSlotID = SND_BANK_SLOT_COLLISIONS;

        if (Surface == AE_SURFACE_TYPE_POOL_BALL && OtherSurface == AE_SURFACE_TYPE_POOL_BALL)
        {
            if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_SCRIPT_POOL_MINIGAME, SND_BANK_SLOT_MISSION4))
                return;
            fImpulseMagnitude *= 5.0f;
            BankSlotID = SND_BANK_SLOT_MISSION4;
        }
        else if (Surface == AE_SURFACE_TYPE_POOL_BALL || OtherSurface == AE_SURFACE_TYPE_POOL_BALL)
            return;
        else
        {
            switch (Surface)
            {
            case AE_SURFACE_TYPE_BASKETBALL:
                if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_SCRIPT_BASKETBALL, SND_BANK_SLOT_MISSION4))
                    return;
                BankSlotID = SND_BANK_SLOT_MISSION4;
                break;
            case AE_SURFACE_TYPE_PUNCHBAG:
                if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_SCRIPT_GYM, SND_BANK_SLOT_MISSION4))
                    return;
                BankSlotID = SND_BANK_SLOT_MISSION4;
                break;
            }
        }

        SoundID = ChooseCollisionSoundID(Surface);
        if (SoundID == -1)
            continue;

        fSurfaceImpulseMagnitude = fImpulseMagnitude * gCollisionLookup[OtherSurface][AE_COLLISION_SURFACE_HARDNESS];
        fSurfaceImpulseMagnitude /= 100.0f;

        if (Surface == AE_SURFACE_TYPE_BMX && OtherSurface == SURFACE_TYPE_PED)
            fSurfaceImpulseMagnitude *= 10.0f;

        PlayPercentage = 100 - MIN((int)CMaths::Floor(fSurfaceImpulseMagnitude * 500.0f), 100);
        if (PlayPercentage > 99)
            continue;

        fVolume = m_pAudioEventVolumes[AUDIO_EVENT_GENERAL_COLLISION] + -3.0f;

        if (PlayPercentage > gCollisionLookup[Surface][AE_COLLISION_SURFACE_MAX_START_PERCENTAGE])
        {
            fVolume +=
                CMaths::Log10((float)(100 - PlayPercentage) /
                              (float)(100 - gCollisionLookup[Surface][AE_COLLISION_SURFACE_MAX_START_PERCENTAGE])) *
                20.0f;
            PlayPercentage = gCollisionLookup[Surface][AE_COLLISION_SURFACE_MAX_START_PERCENTAGE];
        }

        if (fVolume > AE_VOLUME_SILENT_DB)
        {
            newSound.Initialise(BankSlotID, SoundID, this, vPosition, fVolume, 2.0f, 1.0f, 1.0f, 0,
                                SOUND_REQUEST_UPDATES | SOUND_START_PERCENTAGE | SOUND_ROLLED_OFF, 0.02f,
                                PlayPercentage);
            pSound = AESoundManager.RequestNewSound(&newSound);
            AddCollisionSoundIDToHistory(Surface, SoundID);

            if (pSound)
                AddCollisionSoundToList(pEntity, pOtherEntity, SurfaceA, SurfaceB, pSound, COLLISION_SOUND_ONE_SHOT);
        }
    }
}

void CAECollisionAudioEntity::PlayLoopingCollisionSound(CEntity *pEntityA, CEntity *pEntityB, UInt8 SurfaceA,
                                                        UInt8 SurfaceB, float fImpulseMagnitude, CVector &vPosition,
                                                        Bool8 bForceLooping)
{
    short SoundID;
    float fRelSpeed = 0.0f, fScalingFactor = 0.0f, fVolume = AE_VOLUME_SILENT_DB, fRelativeFrequency = 0.0f;
    CAESound newSound;
    CAESound *pSound;

    // the cars' relative speed: the larger of their move and turn speeds' differences; against anything but a ped,
    // the first entity's own speed
    if (SurfaceA == SURFACE_TYPE_CAR && SurfaceB == SURFACE_TYPE_CAR)
    {
        fRelSpeed = CMaths::Sqrt(
            MAX((((CPhysical *)pEntityA)->m_vecMoveSpeed - ((CPhysical *)pEntityB)->m_vecMoveSpeed).MagnitudeSqr(),
                (((CPhysical *)pEntityA)->m_vecTurnSpeed - ((CPhysical *)pEntityB)->m_vecTurnSpeed).MagnitudeSqr()));
    }
    else if ((SurfaceB != SURFACE_TYPE_PED && SurfaceA == SURFACE_TYPE_CAR) ||
             (SurfaceB == SURFACE_TYPE_CAR && SurfaceA != SURFACE_TYPE_PED))
    {
        fRelSpeed = CMaths::Sqrt(MAX(((CPhysical *)pEntityA)->m_vecMoveSpeed.MagnitudeSqr(),
                                     ((CPhysical *)pEntityA)->m_vecTurnSpeed.MagnitudeSqr()));
    }

    if (fRelSpeed != 0.0f)
    {
        fScalingFactor = fRelSpeed * ((float)gCollisionLookup[SurfaceA][AE_COLLISION_SURFACE_HARDNESS] *
                                      gCollisionLookup[SurfaceB][AE_COLLISION_SURFACE_HARDNESS] / 10000.0f);
        fScalingFactor = MIN(CMaths::Sqrt(fScalingFactor) * 3.0f, 0.3f);

        if (bForceLooping)
            fScalingFactor /= 6.0f;

        fVolume = m_pAudioEventVolumes[AUDIO_EVENT_GENERAL_COLLISION] +
                  CMaths::Log10(MIN(fScalingFactor / 0.75f, 1.0f)) * 20.0f;
    }

    fRelativeFrequency = MAX(fScalingFactor, 0.75f) * 0.8f;

    if (g_surfaceInfos.IsAudioGrass(SurfaceA) || g_surfaceInfos.IsAudioGrass(SurfaceB))
        SoundID = SND_GENRL_COLLISIONS_GRASS_SKID;
    else if (g_surfaceInfos.IsAudioWater(SurfaceA) || g_surfaceInfos.IsAudioWater(SurfaceB))
        SoundID = SND_GENRL_COLLISIONS_WATER_LOOP;
    else if (g_surfaceInfos.IsAudioMetal(SurfaceA) || g_surfaceInfos.IsAudioMetal(SurfaceB))
        SoundID = SND_GENRL_COLLISIONS_METAL_SCRAPE;
    else
        SoundID = SND_GENRL_COLLISIONS_GRAVEL_SKID;

    newSound.Initialise(SND_BANK_SLOT_COLLISIONS, SoundID, this, vPosition, fVolume, 2.0f, fRelativeFrequency, 1.0f, 0,
                        SOUND_REQUEST_UPDATES, 0.0f, 0);
    pSound = AESoundManager.RequestNewSound(&newSound);

    if (pSound)
        AddCollisionSoundToList(pEntityA, pEntityB, SurfaceA, SurfaceB, pSound, COLLISION_SOUND_LOOPING);
}

void CAECollisionAudioEntity::PlayBulletHitCollisionSound(UInt8 HitSurface, CVector &vPosition, float fAngleOfIncidence)
{
    short SoundID = -1;
    float fVolume, fRolloff = 1.5f;
    CAESound newSound;

    if (HitSurface >= AE_SURFACE_TYPE_LAST)
        return;

    fVolume = m_pAudioEventVolumes[AUDIO_EVENT_BULLET_HIT];

    if (HitSurface == SURFACE_TYPE_PED)
    {
        do
            SoundID =
                CAEAudioUtility::GetRandomNumberInRange(SND_GENRL_BULLET_HITS_BULPED1L, SND_GENRL_BULLET_HITS_BULPED3L);
        while (SoundID == m_nLastBulletHitSoundID);
    }
    else if (g_surfaceInfos.IsAudioWater(HitSurface))
    {
        do
            SoundID =
                CAEAudioUtility::GetRandomNumberInRange(SND_GENRL_BULLET_HITS_BULWAT01, SND_GENRL_BULLET_HITS_BULWAT03);
        while (SoundID == m_nLastBulletHitSoundID);
        fVolume += 6.0f;
        fRolloff = 2.0f;
    }
    else if (g_surfaceInfos.IsAudioWood(HitSurface))
    {
        do
            SoundID =
                CAEAudioUtility::GetRandomNumberInRange(SND_GENRL_BULLET_HITS_BULWOD1L, SND_GENRL_BULLET_HITS_BULWOD3L);
        while (SoundID == m_nLastBulletHitSoundID);
    }
    else if (g_surfaceInfos.IsAudioMetal(HitSurface))
    {
        if (CAEAudioUtility::ResolveProbability((90.0f - fAngleOfIncidence) / 180.0f))
        {
            do
                SoundID = CAEAudioUtility::GetRandomNumberInRange(SND_GENRL_BULLET_HITS_BULRMT1L,
                                                                  SND_GENRL_BULLET_HITS_BULRMT3L);
            while (SoundID == m_nLastBulletHitSoundID);
        }
        else
        {
            do
                SoundID = CAEAudioUtility::GetRandomNumberInRange(SND_GENRL_BULLET_HITS_BULIMT1L,
                                                                  SND_GENRL_BULLET_HITS_BULIMT3L);
            while (SoundID == m_nLastBulletHitSoundID);
        }
    }
    else if (g_surfaceInfos.IsAudioConcrete(HitSurface) || g_surfaceInfos.IsAudioGravel(HitSurface) ||
             g_surfaceInfos.IsAudioTile(HitSurface))
    {
        do
            SoundID =
                CAEAudioUtility::GetRandomNumberInRange(SND_GENRL_BULLET_HITS_BULWAL1L, SND_GENRL_BULLET_HITS_BULWAL3L);
        while (SoundID == m_nLastBulletHitSoundID);
    }
    else
    {
        do
            SoundID =
                CAEAudioUtility::GetRandomNumberInRange(SND_GENRL_BULLET_HITS_BULDIR01, SND_GENRL_BULLET_HITS_BULDIR03);
        while (SoundID == m_nLastBulletHitSoundID);
    }

    if (SoundID >= 0)
    {
        newSound.Initialise(SND_BANK_SLOT_BULLET_HITS, SoundID, this, vPosition, fVolume, fRolloff, 1.0f, 1.0f, 0, 0,
                            0.02f, 0);
        AESoundManager.RequestNewSound(&newSound);
        m_nLastBulletHitSoundID = SoundID;
    }
}

void CAECollisionAudioEntity::UpdateLoopingCollisionSound(CAESound *pSound, CEntity *pEntityA, CEntity *pEntityB,
                                                          UInt8 SurfaceA, UInt8 SurfaceB, float fImpulseMagnitude,
                                                          CVector &vPosition, Bool8 bForceLooping)
{
    float fRelSpeed, fScalingFactor, fVolume, fCurrentVolume, fRelativeFrequency;
    float fCurrentRelativeFrequency;

    // the cars' relative speed: the larger of their move and turn speeds' differences; against anything but a ped,
    // the first entity's own speed
    if (SurfaceA == SURFACE_TYPE_CAR && SurfaceB == SURFACE_TYPE_CAR)
    {
        fRelSpeed = CMaths::Sqrt(
            MAX((((CPhysical *)pEntityA)->m_vecMoveSpeed - ((CPhysical *)pEntityB)->m_vecMoveSpeed).MagnitudeSqr(),
                (((CPhysical *)pEntityA)->m_vecTurnSpeed - ((CPhysical *)pEntityB)->m_vecTurnSpeed).MagnitudeSqr()));
    }
    else if ((SurfaceB != SURFACE_TYPE_PED && SurfaceA == SURFACE_TYPE_CAR) ||
             (SurfaceB == SURFACE_TYPE_CAR && SurfaceA != SURFACE_TYPE_PED))
    {
        fRelSpeed = CMaths::Sqrt(MAX(((CPhysical *)pEntityA)->m_vecMoveSpeed.MagnitudeSqr(),
                                     ((CPhysical *)pEntityA)->m_vecTurnSpeed.MagnitudeSqr()));
    }
    else
        fRelSpeed = 0.0f;

    fScalingFactor = fRelSpeed * ((float)gCollisionLookup[SurfaceA][AE_COLLISION_SURFACE_HARDNESS] *
                                  gCollisionLookup[SurfaceB][AE_COLLISION_SURFACE_HARDNESS] / 10000.0f);
    fScalingFactor = MIN(fScalingFactor * 3.0f, 1.0f);

    if (bForceLooping)
        fScalingFactor /= 6.0f;

    fVolume =
        m_pAudioEventVolumes[AUDIO_EVENT_GENERAL_COLLISION] + CMaths::Log10(MIN(fScalingFactor / 0.75f, 1.0f)) * 20.0f;
    fRelativeFrequency = MAX(fScalingFactor, 0.75f) * 0.8f;

    fCurrentVolume = pSound->GetEmittedVolume();
    if (fVolume > fCurrentVolume)
        pSound->SetEmittedVolume(MIN(fCurrentVolume + 1.0f, fVolume));
    else if (fVolume < fCurrentVolume)
        pSound->SetEmittedVolume(MAX(fCurrentVolume + -1.0f, fVolume));

    fCurrentRelativeFrequency = pSound->GetRelativeFrequency();
    if (fRelativeFrequency > fCurrentRelativeFrequency)
        pSound->SetRelativeFrequency(MIN(fCurrentRelativeFrequency + 0.1f, fRelativeFrequency));
    else if (fRelativeFrequency < fCurrentRelativeFrequency)
        pSound->SetRelativeFrequency(MAX(fCurrentRelativeFrequency + -0.1f, fRelativeFrequency));

    pSound->SetPosition(vPosition);
}

Int8 CAECollisionAudioEntity::GetCollisionSoundStatus(CEntity *pEntityA, CEntity *pEntityB, UInt8 SurfaceA,
                                                      UInt8 SurfaceB, int *pCollisionIndex)
{
    Int8 SoundStatus = COLLISION_SOUND_INACTIVE;
    int CollisionIndex;

    for (CollisionIndex = 0; CollisionIndex < MAX_COLLISION_SOUNDS; CollisionIndex++)
    {
        if ((m_CollisionSoundList[CollisionIndex].pEntityA == pEntityA &&
             m_CollisionSoundList[CollisionIndex].pEntityB == pEntityB) ||
            (m_CollisionSoundList[CollisionIndex].pEntityA == pEntityB &&
             m_CollisionSoundList[CollisionIndex].pEntityB == pEntityA))
        {
            SoundStatus = m_CollisionSoundList[CollisionIndex].SoundStatus;
            if (SoundStatus == COLLISION_SOUND_LOOPING)
                break;
        }
    }

    *pCollisionIndex = CollisionIndex;
    return SoundStatus;
}

short CAECollisionAudioEntity::ChooseCollisionSoundID(UInt8 Surface)
{
    short SoundID = gCollisionLookup[Surface][AE_COLLISION_SURFACE_FIRST_SOUND_ID];

    if (gCollisionLookup[Surface][AE_COLLISION_SURFACE_FIRST_SOUND_ID] !=
        gCollisionLookup[Surface][AE_COLLISION_SURFACE_LAST_SOUND_ID])
    {
        do
            SoundID =
                CAEAudioUtility::GetRandomNumberInRange(gCollisionLookup[Surface][AE_COLLISION_SURFACE_FIRST_SOUND_ID],
                                                        gCollisionLookup[Surface][AE_COLLISION_SURFACE_LAST_SOUND_ID]);
        while (SoundID == m_CollisionSoundIDHistory[Surface]);
    }

    return SoundID;
}

void CAECollisionAudioEntity::AddCollisionSoundIDToHistory(UInt8 Surface, short SoundID)
{
    m_CollisionSoundIDHistory[Surface] = SoundID;
}

void CAECollisionAudioEntity::AddCollisionSoundToList(CEntity *pEntityA, CEntity *pEntityB, UInt8 SurfaceA,
                                                      UInt8 SurfaceB, CAESound *pSound, int SoundStatus)
{
    for (int CollisionIndex = 0; CollisionIndex < MAX_COLLISION_SOUNDS; CollisionIndex++)
    {
        if (m_CollisionSoundList[CollisionIndex].pSound == NULL)
        {
            m_CollisionSoundList[CollisionIndex].pEntityA = pEntityA;
            m_CollisionSoundList[CollisionIndex].pEntityB = pEntityB;
            m_CollisionSoundList[CollisionIndex].SurfaceA = SurfaceA;
            m_CollisionSoundList[CollisionIndex].SurfaceB = SurfaceB;
            m_CollisionSoundList[CollisionIndex].pSound = pSound;
            m_CollisionSoundList[CollisionIndex].SoundStatus = SoundStatus;

            if (SoundStatus == COLLISION_SOUND_LOOPING)
                m_CollisionSoundList[CollisionIndex].LoopStopTimeMs =
                    CTimer::GetTimeInMilliseconds() + COLLISION_LOOP_STOP_DELAY_MS;
            else
                m_CollisionSoundList[CollisionIndex].LoopStopTimeMs = 0;

            m_nActiveCollisionSounds++;
            return;
        }
    }
}
