#include "stuntjump.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "../Audio/PC/GlobalSpeechContexts.h"
#include "../Core/Camera.h"
#include "../Core/Stats.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../FrontEnd/hud.h"
#include "../Peds/PlayerPed.h"
#include "../Text/messages.h"
#include "../Text/text.h"
#include "../Vehicles/Vehicle.h"

// names ours, not the original's (unconfirmed)
#define STUNTJUMP_MIN_SPEED 20.0f  // the speed (the move speed per frame times 50) a jump starts at
#define STUNTJUMP_TIME_SCALE 0.3f  // the slow motion during the jump
#define STUNTJUMP_MIN_AIR_TIME 100  // ms in the air before a collision ends the jump
#define STUNTJUMP_PASSENGER_SPEECH_TIME 1000  // ms into the jump a passenger speaks
#define STUNTJUMP_LANDED_WAIT 300  // ms after landing before the camera and time scale come back
#define STUNTJUMP_ALL_DONE_REWARD 10000  // the score for completing the last jump
#define STUNTJUMP_MESSAGE_DURATION 5000  // ms the jump message stays up
#define STUNTJUMP_REWARD_MESSAGE_DURATION 6000  // ms the reward message stays up

CStuntJumpPool *CStuntJumpManager::mp_poolStuntJumps;
CStuntJump *CStuntJumpManager::mp_Active;
bool CStuntJumpManager::m_bActive;
bool CStuntJumpManager::m_bHitReward;
int32 CStuntJumpManager::m_iTimer;
CStuntJumpManager::JumpState CStuntJumpManager::m_jumpState;
int32 CStuntJumpManager::m_iNumJumps;
int32 CStuntJumpManager::m_iNumCompleted;

bool CBoundBox::IsPointWithin(const CVector &vecTest)
{
    if (vecTest.x >= m_vecMin.x && vecTest.y >= m_vecMin.y && vecTest.z >= m_vecMin.z && vecTest.x <= m_vecMax.x &&
        vecTest.y <= m_vecMax.y && vecTest.z <= m_vecMax.z)
    {
        return true;
    }

    return false;
}

void CStuntJumpManager::Init()
{
    mp_poolStuntJumps = new CStuntJumpPool(NUM_STUNT_JUMPS, "Stunt Jumps");
    m_bActive = true;
}

void CStuntJumpManager::Shutdown()
{
    delete mp_poolStuntJumps;
    mp_poolStuntJumps = NULL;
}

void CStuntJumpManager::ShutdownForRestart()
{
    mp_poolStuntJumps->Empty();

    mp_Active = NULL;
    m_bHitReward = false;
    m_iTimer = 0;
    m_jumpState = JUMP_INACTIVE;
    m_iNumJumps = 0;
    m_iNumCompleted = 0;
}

void CStuntJumpManager::Update()
{
    if (mp_poolStuntJumps == NULL)
        return;

    CPed *pPlayerPed = FindPlayerPed(-1);
    CVehicle *pVehicle = pPlayerPed->m_pMyVehicle;
    CPlayerInfo *pPlayerInfo = &CWorld::Players[CWorld::PlayerInFocus];

    switch (m_jumpState)
    {
    case JUMP_INACTIVE:
    {
        if (!m_bActive)
            return;

        if (pPlayerInfo->PlayerState != CPlayerInfo::PLAYERSTATE_PLAYING)
            return;

        // The flag first: its 32-bit load and `ands` sit in the second, predicated block (the line table's columns
        // put the flag's test before the null test, inside parentheses).
        if (!(pPlayerPed->m_nPedFlags.bInVehicle) || pVehicle == NULL)
            return;

        if (pVehicle->GetVehicleAppearance() == APR_BOAT)
            return;

        if (pVehicle->pDriver != pPlayerPed)
            return;

        if (pVehicle->GetVehicleAppearance() == APR_PLANE || pVehicle->GetVehicleAppearance() == APR_HELI)
            return;

        if (pVehicle->m_nNoOfCollisionRecords != 0)
            return;

        float fCarSpeed = pVehicle->GetMoveSpeed().Magnitude() * 50.0f;

        if (fCarSpeed >= STUNTJUMP_MIN_SPEED)
        {
            for (int32 i = 0; i < NUM_STUNT_JUMPS; i++)
            {
                if (!mp_poolStuntJumps->GetIsFree(i))
                {
                    CStuntJump *p_stuntJump = mp_poolStuntJumps->GetSlot(i);

                    if (p_stuntJump->m_bbStart.IsPointWithin(pVehicle->GetPosition()))
                    {
                        m_jumpState = JUMP_JUMPING;
                        mp_Active = p_stuntJump;
                        m_iTimer = 0;
                        m_bHitReward = false;

                        if (!p_stuntJump->m_bFound)
                        {
                            p_stuntJump->m_bFound = true;
                            CStats::IncrementStat(UNIQUE_JUMPS_FOUND, 1.0f);
                        }

                        CTimer::SetTimeScale(STUNTJUMP_TIME_SCALE);
                        TheCamera.SetCamPositionForFixedMode(mp_Active->m_vecCamera, CVector(0.0f, 0.0f, 0.0f));
                        TheCamera.TakeControl(pVehicle, CCam::MODE_FIXED, CCamera::TRANS_JUMP_CUT, 1);
                    }
                }
            }
        }
        break;
    }
    case JUMP_JUMPING:
    {
        if (mp_Active == NULL)
        {
            m_jumpState = JUMP_INACTIVE;
            return;
        }

        bool bRestore = false;

        // Not `!= 0 && >= 100` with the arms swapped: this order makes the `true` arm InstCombine's first way into the
        // `if (bRestore)` join, so the join's phi is the only one sliced to i1 and the bool stays i8 in this arm (the
        // `orn`). JumpThreading then copies the branch on that phi into the block after the inlined IsPointWithin, so
        // the hit block keeps a test of its own, which is what arm64 lays out after the function. The lines the line
        // table leaves between this arm and the test are the `else`.
        if (pVehicle->m_nNoOfCollisionRecords == 0 || m_iTimer < STUNTJUMP_MIN_AIR_TIME)
        {
            if (pPlayerInfo->PlayerState != CPlayerInfo::PLAYERSTATE_PLAYING)
                bRestore = true;

            // The null test leaves no code (pVehicle was dereferenced on every path here), but the columns have it:
            // the load at the flag's column, the `orn` at the `||`'s, as in the JUMP_INACTIVE case.
            if (!(pPlayerPed->m_nPedFlags.bInVehicle) || pVehicle == NULL)
                bRestore = true;

            if (pVehicle->GetStatus() == STATUS_WRECKED || pVehicle->m_nVehicleFlags.bIsDrowning ||
                pVehicle->m_nPhysicalFlags.bIsInWater)
                bRestore = true;

            if (mp_Active->m_bbEnd.IsPointWithin(pVehicle->GetPosition()))
                m_bHitReward = true;
        }
        else
        {
            bRestore = true;
        }

        if (bRestore)
        {
            m_jumpState = JUMP_LANDED;
            m_iTimer = 0;
        }

        Int32 OldTimer = m_iTimer;
        m_iTimer += CTimer::GetTimeElapsedInMilliseconds();

        if (OldTimer <= STUNTJUMP_PASSENGER_SPEECH_TIME && m_iTimer > STUNTJUMP_PASSENGER_SPEECH_TIME &&
            FindPlayerVehicle(-1, false))
        {
            CPed *pPassenger = FindPlayerVehicle(-1, false)->PickRandomPassenger();
            if (pPassenger)
                pPassenger->Say(CONTEXT_GLOBAL_CAR_JUMP, 0, 1.0f, false, false, false);
        }
        break;
    }
    case JUMP_LANDED:
    {
        m_iTimer += CTimer::GetTimeElapsedInMilliseconds();

        if (m_iTimer < STUNTJUMP_LANDED_WAIT)
            return;

        CTimer::SetTimeScale(1.0f);
        TheCamera.RestoreWithJumpCut();

        if (m_bHitReward && !mp_Active->m_bPassed)
        {
            mp_Active->m_bPassed = true;
            m_iNumCompleted++;

            int32 iScore;
            CStats::IncrementStat(UNIQUE_JUMPS_DONE, 1.0f);

            if (m_iNumCompleted == m_iNumJumps)
                iScore = STUNTJUMP_ALL_DONE_REWARD;
            else
                iScore = mp_Active->m_iScore;

            pPlayerInfo->Score += iScore;

            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PART_MISSION_COMPLETE, 0.0f, 1.0f);

            GxtChar *pString = TheText.Get("USJ");
            if (pString)
                CMessages::AddBigMessageQ(pString, STUNTJUMP_MESSAGE_DURATION, 4);

            if (m_iNumCompleted == m_iNumJumps)
            {
                pString = TheText.Get("USJ_ALL");
                if (pString)
                    CHud::SetHelpMessage("USJ_ALL", pString, false, false, false, 0);
            }

            pString = TheText.Get("REWARD");
            if (pString)
                CMessages::AddBigMessageWithNumber(pString, STUNTJUMP_REWARD_MESSAGE_DURATION, 5, iScore, -1, -1, -1,
                                                   -1, -1);
        }

        m_jumpState = JUMP_INACTIVE;
        mp_Active = NULL;
        break;
    }
    }
}

void CStuntJumpManager::Render()
{
}

int32 CStuntJumpManager::AddOne(const CBoundBox &r_bbStart, const CBoundBox &r_bbEnd, const CVector &r_vecCamera,
                                int32 iScore)
{
    CStuntJump *p_newStuntJump;

    if (mp_poolStuntJumps)
    {
        p_newStuntJump = mp_poolStuntJumps->New();

        if (p_newStuntJump)
        {
            p_newStuntJump->m_bbStart = r_bbStart;
            p_newStuntJump->m_bbEnd = r_bbEnd;
            p_newStuntJump->m_vecCamera = r_vecCamera;
            p_newStuntJump->m_bPassed = false;
            p_newStuntJump->m_bFound = false;
            p_newStuntJump->m_iScore = iScore;

            m_iNumJumps++;

            return mp_poolStuntJumps->GetJustIndex(p_newStuntJump);
        }
    }

    return -1;
}

void CStuntJumpManager::SetActive(bool bNewState)
{
    m_bActive = bNewState;
}
