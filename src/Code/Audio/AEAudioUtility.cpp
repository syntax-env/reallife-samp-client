#include "AEAudioUtility.h"
#include "PC/SoundBanks.h"
#include "../Core/General.h"
#include "../Core/Physical.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Maths/Maths.h"
#include "../Peds/PlayerPed.h"
#include "../../OSWrapper/OS_BASE/OS/OSTime.h"

// the bank each script bank event (SOUND_BANK_VIDEO_POKER = 1800 on, ScriptAudioEvents.h) loads
int gScriptBanksLookup[30] = {
    SND_BANK_SCRIPT_VIDEO_POKER,   SND_BANK_SCRIPT_SHOOTING_RANGE,
    SND_BANK_SCRIPT_POOL_MINIGAME, SND_BANK_SCRIPT_NULL,
    SND_BANK_SCRIPT_KEYPAD,        SND_BANK_SCRIPT_NULL,
    SND_BANK_SCRIPT_GOGO,          SND_BANK_SCRIPT_DUALITY,
    SND_BANK_SCRIPT_NULL,          SND_BANK_SCRIPT_BLACK_PROJECT,
    SND_BANK_SCRIPT_BEE,           SND_BANK_SCRIPT_BASKETBALL,
    SND_BANK_SCRIPT_MEAT_BUSINESS, SND_BANK_SCRIPT_ROULETTE,
    SND_BANK_SCRIPT_BANDIT,        SND_BANK_SCRIPT_NULL,
    SND_BANK_SCRIPT_NULL,          SND_BANK_SCRIPT_OGLOC,
    SND_BANK_SCRIPT_CARGO_PLANE,   SND_BANK_SCRIPT_DA_NANG,
    SND_BANK_SCRIPT_GYM,           SND_BANK_SCRIPT_OTB,
    SND_BANK_SCRIPT_STINGER,       SND_BANK_SCRIPT_UNCLE_SAM,
    SND_BANK_SCRIPT_VERTICAL_BIRD, SND_BANK_SCRIPT_MECHANIC,
    SND_BANK_SCRIPT_CAT2_BANK,     SND_BANK_SCRIPT_AIR_HORN,
    SND_BANK_SCRIPT_RESTAURANT,    SND_BANK_SCRIPT_TEMPEST,
};

float CAEAudioUtility::m_sfLogLookup[50][2];

Int32 CAEAudioUtility::GetRandomNumberInRange(Int32 Min, Int32 Max)
{
    return CGeneral::GetRandomNumberInRange(Min, Max + 1);
}

float CAEAudioUtility::GetRandomNumberInRange(float Min, float Max)
{
    return CGeneral::GetRandomNumberInRange(Min, Max);
}

Bool8 CAEAudioUtility::ResolveProbability(float Probability)
{
    if (Probability >= 1.0f)
        return true;

    return GetRandomNumberInRange(0.0f, 1.0f) < Probability;
}

Bool8 CAEAudioUtility::GetBankAndSoundFromScriptSlotAudioEvent(tAudioEvent *pScriptSlotAudioEvent, int *pBankID,
                                                               int *pSoundID, int Slot)
{
    // script events below 1800 aren't bank or sound requests
    if (*pScriptSlotAudioEvent < 1800)
        return false;

    // 1800-1999: load a whole bank (SOUND_BANK_*, ScriptAudioEvents.h)
    if (*pScriptSlotAudioEvent < 2000)
    {
        *pBankID = gScriptBanksLookup[*pScriptSlotAudioEvent - 1800];
        *pSoundID = -1;
    }
    // 0xffff: no bank; the slot gets SCRIPT_NULL's sound 0 or 2
    else if (*pScriptSlotAudioEvent == 0xffff)
    {
        *pBankID = SND_BANK_SCRIPT_NULL;

        switch (Slot)
        {
        case 0:
        case 1:
        case 2:
        case 3:
            *pSoundID = (Slot % 2) * 2;
            break;
        default:
            *pSoundID = 0;
            break;
        }
    }
    // 2000 on: one sound, 200 events per script bank from the first one, SCRIPT_SCANNER_AREAS
    else
    {
        *pBankID = (int)CMaths::Floor((*pScriptSlotAudioEvent - 2000) / 200.0f) + SND_BANK_SCRIPT_SCANNER_AREAS;
        *pSoundID = (*pScriptSlotAudioEvent - 2000) % 200;
    }

    return true;
}

float CAEAudioUtility::GetPiecewiseLinear(float fRatio, Int16 Nodes, float (*Graph)[2])
{
    float fLinearRatio;
    float fOutput;
    Int16 i;

    if (fRatio > Graph[Nodes - 1][0])
        return Graph[Nodes - 1][1];

    if (fRatio <= Graph[0][0])
        return Graph[0][1];

    for (i = 0; i < Nodes && Graph[i][0] < fRatio; i++)
        ;

    fLinearRatio = (fRatio - Graph[i - 1][0]) / (Graph[i][0] - Graph[i - 1][0]);

    fOutput = Graph[i - 1][1] + fLinearRatio * (Graph[i][1] - Graph[i - 1][1]);

    return fOutput;
}

CVehicle *CAEAudioUtility::FindVehicleOfPlayer()
{
    CVehicle *pVehicle;
    CPed *pPlayerPed;

    pVehicle = FindPlayerVehicle(CWorld::PlayerInFocus, true);
    pPlayerPed = FindPlayerPed(-1);

    if (!pVehicle && pPlayerPed && pPlayerPed->m_pAttachToEntity)
    {
        if (pPlayerPed->m_pAttachToEntity->GetIsTypeVehicle())
            pVehicle = (CVehicle *)pPlayerPed->m_pAttachToEntity;
    }

    return pVehicle;
}

float CAEAudioUtility::AudioLog10(float fRatio)
{
    if (fRatio >= 0.00001f)
        return CMaths::Log10(fRatio);

    return -5.0f;
}

uint64 CAEAudioUtility::GetCurrentTimeInMilliseconds()
{
    return OS_TimeMS();
}

Int32 CAEAudioUtility::ConvertFromBytesToMS(UInt32 NumBytes, UInt32 SamplesPerSecond, UInt16 NumChannels)
{
    Int32 ReturnVal = -1;

    ReturnVal = (Int32)CMaths::Floor(NumBytes / (SamplesPerSecond * NumChannels * 0.002f));

    return ReturnVal;
}

Int32 CAEAudioUtility::ConvertFromMSToBytes(UInt32 NumMilliseconds, UInt32 SamplesPerSecond, UInt16 NumChannels)
{
    Int32 ReturnVal = -1;

    ReturnVal = (Int32)CMaths::Floor(SamplesPerSecond * NumChannels * 0.002f * NumMilliseconds);

    ReturnVal += ReturnVal % (NumChannels * 2);

    return ReturnVal;
}
