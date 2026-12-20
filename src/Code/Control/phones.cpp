#include "phones.h"
#include "../Animation/AnimBlendAssociation.h"
#include "../Animation/AnimManager.h"
#include "../Animation/RpAnimBlend.h"
#include "../Buildings/Building.h"
#include "../Core/Camera.h"
#include "../Core/General.h"
#include "../Core/ModelIndices.h"
#include "../Core/Pad.h"
#include "../Core/Pools.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Maths/Vector2D.h"
#include "../Peds/PlayerPed.h"
#include "../Text/messages.h"
#include "../Vehicles/Vehicle.h"

// names ours, not the original's (unconfirmed)
#define PHONE_MESSAGE_DURATION 3000  // ms each of a call's messages stays up
#define PHONE_SAFE_RANGE 10000.0f  // MakePlayerSafe's range while on the phone
#define PHONE_RING_PERIOD 1880  // ms per half cycle of a ringing phone (on, then off)
#define PHONE_RING_SHAKE_SCALE 16000.0f  // divides the random wobble a ringing phone's matrix gets
#define PHONE_PICKUP_FACING_DOT -0.85f  // how squarely the player must face the phone to pick it up
#define PHONE_RING_AGAIN_TIME 60000  // ms a repeating message stays quiet before ringing again
#define PHONE_NEARBY_OFF_DIST_SQR 10000.0f  // a phone stops being nearby past 100 m from the camera
#define PHONE_NEARBY_ON_DIST_SQR 6400.0f  // and becomes nearby within 80 m

static UInt32 PhoneEnableControlsTimer;
static bool bDisplayingPhoneMessage;
static CPhone *pPhoneDisplayingMessages;
static bool bPickingUpPhone;
static CPed *pCallBackPed;

// The player has picked up: queue the phone's messages (3 s each, controls stay off until they're done), and leave
// the phone quiet for good (message once) or quiet until Update rings it again 60 s later (repeatedly)
void PhonePickUpCB(CAnimBlendAssociation *pAnim, void *pData)
{
    CPhone *pPhone = (CPhone *)pData;
    uint16 TotalPhoneMessageTime = 0;

    for (uint16 Message = 0; Message < 6; Message++)
    {
        if (pPhone->apMessages[Message])
        {
            CMessages::AddMessage("", pPhone->apMessages[Message], PHONE_MESSAGE_DURATION, 0, true);
            TotalPhoneMessageTime += PHONE_MESSAGE_DURATION;
        }
    }

    PhoneEnableControlsTimer = CTimer::GetTimeInMilliseconds() + TotalPhoneMessageTime;
    bDisplayingPhoneMessage = true;
    pPhoneDisplayingMessages = pPhone;
    bPickingUpPhone = false;

    if (pPhone->nState == SCRIPT_RINGING_MESSAGEONCE)
    {
        pPhone->nState = SCRIPT_QUIET_MESSAGEONCE;
    }
    else
    {
        pPhone->nState = SCRIPT_QUIET_MESSAGEREPEATEDLY;
        pPhone->TimeStuffHappened = CTimer::GetTimeInMilliseconds();
    }

    pCallBackPed->SetMoveState(PEDMOVE_STILL);
    CAnimManager::BlendAnimation((RpClump *)pCallBackPed->m_pRwObject, pCallBackPed->m_motionAnimGroup, ANIM_STD_IDLE,
                                 8.0f);

    if (pAnim->GetBlendAmount() > 0.5f && pCallBackPed)
        CAnimManager::BlendAnimation((RpClump *)pCallBackPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_PHONE_TALK, 8.0f);

    pCallBackPed = NULL;
}

void PhonePutDownCB(CAnimBlendAssociation *pAnim, void *pData)
{
    CPed *pPed = (CPed *)pData;

    pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
    pAnim->SetBlendDelta(-1000.0f);
    CPad::GetPad(0)->EnableControlsPhones();

    if (pAnim->GetBlendAmount() > 0.5f)
        pPed->m_nPedFlags.bUpdateAnimHeading = true;

    if (pPed->GetPedState() == PED_MAKE_PHONECALL)
        pPed->SetPedState(PED_IDLE);
}

// After the callbacks: the statics they use come first in .bss
CPhoneInfo gPhoneInfo;

CPhoneInfo::CPhoneInfo()
{
}

CPhoneInfo::~CPhoneInfo()
{
}

CPhone::CPhone()
{
}

CPhone::~CPhone()
{
}

void CPhoneInfo::Initialise()
{
    CBuildingPool &BuildingPool = CPools::GetBuildingPool();
    CBuilding *pBuilding;
    Int32 i;

    bDisplayingPhoneMessage = false;
    pPhoneDisplayingMessages = NULL;
    bPickingUpPhone = false;
    pCallBackPed = NULL;

    nNumPhones = 0;
    nNumScriptPhones = 0;

    i = BuildingPool.GetSize();
    while (i--)
    {
        pBuilding = BuildingPool.GetSlot(i);
        if (pBuilding)
        {
            if (pBuilding->GetModelIndex() == MI_PHONEBOOTH1)
            {
                ms_aPhone[nNumPhones].nState = VACANT;
                ms_aPhone[nNumPhones].vecPosition = pBuilding->GetPosition();
                ms_aPhone[nNumPhones].pEntity = pBuilding;
                nNumPhones++;
            }
        }
    }
}

void CPhoneInfo::Shutdown()
{
    nNumPhones = 0;
    nNumScriptPhones = 0;
}

int32 CPhoneInfo::FindNearestFreePhone(CVector *vecPos)
{
    // fDistance's initialiser matters: without it mem2reg promotes it on its quick path, which swaps the loop's
    // phis (docs/symptoms/mem2reg-phi-order.md)
    Int32 nNearestPhoneIndex = -1, i;
    float fNearest = 60.0f, fDistance = 0.0f;
    CVector vecOffset;

    for (i = 0; i < nNumPhones; i++)
    {
        if (gPhoneInfo.ms_aPhone[i].nState == VACANT)
        {
            vecOffset.x = ms_aPhone[i].vecPosition.x - vecPos->x;
            vecOffset.y = ms_aPhone[i].vecPosition.y - vecPos->y;
            vecOffset.z = 0.0f;
            fDistance = vecOffset.Magnitude();
            if (fDistance < fNearest)
            {
                nNearestPhoneIndex = i;
                fNearest = fDistance;
            }
        }
    }

    return nNearestPhoneIndex;
}

void CPhoneInfo::Update()
{
    Int32 i;
    float PlayerX, PlayerY, NewHeading, DistSqr;
    CVector2D vecDiff;
    bool bPlayerOnFoot;
    bool bIsRinging, bWasRinging;
    UInt32 NewVal, OldVal;
    CAnimBlendAssociation *pAnim;
    CPlayerPed *pPlayerPed = FindPlayerPed(-1);
    CPlayerInfo *pPlayer = &CWorld::Players[CWorld::PlayerInFocus];

    if (bDisplayingPhoneMessage && CTimer::GetTimeInMilliseconds() > PhoneEnableControlsTimer)
    {
        pAnim = NULL;
        pPlayer->MakePlayerSafe(false, PHONE_SAFE_RANGE);

        TheCamera.SetWideScreenOff();

        bDisplayingPhoneMessage = false;
        pPhoneDisplayingMessages = NULL;

        pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPlayerPed->m_pRwObject, ANIM_STD_PHONE_TALK);
        if (pAnim && pAnim->GetBlendAmount() > 0.5f)
        {
            pAnim = CAnimManager::BlendAnimation((RpClump *)pPlayerPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_PHONE_OUT,
                                                 8.0f);
            pAnim->ClearFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
            pAnim->SetFinishCallback(PhonePutDownCB, pPlayerPed);
        }
        else
        {
            CPad::GetPad(0)->EnableControlsPhones();
            if (pPlayerPed->GetPedState() == PED_MAKE_PHONECALL)
                pPlayerPed->SetPedState(PED_IDLE);
        }
    }

    if (FindPlayerVehicle(-1, false))
    {
        bPlayerOnFoot = false;
        PlayerX = FindPlayerVehicle(-1, false)->GetPosition().x;
        PlayerY = FindPlayerVehicle(-1, false)->GetPosition().y;
    }
    else
    {
        bPlayerOnFoot = true;
        PlayerX = pPlayerPed->GetPosition().x;
        PlayerY = pPlayerPed->GetPosition().y;
    }

    for (i = 0; i < nNumScriptPhones; i++)
    {
        if (ms_aPhone[i].bNearBy)
        {
            // every state is listed, and the order of the labels matters: their removal sets the case list (and so the
            // literal pool). `case X: break;` goes in SimplifyCFG's first sweep, the stacked group a sweep later. The
            // binary shows only one stacked group of two or three labels and one lone label before the ringing cases
            switch (ms_aPhone[i].nState)
            {
            case VACANT:
            case OCCUPIED:
            case DESTROYED:
                break;
            case SCRIPT_DISABLED:
                break;
            // ringing: the phone wobbles in alternate 1.88 s spells, and a player on foot within 1 m of it, roughly
            // along the reverse of its forward axis, answers it
            case SCRIPT_RINGING_MESSAGEONCE:
            case SCRIPT_RINGING_MESSAGEREPEATEDLY:
            case SCRIPT_RINGING_MESSAGEREPEATEDLY_ALREADY:
                // bWasRinging and OldVal are in the DWARF with no location, so whatever used them left no code; how
                // bIsRinging is cleared here doesn't show either (`NewVal = 0;` in the else builds the same)
                if (!bPickingUpPhone)
                {
                    NewVal = CTimer::GetTimeInMilliseconds() / PHONE_RING_PERIOD;
                    bIsRinging = NewVal & 1;
                }
                else
                    bIsRinging = false;
                if (bIsRinging)
                    ms_aPhone[i].pEntity->GetMatrix().zz =
                        1.0f + (CGeneral::GetRandomNumber() & 1023) / PHONE_RING_SHAKE_SCALE;
                else
                    ms_aPhone[i].pEntity->GetMatrix().zz = 1.0f;
                ms_aPhone[i].pEntity->UpdateRwMatrix();
                ms_aPhone[i].pEntity->UpdateRwFrame();

                if (!bPickingUpPhone && bPlayerOnFoot && pPlayerPed->IsPedInControl() == true)
                {
                    if (ABS(PlayerX - ms_aPhone[i].vecPosition.x) < 1.0f &&
                        ABS(PlayerY - ms_aPhone[i].vecPosition.y) < 1.0f)
                    {
                        vecDiff.x = PlayerX - ms_aPhone[i].vecPosition.x;
                        vecDiff.y = PlayerY - ms_aPhone[i].vecPosition.y;
                        if ((vecDiff.x * ms_aPhone[i].pEntity->GetMatrix().xy +
                             vecDiff.y * ms_aPhone[i].pEntity->GetMatrix().yy) /
                                vecDiff.Magnitude() <
                            PHONE_PICKUP_FACING_DOT)
                        {
                            NewHeading = CGeneral::GetATanOfXY(PlayerX - ms_aPhone[i].pEntity->GetPosition().x,
                                                               PlayerY - ms_aPhone[i].pEntity->GetPosition().y);
                            NewHeading += PI / 2.0f;
                            if (NewHeading > TWOPI)
                                NewHeading -= TWOPI;

                            pPlayerPed->m_fCurrentHeading = NewHeading;
                            pPlayerPed->m_fDesiredHeading = NewHeading;
                            pPlayerPed->SetHeading(NewHeading);
                            pPlayerPed->SetPedState(PED_MAKE_PHONECALL);
                            CPad::GetPad(0)->DisableControlsPhones();
                            TheCamera.SetWideScreenOn();
                            pPlayer->MakePlayerSafe(true, PHONE_SAFE_RANGE);
                            pAnim = CAnimManager::BlendAnimation((RpClump *)pPlayerPed->m_pRwObject, ANIM_STD_PED,
                                                                 ANIM_STD_PHONE_IN, 4.0f);
                            pAnim->SetFinishCallback(PhonePickUpCB, &ms_aPhone[i]);
                            pCallBackPed = pPlayerPed;
                            bPickingUpPhone = true;
                        }
                    }
                }
                break;
            case SCRIPT_QUIET_MESSAGEONCE:
                break;
            case SCRIPT_QUIET_MESSAGEREPEATEDLY:
                if (CTimer::GetTimeInMilliseconds() - ms_aPhone[i].TimeStuffHappened > PHONE_RING_AGAIN_TIME)
                    ms_aPhone[i].nState = SCRIPT_RINGING_MESSAGEREPEATEDLY_ALREADY;
                break;
            case SCRIPT_RINGING_NOMESSAGE:
                NewVal = CTimer::GetTimeInMilliseconds() / PHONE_RING_PERIOD;
                bIsRinging = NewVal & 1;
                if (bIsRinging)
                    ms_aPhone[i].pEntity->GetMatrix().zz =
                        1.0f + (CGeneral::GetRandomNumber() & 1023) / PHONE_RING_SHAKE_SCALE;
                else
                    ms_aPhone[i].pEntity->GetMatrix().zz = 1.0f;
                ms_aPhone[i].pEntity->UpdateRwMatrix();
                ms_aPhone[i].pEntity->UpdateRwFrame();
                break;
            }

            DistSqr = (TheCamera.GetPosition().x - ms_aPhone[i].vecPosition.x) *
                          (TheCamera.GetPosition().x - ms_aPhone[i].vecPosition.x) +
                      (TheCamera.GetPosition().y - ms_aPhone[i].vecPosition.y) *
                          (TheCamera.GetPosition().y - ms_aPhone[i].vecPosition.y);
            if (DistSqr > PHONE_NEARBY_OFF_DIST_SQR)
                ms_aPhone[i].bNearBy = false;
        }
        else
        {
            // a phone counts as nearby within 80 m of the camera (checked every 16 frames) and stops past 100 m
            if (((ms_aPhone[i].pEntity->RandomSeed + CTimer::m_FrameCounter) & 15) == 0)
            {
                DistSqr = (TheCamera.GetPosition().x - ms_aPhone[i].vecPosition.x) *
                              (TheCamera.GetPosition().x - ms_aPhone[i].vecPosition.x) +
                          (TheCamera.GetPosition().y - ms_aPhone[i].vecPosition.y) *
                              (TheCamera.GetPosition().y - ms_aPhone[i].vecPosition.y);
                if (DistSqr < PHONE_NEARBY_ON_DIST_SQR)
                    ms_aPhone[i].bNearBy = true;
            }
        }
    }
}

bool CPhoneInfo::PhoneAtThisPosition(CVector vecPos)
{
    Int32 i, nNearestPhoneIndex = -1;  // nNearestPhoneIndex unused
    CVector vecOffset;

    for (i = 0; i < nNumPhones; i++)
    {
        if (vecPos.x == ms_aPhone[i].vecPosition.x && vecPos.y == ms_aPhone[i].vecPosition.y)
            return true;
    }

    return false;
}

Int32 CPhoneInfo::GrabPhone(float CoorX, float CoorY)
{
    Int32 i, nNearestPhoneIndex = -1;
    float fNearest = 100.0f, fDistance;
    CVector vecOffset;
    CPhone SwapPhone;

    for (i = nNumScriptPhones; i < nNumPhones; i++)
    {
        vecOffset = ms_aPhone[i].vecPosition - CVector(CoorX, CoorY, 0.0f);
        fDistance = CMaths::Sqrt(vecOffset.x * vecOffset.x + vecOffset.y * vecOffset.y);
        if (fDistance < fNearest)
        {
            fNearest = fDistance;
            nNearestPhoneIndex = i;
        }
    }

    ms_aPhone[nNearestPhoneIndex].nState = SCRIPT_DISABLED;

    SwapPhone = ms_aPhone[nNumScriptPhones];
    ms_aPhone[nNumScriptPhones] = ms_aPhone[nNearestPhoneIndex];
    ms_aPhone[nNearestPhoneIndex] = SwapPhone;

    return nNumScriptPhones++;
}

void CPhoneInfo::SetPhoneMessage_Repeatedly(Int32 Index, GxtChar *pMessage1, GxtChar *pMessage2, GxtChar *pMessage3,
                                            GxtChar *pMessage4, GxtChar *pMessage5, GxtChar *pMessage6)
{
    if (pMessage1)
    {
        ms_aPhone[Index].apMessages[0] = pMessage1;
        ms_aPhone[Index].apMessages[1] = pMessage2;
        ms_aPhone[Index].apMessages[2] = pMessage3;
        ms_aPhone[Index].apMessages[3] = pMessage4;
        ms_aPhone[Index].apMessages[4] = pMessage5;
        ms_aPhone[Index].apMessages[5] = pMessage6;
        ms_aPhone[Index].nState = SCRIPT_RINGING_MESSAGEREPEATEDLY;
    }
    else
    {
        ms_aPhone[Index].nState = SCRIPT_DISABLED;
    }
}

void CPhoneInfo::SetPhoneMessage_JustOnce(Int32 Index, GxtChar *pMessage1, GxtChar *pMessage2, GxtChar *pMessage3,
                                          GxtChar *pMessage4, GxtChar *pMessage5, GxtChar *pMessage6)
{
    if (pMessage1)
    {
        ms_aPhone[Index].apMessages[0] = pMessage1;
        ms_aPhone[Index].apMessages[1] = pMessage2;
        ms_aPhone[Index].apMessages[2] = pMessage3;
        ms_aPhone[Index].apMessages[3] = pMessage4;
        ms_aPhone[Index].apMessages[4] = pMessage5;
        ms_aPhone[Index].apMessages[5] = pMessage6;
        ms_aPhone[Index].nState = SCRIPT_RINGING_MESSAGEONCE;
    }
    else
    {
        ms_aPhone[Index].nState = SCRIPT_DISABLED;
    }
}

bool CPhoneInfo::HasMessageBeenDisplayed(Int32 Index)
{
    if (bDisplayingPhoneMessage)
        return false;

    if (ms_aPhone[Index].nState == SCRIPT_RINGING_MESSAGEREPEATEDLY_ALREADY ||
        ms_aPhone[Index].nState == SCRIPT_QUIET_MESSAGEONCE ||
        ms_aPhone[Index].nState == SCRIPT_QUIET_MESSAGEREPEATEDLY)
        return true;

    return false;
}

bool CPhoneInfo::IsMessageBeingDisplayed(Int32 Index)
{
    return pPhoneDisplayingMessages == &ms_aPhone[Index];
}
