#include "AEFrontendAudioEntity.h"
#include "PC/GameAudioEvents.h"
#include "PC/SoundBankSlots.h"
#include "PC/SoundBanks.h"
#include "PC/Sounds.h"
#include "AEAudioHardware.h"
#include "AEAudioUtility.h"
#include "AESoundManager.h"
#include "../Core/Timer.h"
#include "../Maths/Vector.h"

// name ours, not the original's (unconfirmed)
#define FRONTEND_EVENT_MIN_FRAMES 5  // a pickup or bullet-pass sound plays at most once in this many frames
#define BULLET_PASS_BANK_SWITCH_COUNT 10  // after this many bullet passes the next bank is used

void CAEFrontendAudioEntity::Terminate()
{
    AESoundManager.CancelSoundsOwnedByAudioEntity(this, false);
}

void CAEFrontendAudioEntity::Reset()
{
    m_LastPickupEventFrame = 0;
    m_LastPartMissionCompleteEventFrame = 0;
    m_LastBulletPassEventFrame = 0;
    m_nLastRetuneSoundID = -1;
    m_BulletPassCount = 0;

    AESoundManager.CancelSoundsOfThisEventPlayingForThisEntity(AUDIO_EVENT_FRONTEND_SCANNER_NOISE_START, this);
}

Bool8 CAEFrontendAudioEntity::IsLoadingTuneActive()
{
    return AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(AUDIO_EVENT_FRONTEND_LOADING_TUNE_START, this);
}

void CAEFrontendAudioEntity::AddAudioEvent(tAudioEvent AudioEvent, float fVolumeOffsetdB, float fFrequencyScaling)
{
    float fEventVolume, fFrequencyScalingFactorL, fFrequencyScalingFactorR;
    CVector vFront(0.0f, 1.0f, 0.0f);
    CVector vRight(1.0f, 0.0f, 0.0f);
    CVector vLeft(-1.0f, 0.0f, 0.0f);
    CVector vLeftRear(-0.1f, -1.0f, 0.0f);
    CVector vLeftFront(-0.1f, 1.0f, 0.0f);
    CVector vRightRear(0.1f, -1.0f, 0.0f);
    CVector vRightFront(0.1f, 1.0f, 0.0f);
    CAESound newSound;

    fEventVolume = m_pAudioEventVolumes[AudioEvent] + fVolumeOffsetdB;

    // The cases are in the line table's order. The empty cases 21-26 and 39 leave no code, but they reorder the
    // switch's case list, which the last literal pool gives away (ISel takes the blocks in that order): the original's
    // list is 46, 50, 49, 48, 47, 101, 45, 27, ..., 38, 51, 41. SimplifyCFG's first visit of the switch drops 39 (a
    // lone `case 39: break;` goes straight to the end, which is the default) and moves the last case, 51, into its
    // slot. 21-26 share an empty block that is only folded later; then they go too, each slot taking the list's last
    // case (50, 49, 48, 47, 101, 45). Separate `case 21: break;` labels would be dropped first, with 39.
    switch (AudioEvent)
    {
    case AUDIO_EVENT_FRONTEND_START:
        if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_FRONTEND_GAME, SND_BANK_SLOT_FRONTEND_GAME))
        {
            newSound.Initialise(SND_BANK_SLOT_FRONTEND_GAME, SND_GENRL_FRONTEND_GAME_STARTL, this, vLeft, fEventVolume,
                                1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
            newSound.SetRelativeFrequency(fFrequencyScaling);
            newSound.SetEnvironment(SOUND_FRONT_END | SOUND_UNCANCELLABLE | SOUND_PLAY_PHYSICALLY | SOUND_UNPAUSABLE |
                                    SOUND_UNDUCKABLE | SOUND_ROLLED_OFF | SOUND_FORCED_FRONT);
            AESoundManager.RequestNewSound(&newSound);
            newSound.Initialise(SND_BANK_SLOT_FRONTEND_GAME, SND_GENRL_FRONTEND_GAME_STARTR, this, vRight, fEventVolume,
                                1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
            newSound.SetRelativeFrequency(fFrequencyScaling);
            newSound.SetEnvironment(SOUND_FRONT_END | SOUND_UNCANCELLABLE | SOUND_PLAY_PHYSICALLY | SOUND_UNPAUSABLE |
                                    SOUND_UNDUCKABLE | SOUND_ROLLED_OFF | SOUND_FORCED_FRONT);
            AESoundManager.RequestNewSound(&newSound);
        }
        break;
    case AUDIO_EVENT_FRONTEND_PICKUP_INFO:
    case AUDIO_EVENT_FRONTEND_DISPLAY_INFO:
        if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_FRONTEND_GAME, SND_BANK_SLOT_FRONTEND_GAME))
        {
            newSound.Initialise(SND_BANK_SLOT_FRONTEND_GAME, SND_GENRL_FRONTEND_GAME_INFOL, this, vLeft, fEventVolume,
                                1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
            newSound.SetRelativeFrequency(fFrequencyScaling);
            newSound.SetEnvironment(SOUND_FRONT_END | SOUND_UNCANCELLABLE | SOUND_PLAY_PHYSICALLY | SOUND_UNPAUSABLE |
                                    SOUND_UNDUCKABLE | SOUND_ROLLED_OFF | SOUND_FORCED_FRONT);
            AESoundManager.RequestNewSound(&newSound);
            newSound.Initialise(SND_BANK_SLOT_FRONTEND_GAME, SND_GENRL_FRONTEND_GAME_INFOR, this, vRight, fEventVolume,
                                1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
            newSound.SetRelativeFrequency(fFrequencyScaling);
            newSound.SetEnvironment(SOUND_FRONT_END | SOUND_UNCANCELLABLE | SOUND_PLAY_PHYSICALLY | SOUND_UNPAUSABLE |
                                    SOUND_UNDUCKABLE | SOUND_ROLLED_OFF | SOUND_FORCED_FRONT);
            AESoundManager.RequestNewSound(&newSound);
        }
        break;
    case AUDIO_EVENT_FRONTEND_SELECT:
        if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_FRONTEND_MENU, SND_BANK_SLOT_FRONTEND_MENU))
        {
            newSound.Initialise(SND_BANK_SLOT_FRONTEND_MENU, SND_GENRL_FRONTEND_MENU_SELECTL, this, vLeft, fEventVolume,
                                1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
            newSound.SetRelativeFrequency(fFrequencyScaling);
            newSound.SetEnvironment(SOUND_FRONT_END | SOUND_UNCANCELLABLE | SOUND_PLAY_PHYSICALLY | SOUND_UNPAUSABLE |
                                    SOUND_UNDUCKABLE | SOUND_ROLLED_OFF | SOUND_FORCED_FRONT);
            AESoundManager.RequestNewSound(&newSound);
            newSound.Initialise(SND_BANK_SLOT_FRONTEND_MENU, SND_GENRL_FRONTEND_MENU_SELECTR, this, vRight,
                                fEventVolume, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
            newSound.SetRelativeFrequency(fFrequencyScaling);
            newSound.SetEnvironment(SOUND_FRONT_END | SOUND_UNCANCELLABLE | SOUND_PLAY_PHYSICALLY | SOUND_UNPAUSABLE |
                                    SOUND_UNDUCKABLE | SOUND_ROLLED_OFF | SOUND_FORCED_FRONT);
            AESoundManager.RequestNewSound(&newSound);
        }
        break;
    case AUDIO_EVENT_FRONTEND_BACK:
        if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_FRONTEND_MENU, SND_BANK_SLOT_FRONTEND_MENU))
        {
            newSound.Initialise(SND_BANK_SLOT_FRONTEND_MENU, SND_GENRL_FRONTEND_MENU_BACKL, this, vLeft, fEventVolume,
                                1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
            newSound.SetRelativeFrequency(fFrequencyScaling);
            newSound.SetEnvironment(SOUND_FRONT_END | SOUND_UNCANCELLABLE | SOUND_PLAY_PHYSICALLY | SOUND_UNPAUSABLE |
                                    SOUND_UNDUCKABLE | SOUND_ROLLED_OFF | SOUND_FORCED_FRONT);
            AESoundManager.RequestNewSound(&newSound);
            newSound.Initialise(SND_BANK_SLOT_FRONTEND_MENU, SND_GENRL_FRONTEND_MENU_BACKR, this, vRight, fEventVolume,
                                1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
            newSound.SetRelativeFrequency(fFrequencyScaling);
            newSound.SetEnvironment(SOUND_FRONT_END | SOUND_UNCANCELLABLE | SOUND_PLAY_PHYSICALLY | SOUND_UNPAUSABLE |
                                    SOUND_UNDUCKABLE | SOUND_ROLLED_OFF | SOUND_FORCED_FRONT);
            AESoundManager.RequestNewSound(&newSound);
        }
        break;
    case AUDIO_EVENT_FRONTEND_HIGHLIGHT:
        if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_FRONTEND_MENU, SND_BANK_SLOT_FRONTEND_MENU))
        {
            newSound.Initialise(SND_BANK_SLOT_FRONTEND_MENU, SND_GENRL_FRONTEND_MENU_HIGHLIGHTL, this, vLeft,
                                fEventVolume, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
            newSound.SetRelativeFrequency(fFrequencyScaling);
            newSound.SetEnvironment(SOUND_FRONT_END | SOUND_UNCANCELLABLE | SOUND_PLAY_PHYSICALLY | SOUND_UNPAUSABLE |
                                    SOUND_UNDUCKABLE | SOUND_FORCED_FRONT);
            AESoundManager.RequestNewSound(&newSound);
            newSound.Initialise(SND_BANK_SLOT_FRONTEND_MENU, SND_GENRL_FRONTEND_MENU_HIGHLIGHTR, this, vRight,
                                fEventVolume, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
            newSound.SetRelativeFrequency(fFrequencyScaling);
            newSound.SetEnvironment(SOUND_FRONT_END | SOUND_UNCANCELLABLE | SOUND_PLAY_PHYSICALLY | SOUND_UNPAUSABLE |
                                    SOUND_UNDUCKABLE | SOUND_FORCED_FRONT);
            AESoundManager.RequestNewSound(&newSound);
        }
        break;
    case AUDIO_EVENT_FRONTEND_NOISE_TEST:
        if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_FRONTEND_MENU, SND_BANK_SLOT_FRONTEND_MENU))
        {
            newSound.Initialise(SND_BANK_SLOT_FRONTEND_MENU, SND_GENRL_FRONTEND_MENU_VOLTEST, this, vFront,
                                fEventVolume, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
            newSound.SetRelativeFrequency(fFrequencyScaling);
            newSound.SetEnvironment(SOUND_FRONT_END | SOUND_UNCANCELLABLE | SOUND_PLAY_PHYSICALLY | SOUND_UNPAUSABLE |
                                    SOUND_UNDUCKABLE);
            AESoundManager.RequestNewSound(&newSound);
        }
        break;
    case AUDIO_EVENT_FRONTEND_ERROR:
        if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_FRONTEND_MENU, SND_BANK_SLOT_FRONTEND_MENU))
        {
            newSound.Initialise(SND_BANK_SLOT_FRONTEND_MENU, SND_GENRL_FRONTEND_MENU_ERRORL, this, vLeft, fEventVolume,
                                1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
            newSound.SetRelativeFrequency(fFrequencyScaling);
            newSound.SetEnvironment(SOUND_FRONT_END | SOUND_UNCANCELLABLE | SOUND_PLAY_PHYSICALLY | SOUND_UNPAUSABLE |
                                    SOUND_UNDUCKABLE | SOUND_ROLLED_OFF | SOUND_FORCED_FRONT);
            AESoundManager.RequestNewSound(&newSound);
            newSound.Initialise(SND_BANK_SLOT_FRONTEND_MENU, SND_GENRL_FRONTEND_MENU_ERRORR, this, vRight, fEventVolume,
                                1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
            newSound.SetRelativeFrequency(fFrequencyScaling);
            newSound.SetEnvironment(SOUND_FRONT_END | SOUND_UNCANCELLABLE | SOUND_PLAY_PHYSICALLY | SOUND_UNPAUSABLE |
                                    SOUND_UNDUCKABLE | SOUND_ROLLED_OFF | SOUND_FORCED_FRONT);
            AESoundManager.RequestNewSound(&newSound);
        }
        break;
    case AUDIO_EVENT_FRONTEND_PICKUP_WEAPON:
    case AUDIO_EVENT_FRONTEND_CAR_FIT_BOMB_TIMED:
    case AUDIO_EVENT_FRONTEND_CAR_FIT_BOMB_BOOBY_TRAPPED:
    case AUDIO_EVENT_FRONTEND_CAR_FIT_BOMB_REMOTE_CONTROLLED:
    case AUDIO_EVENT_FRONTEND_PURCHASE_WEAPON:
        if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_FRONTEND_GAME, SND_BANK_SLOT_FRONTEND_GAME))
        {
            if (CTimer::m_FrameCounter >= m_LastPickupEventFrame + FRONTEND_EVENT_MIN_FRAMES)
            {
                m_LastPickupEventFrame = CTimer::m_FrameCounter;
                newSound.Initialise(SND_BANK_SLOT_FRONTEND_GAME, SND_GENRL_FRONTEND_GAME_WEAPONL, this, vLeft,
                                    fEventVolume, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
                newSound.SetRelativeFrequency(fFrequencyScaling);
                newSound.SetEnvironment(SOUND_FRONT_END | SOUND_UNCANCELLABLE | SOUND_PLAY_PHYSICALLY |
                                        SOUND_UNPAUSABLE | SOUND_UNDUCKABLE | SOUND_FORCED_FRONT);
                AESoundManager.RequestNewSound(&newSound);
                newSound.Initialise(SND_BANK_SLOT_FRONTEND_GAME, SND_GENRL_FRONTEND_GAME_WEAPONR, this, vRight,
                                    fEventVolume, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
                newSound.SetRelativeFrequency(fFrequencyScaling);
                newSound.SetEnvironment(SOUND_FRONT_END | SOUND_UNCANCELLABLE | SOUND_PLAY_PHYSICALLY |
                                        SOUND_UNPAUSABLE | SOUND_UNDUCKABLE | SOUND_FORCED_FRONT);
                AESoundManager.RequestNewSound(&newSound);
            }
        }
        break;
    case AUDIO_EVENT_FRONTEND_PICKUP_MONEY:
    case AUDIO_EVENT_FRONTEND_PICKUP_HEALTH:
    case AUDIO_EVENT_FRONTEND_PICKUP_ADRENALINE:
    case AUDIO_EVENT_FRONTEND_PICKUP_BODY_ARMOUR:
        if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_FRONTEND_GAME, SND_BANK_SLOT_FRONTEND_GAME))
        {
            if (CTimer::m_FrameCounter >= m_LastPickupEventFrame + FRONTEND_EVENT_MIN_FRAMES)
            {
                m_LastPickupEventFrame = CTimer::m_FrameCounter;
                newSound.Initialise(SND_BANK_SLOT_FRONTEND_GAME, SND_GENRL_FRONTEND_GAME_MONEYL, this, vLeft,
                                    fEventVolume, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
                newSound.SetRelativeFrequency(fFrequencyScaling);
                newSound.SetEnvironment(SOUND_FRONT_END | SOUND_UNCANCELLABLE | SOUND_PLAY_PHYSICALLY |
                                        SOUND_UNPAUSABLE | SOUND_UNDUCKABLE | SOUND_FORCED_FRONT);
                AESoundManager.RequestNewSound(&newSound);
                newSound.Initialise(SND_BANK_SLOT_FRONTEND_GAME, SND_GENRL_FRONTEND_GAME_MONEYR, this, vRight,
                                    fEventVolume, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
                newSound.SetRelativeFrequency(fFrequencyScaling);
                newSound.SetEnvironment(SOUND_FRONT_END | SOUND_UNCANCELLABLE | SOUND_PLAY_PHYSICALLY |
                                        SOUND_UNPAUSABLE | SOUND_UNDUCKABLE | SOUND_FORCED_FRONT);
                AESoundManager.RequestNewSound(&newSound);
            }
        }
        break;
    case AUDIO_EVENT_FRONTEND_CAR_RESPRAY:
        if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_WEAPONS, SND_BANK_SLOT_WEAPON_GEN))
        {
            if (CAEAudioUtility::ResolveProbability(0.5f))
            {
                fFrequencyScalingFactorL = 1.18921f;
                fFrequencyScalingFactorR = 1.0f;
            }
            else
            {
                fFrequencyScalingFactorL = 1.0f;
                fFrequencyScalingFactorR = 1.18921f;
            }
            newSound.Initialise(SND_BANK_SLOT_WEAPON_GEN, SND_GENRL_WEAPONS_SPRAY_PAINT, this, vLeft, fEventVolume,
                                1.0f, fFrequencyScalingFactorL, 1.0f, 0, 0, 0.0f, 0);
            newSound.SetEnvironment(SOUND_FRONT_END | SOUND_UNCANCELLABLE | SOUND_REQUEST_UPDATES |
                                    SOUND_PLAY_PHYSICALLY | SOUND_UNDUCKABLE | SOUND_FORCED_FRONT);
            newSound.SetAudioEvent(AUDIO_EVENT_FRONTEND_CAR_RESPRAY);
            AESoundManager.RequestNewSound(&newSound);
            newSound.Initialise(SND_BANK_SLOT_WEAPON_GEN, SND_GENRL_WEAPONS_SPRAY_PAINT, this, vRight, fEventVolume,
                                1.0f, fFrequencyScalingFactorR, 1.0f, 0, 0, 0.0f, 0);
            newSound.SetEnvironment(SOUND_FRONT_END | SOUND_UNCANCELLABLE | SOUND_REQUEST_UPDATES |
                                    SOUND_PLAY_PHYSICALLY | SOUND_UNDUCKABLE | SOUND_FORCED_FRONT);
            newSound.SetAudioEvent(AUDIO_EVENT_FRONTEND_CAR_RESPRAY);
            AESoundManager.RequestNewSound(&newSound);
            m_nResprayStartTimeMs = CTimer::GetTimeInMilliseconds();
        }
        break;
    case AUDIO_EVENT_FRONTEND_CAR_NO_CASH:
    case AUDIO_EVENT_FRONTEND_CAR_IS_HOT:
    case AUDIO_EVENT_FRONTEND_CAR_ALREADY_RIGGED:
        if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_FRONTEND_GAME, SND_BANK_SLOT_FRONTEND_GAME))
        {
            if (CTimer::m_FrameCounter >= m_LastPickupEventFrame + FRONTEND_EVENT_MIN_FRAMES)
            {
                m_LastPickupEventFrame = CTimer::m_FrameCounter;
                newSound.Initialise(SND_BANK_SLOT_FRONTEND_GAME, SND_GENRL_FRONTEND_GAME_WEAPONL, this, vLeft,
                                    fEventVolume, 1.0f, 0.841f, 1.0f, 0, 0, 0.0f, 0);
                newSound.SetEnvironment(SOUND_FRONT_END | SOUND_UNCANCELLABLE | SOUND_PLAY_PHYSICALLY |
                                        SOUND_UNPAUSABLE | SOUND_UNDUCKABLE | SOUND_FORCED_FRONT);
                AESoundManager.RequestNewSound(&newSound);
                newSound.Initialise(SND_BANK_SLOT_FRONTEND_GAME, SND_GENRL_FRONTEND_GAME_WEAPONR, this, vRight,
                                    fEventVolume, 1.0f, 0.841f, 1.0f, 0, 0, 0.0f, 0);
                newSound.SetEnvironment(SOUND_FRONT_END | SOUND_UNCANCELLABLE | SOUND_PLAY_PHYSICALLY |
                                        SOUND_UNPAUSABLE | SOUND_UNDUCKABLE | SOUND_FORCED_FRONT);
                AESoundManager.RequestNewSound(&newSound);
            }
        }
        break;
    case AUDIO_EVENT_FRONTEND_BUY_CAR_MOD:
        if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_FRONTEND_GAME, SND_BANK_SLOT_FRONTEND_GAME))
        {
            newSound.Initialise(SND_BANK_SLOT_FRONTEND_GAME, SND_GENRL_FRONTEND_GAME_BUYCARMOD, this, vFront,
                                fEventVolume, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
            newSound.SetEnvironment(SOUND_FRONT_END | SOUND_UNCANCELLABLE | SOUND_PLAY_PHYSICALLY | SOUND_UNPAUSABLE |
                                    SOUND_UNDUCKABLE);
            newSound.SetFrequencyVariance(0.0588f);
            AESoundManager.RequestNewSound(&newSound);
        }
        break;
    case AUDIO_EVENT_FRONTEND_FRENZY_STARTED:
    case AUDIO_EVENT_FRONTEND_FRENZY_ONGOING:
    case AUDIO_EVENT_FRONTEND_FRENZY_PASSED:
    case AUDIO_EVENT_FRONTEND_FRENZY_FAILED:
    case AUDIO_EVENT_FRONTEND_FRENZY_REGISTER_KILL_PED:
    case AUDIO_EVENT_FRONTEND_FRENZY_REGISTER_KILL_CAR:
        break;
    case AUDIO_EVENT_FRONTEND_BULLET_PASS_LEFT_REAR:
        if (AEAudioHardware.IsSoundBankLoaded(m_BulletPassBank, SND_BANK_SLOT_BULLET_PASS))
        {
            if (CTimer::m_FrameCounter >= m_LastBulletPassEventFrame + FRONTEND_EVENT_MIN_FRAMES)
            {
                if (m_BulletPassCount > BULLET_PASS_BANK_SWITCH_COUNT)
                {
                    if (AESoundManager.AreSoundsPlayingInBankSlot(SND_BANK_SLOT_BULLET_PASS) == AE_SOUND_NOT_PLAYING)
                    {
                        m_BulletPassBank++;
                        if (m_BulletPassBank > SND_BANK_GENRL_BULLET_PASS_4)
                            m_BulletPassBank = SND_BANK_GENRL_BULLET_PASS_1;
                        AEAudioHardware.LoadSoundBank(m_BulletPassBank, SND_BANK_SLOT_BULLET_PASS);
                        m_BulletPassCount = 0;
                    }
                }
                else
                {
                    m_LastBulletPassEventFrame = CTimer::m_FrameCounter;
                    newSound.Initialise(SND_BANK_SLOT_BULLET_PASS, CAEAudioUtility::GetRandomNumberInRange(0, 2), this,
                                        vLeftRear, fEventVolume, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
                    newSound.SetFrequencyVariance(0.03125f);
                    newSound.SetEnvironment(SOUND_FRONT_END | SOUND_UNCANCELLABLE | SOUND_REQUEST_UPDATES);
                    newSound.SetAudioEvent(AUDIO_EVENT_FRONTEND_BULLET_PASS_LEFT_REAR);
                    AESoundManager.RequestNewSound(&newSound);
                    m_BulletPassCount++;
                }
            }
        }
        break;
    case AUDIO_EVENT_FRONTEND_BULLET_PASS_LEFT_FRONT:
        if (AEAudioHardware.IsSoundBankLoaded(m_BulletPassBank, SND_BANK_SLOT_BULLET_PASS))
        {
            if (CTimer::m_FrameCounter >= m_LastBulletPassEventFrame + FRONTEND_EVENT_MIN_FRAMES)
            {
                if (m_BulletPassCount > BULLET_PASS_BANK_SWITCH_COUNT)
                {
                    if (AESoundManager.AreSoundsPlayingInBankSlot(SND_BANK_SLOT_BULLET_PASS) == AE_SOUND_NOT_PLAYING)
                    {
                        m_BulletPassBank++;
                        if (m_BulletPassBank > SND_BANK_GENRL_BULLET_PASS_4)
                            m_BulletPassBank = SND_BANK_GENRL_BULLET_PASS_1;
                        AEAudioHardware.LoadSoundBank(m_BulletPassBank, SND_BANK_SLOT_BULLET_PASS);
                        m_BulletPassCount = 0;
                    }
                }
                else
                {
                    m_LastBulletPassEventFrame = CTimer::m_FrameCounter;
                    newSound.Initialise(SND_BANK_SLOT_BULLET_PASS, CAEAudioUtility::GetRandomNumberInRange(0, 2), this,
                                        vLeftFront, fEventVolume, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
                    newSound.SetFrequencyVariance(0.03125f);
                    newSound.SetEnvironment(SOUND_FRONT_END | SOUND_UNCANCELLABLE | SOUND_REQUEST_UPDATES);
                    newSound.SetAudioEvent(AUDIO_EVENT_FRONTEND_BULLET_PASS_LEFT_FRONT);
                    AESoundManager.RequestNewSound(&newSound);
                    m_BulletPassCount++;
                }
            }
        }
        break;
    case AUDIO_EVENT_FRONTEND_BULLET_PASS_RIGHT_REAR:
        if (AEAudioHardware.IsSoundBankLoaded(m_BulletPassBank, SND_BANK_SLOT_BULLET_PASS))
        {
            if (CTimer::m_FrameCounter >= m_LastBulletPassEventFrame + FRONTEND_EVENT_MIN_FRAMES)
            {
                if (m_BulletPassCount > BULLET_PASS_BANK_SWITCH_COUNT)
                {
                    if (AESoundManager.AreSoundsPlayingInBankSlot(SND_BANK_SLOT_BULLET_PASS) == AE_SOUND_NOT_PLAYING)
                    {
                        m_BulletPassBank++;
                        if (m_BulletPassBank > SND_BANK_GENRL_BULLET_PASS_4)
                            m_BulletPassBank = SND_BANK_GENRL_BULLET_PASS_1;
                        AEAudioHardware.LoadSoundBank(m_BulletPassBank, SND_BANK_SLOT_BULLET_PASS);
                        m_BulletPassCount = 0;
                    }
                }
                else
                {
                    m_LastBulletPassEventFrame = CTimer::m_FrameCounter;
                    newSound.Initialise(SND_BANK_SLOT_BULLET_PASS, CAEAudioUtility::GetRandomNumberInRange(0, 2), this,
                                        vRightRear, fEventVolume, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
                    newSound.SetFrequencyVariance(0.03125f);
                    newSound.SetEnvironment(SOUND_FRONT_END | SOUND_UNCANCELLABLE | SOUND_REQUEST_UPDATES);
                    newSound.SetAudioEvent(AUDIO_EVENT_FRONTEND_BULLET_PASS_RIGHT_REAR);
                    AESoundManager.RequestNewSound(&newSound);
                    m_BulletPassCount++;
                }
            }
        }
        break;
    case AUDIO_EVENT_FRONTEND_BULLET_PASS_RIGHT_FRONT:
        if (AEAudioHardware.IsSoundBankLoaded(m_BulletPassBank, SND_BANK_SLOT_BULLET_PASS))
        {
            if (CTimer::m_FrameCounter >= m_LastBulletPassEventFrame + FRONTEND_EVENT_MIN_FRAMES)
            {
                if (m_BulletPassCount > BULLET_PASS_BANK_SWITCH_COUNT)
                {
                    if (AESoundManager.AreSoundsPlayingInBankSlot(SND_BANK_SLOT_BULLET_PASS) == AE_SOUND_NOT_PLAYING)
                    {
                        m_BulletPassBank++;
                        if (m_BulletPassBank > SND_BANK_GENRL_BULLET_PASS_4)
                            m_BulletPassBank = SND_BANK_GENRL_BULLET_PASS_1;
                        AEAudioHardware.LoadSoundBank(m_BulletPassBank, SND_BANK_SLOT_BULLET_PASS);
                        m_BulletPassCount = 0;
                    }
                }
                else
                {
                    m_LastBulletPassEventFrame = CTimer::m_FrameCounter;
                    newSound.Initialise(SND_BANK_SLOT_BULLET_PASS, CAEAudioUtility::GetRandomNumberInRange(0, 2), this,
                                        vRightFront, fEventVolume, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
                    newSound.SetFrequencyVariance(0.03125f);
                    newSound.SetEnvironment(SOUND_FRONT_END | SOUND_UNCANCELLABLE | SOUND_REQUEST_UPDATES);
                    newSound.SetAudioEvent(AUDIO_EVENT_FRONTEND_BULLET_PASS_RIGHT_FRONT);
                    AESoundManager.RequestNewSound(&newSound);
                    m_BulletPassCount++;
                }
            }
        }
        break;
    case AUDIO_EVENT_FRONTEND_WAKEUP_AMPLIFIER:
        if (!m_bWakeupAmplifierEventTriggered)
        {
            if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_FRONTEND_GAME, SND_BANK_SLOT_FRONTEND_GAME))
            {
                newSound.Initialise(SND_BANK_SLOT_FRONTEND_GAME, SND_GENRL_FRONTEND_GAME_AMPFIX, this, vFront,
                                    fEventVolume, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
                newSound.SetRelativeFrequency(fFrequencyScaling);
                newSound.SetEnvironment(SOUND_FRONT_END | SOUND_UNCANCELLABLE | SOUND_REQUEST_UPDATES |
                                        SOUND_PLAY_PHYSICALLY | SOUND_UNPAUSABLE | SOUND_UNDUCKABLE);
                m_pWakeupAmplifierSound = AESoundManager.RequestNewSound(&newSound);
                m_bWakeupAmplifierEventTriggered = m_pWakeupAmplifierSound != NULL;
            }
        }
        break;
    case AUDIO_EVENT_FRONTEND_TIMER_COUNT:
        if (!AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(AUDIO_EVENT_FRONTEND_TIMER_COUNT, this))
        {
            if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_FRONTEND_GAME, SND_BANK_SLOT_FRONTEND_GAME))
                break;
            newSound.Initialise(SND_BANK_SLOT_FRONTEND_GAME, SND_GENRL_FRONTEND_GAME_TIMERL, this, vLeft, fEventVolume,
                                1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
            newSound.SetRelativeFrequency(fFrequencyScaling);
            newSound.SetEnvironment(SOUND_FRONT_END | SOUND_UNCANCELLABLE | SOUND_REQUEST_UPDATES |
                                    SOUND_PLAY_PHYSICALLY | SOUND_UNDUCKABLE | SOUND_FORCED_FRONT);
            newSound.SetAudioEvent(AUDIO_EVENT_FRONTEND_TIMER_COUNT);
            AESoundManager.RequestNewSound(&newSound);
            newSound.Initialise(SND_BANK_SLOT_FRONTEND_GAME, SND_GENRL_FRONTEND_GAME_TIMERR, this, vRight, fEventVolume,
                                1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
            newSound.SetRelativeFrequency(fFrequencyScaling);
            newSound.SetEnvironment(SOUND_FRONT_END | SOUND_UNCANCELLABLE | SOUND_REQUEST_UPDATES |
                                    SOUND_PLAY_PHYSICALLY | SOUND_UNDUCKABLE | SOUND_FORCED_FRONT);
            newSound.SetAudioEvent(AUDIO_EVENT_FRONTEND_TIMER_COUNT);
            AESoundManager.RequestNewSound(&newSound);
        }
        m_nLastFrontendTimerCountTimeMs = CTimer::GetTimeInMilliseconds();
        break;
    case AUDIO_EVENT_FRONTEND_RADIO_RETUNE_START:
        if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_FRONTEND_GAME, SND_BANK_SLOT_FRONTEND_GAME))
        {
            if (CTimer::m_UserPause || CTimer::m_CodePause)
            {
                if (!m_RadioTuneSoundInPause.GetCurrentlyInUse())
                {
                    m_RadioTuneSoundInPause.Initialise(SND_BANK_SLOT_FRONTEND_GAME,
                                                       SND_GENRL_FRONTEND_GAME_RADIOTUNESHORT,
                                                       SND_GENRL_FRONTEND_GAME_RADIOTUNELONG, this, 200, 650, -1, -1);
                    m_RadioTuneSoundInPause.PlayTwinLoopSound(vFront, fEventVolume, 1.0f, 1.0f, 1.0f, 0x15b);
                }
            }
            else
            {
                if (!m_RadioTuneSound.GetCurrentlyInUse())
                {
                    m_RadioTuneSound.Initialise(SND_BANK_SLOT_FRONTEND_GAME, SND_GENRL_FRONTEND_GAME_RADIOTUNESHORT,
                                                SND_GENRL_FRONTEND_GAME_RADIOTUNELONG, this, 200, 650, -1, -1);
                    m_RadioTuneSound.PlayTwinLoopSound(vFront, fEventVolume, 1.0f, 1.0f, 1.0f, 0x14b);
                }
            }
        }
        break;
    case AUDIO_EVENT_FRONTEND_RADIO_RETUNE_STOP:
        if (CTimer::m_UserPause || CTimer::m_CodePause)
        {
            if (m_RadioTuneSoundInPause.GetCurrentlyInUse())
                m_RadioTuneSoundInPause.StopSoundAndForget();
        }
        else
        {
            if (m_RadioTuneSound.GetCurrentlyInUse())
                m_RadioTuneSound.StopSoundAndForget();
        }
        break;
    case AUDIO_EVENT_FRONTEND_RADIO_RETUNE_STOP_PAUSED:
        if (m_RadioTuneSoundInPause.GetCurrentlyInUse())
            m_RadioTuneSoundInPause.StopSoundAndForget();
        break;
    case AUDIO_EVENT_FRONTEND_RADIO_CLICK_ON:
        if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_FRONTEND_GAME, SND_BANK_SLOT_FRONTEND_GAME))
        {
            newSound.Initialise(SND_BANK_SLOT_FRONTEND_GAME, SND_GENRL_FRONTEND_GAME_RADIOCLICK, this, vFront,
                                fEventVolume, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
            newSound.SetEnvironment(SOUND_FRONT_END | SOUND_UNCANCELLABLE | SOUND_PLAY_PHYSICALLY | SOUND_UNPAUSABLE |
                                    SOUND_UNDUCKABLE);
            AESoundManager.RequestNewSound(&newSound);
        }
        break;
    case AUDIO_EVENT_FRONTEND_RADIO_CLICK_OFF:
        if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_FRONTEND_GAME, SND_BANK_SLOT_FRONTEND_GAME))
        {
            newSound.Initialise(SND_BANK_SLOT_FRONTEND_GAME, SND_GENRL_FRONTEND_GAME_RADIOCLICK, this, vFront,
                                fEventVolume, 1.0f, 0.8909f, 1.0f, 0, 0, 0.0f, 0);
            newSound.SetEnvironment(SOUND_FRONT_END | SOUND_UNCANCELLABLE | SOUND_PLAY_PHYSICALLY | SOUND_UNPAUSABLE |
                                    SOUND_UNDUCKABLE);
            AESoundManager.RequestNewSound(&newSound);
        }
        break;
    case AUDIO_EVENT_FRONTEND_PAGER:
        break;
    case AUDIO_EVENT_FRONTEND_FIRE_FAIL_SNIPERRIFFLE:
        if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_FRONTEND_GAME, SND_BANK_SLOT_FRONTEND_GAME))
        {
            newSound.Initialise(SND_BANK_SLOT_FRONTEND_GAME, SND_GENRL_FRONTEND_GAME_DRYAK47, this, vFront,
                                fEventVolume, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
            newSound.SetRelativeFrequency(fFrequencyScaling);
            newSound.SetEnvironment(SOUND_FRONT_END | SOUND_UNCANCELLABLE);
            AESoundManager.RequestNewSound(&newSound);
        }
        break;
    case AUDIO_EVENT_FRONTEND_FIRE_FAIL_ROCKET:
        if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_FRONTEND_GAME, SND_BANK_SLOT_FRONTEND_GAME))
        {
            newSound.Initialise(SND_BANK_SLOT_FRONTEND_GAME, SND_GENRL_FRONTEND_GAME_DRYUZI, this, vFront, fEventVolume,
                                1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
            newSound.SetRelativeFrequency(fFrequencyScaling);
            newSound.SetEnvironment(SOUND_FRONT_END | SOUND_UNCANCELLABLE);
            AESoundManager.RequestNewSound(&newSound);
        }
        break;
    case AUDIO_EVENT_FRONTEND_PICKUP_DRUGS:
    case AUDIO_EVENT_FRONTEND_PICKUP_COLLECTABLE1:
    case AUDIO_EVENT_FRONTEND_PART_MISSION_COMPLETE:
        if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_FRONTEND_GAME, SND_BANK_SLOT_FRONTEND_GAME))
        {
            if (CTimer::m_FrameCounter >= m_LastPartMissionCompleteEventFrame + 5)
            {
                m_LastPartMissionCompleteEventFrame = CTimer::m_FrameCounter;
                newSound.Initialise(SND_BANK_SLOT_FRONTEND_GAME, SND_GENRL_FRONTEND_GAME_PARTMISSIONL, this, vLeft,
                                    fEventVolume, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
                newSound.SetRelativeFrequency(fFrequencyScaling);
                newSound.SetEnvironment(SOUND_FRONT_END | SOUND_UNCANCELLABLE | SOUND_PLAY_PHYSICALLY |
                                        SOUND_UNPAUSABLE | SOUND_UNDUCKABLE | SOUND_ROLLED_OFF | SOUND_FORCED_FRONT);
                AESoundManager.RequestNewSound(&newSound);
                newSound.Initialise(SND_BANK_SLOT_FRONTEND_GAME, SND_GENRL_FRONTEND_GAME_PARTMISSIONR, this, vRight,
                                    fEventVolume, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
                newSound.SetRelativeFrequency(fFrequencyScaling);
                newSound.SetEnvironment(SOUND_FRONT_END | SOUND_UNCANCELLABLE | SOUND_PLAY_PHYSICALLY |
                                        SOUND_UNPAUSABLE | SOUND_UNDUCKABLE | SOUND_ROLLED_OFF | SOUND_FORCED_FRONT);
                AESoundManager.RequestNewSound(&newSound);
            }
        }
        break;
    case AUDIO_EVENT_FRONTEND_RACE_321:
        if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_FRONTEND_GAME, SND_BANK_SLOT_FRONTEND_GAME))
        {
            newSound.Initialise(SND_BANK_SLOT_FRONTEND_GAME, SND_GENRL_FRONTEND_GAME_321L, this, vLeft, fEventVolume,
                                1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
            newSound.SetRelativeFrequency(fFrequencyScaling);
            newSound.SetEnvironment(SOUND_FRONT_END | SOUND_UNCANCELLABLE | SOUND_PLAY_PHYSICALLY | SOUND_UNPAUSABLE |
                                    SOUND_UNDUCKABLE | SOUND_ROLLED_OFF | SOUND_FORCED_FRONT);
            AESoundManager.RequestNewSound(&newSound);
            newSound.Initialise(SND_BANK_SLOT_FRONTEND_GAME, SND_GENRL_FRONTEND_GAME_321R, this, vRight, fEventVolume,
                                1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
            newSound.SetRelativeFrequency(fFrequencyScaling);
            newSound.SetEnvironment(SOUND_FRONT_END | SOUND_UNCANCELLABLE | SOUND_PLAY_PHYSICALLY | SOUND_UNPAUSABLE |
                                    SOUND_UNDUCKABLE | SOUND_ROLLED_OFF | SOUND_FORCED_FRONT);
            AESoundManager.RequestNewSound(&newSound);
        }
        break;
    case AUDIO_EVENT_FRONTEND_RACE_GO:
        if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_FRONTEND_GAME, SND_BANK_SLOT_FRONTEND_GAME))
        {
            newSound.Initialise(SND_BANK_SLOT_FRONTEND_GAME, SND_GENRL_FRONTEND_GAME_GOL, this, vLeft, fEventVolume,
                                1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
            newSound.SetRelativeFrequency(fFrequencyScaling);
            newSound.SetEnvironment(SOUND_FRONT_END | SOUND_UNCANCELLABLE | SOUND_PLAY_PHYSICALLY | SOUND_UNPAUSABLE |
                                    SOUND_UNDUCKABLE | SOUND_ROLLED_OFF | SOUND_FORCED_FRONT);
            AESoundManager.RequestNewSound(&newSound);
            newSound.Initialise(SND_BANK_SLOT_FRONTEND_GAME, SND_GENRL_FRONTEND_GAME_GOR, this, vRight, fEventVolume,
                                1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
            newSound.SetRelativeFrequency(fFrequencyScaling);
            newSound.SetEnvironment(SOUND_FRONT_END | SOUND_UNCANCELLABLE | SOUND_PLAY_PHYSICALLY | SOUND_UNPAUSABLE |
                                    SOUND_UNDUCKABLE | SOUND_ROLLED_OFF | SOUND_FORCED_FRONT);
            AESoundManager.RequestNewSound(&newSound);
        }
        break;
    case AUDIO_EVENT_MISSILE_LOCK:
        if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_FRONTEND_GAME, SND_BANK_SLOT_FRONTEND_GAME))
        {
            if (!AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(AUDIO_EVENT_MISSILE_LOCK, this))
            {
                newSound.Initialise(SND_BANK_SLOT_FRONTEND_GAME, SND_GENRL_FRONTEND_GAME_GOR, this, vFront,
                                    fEventVolume, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
                newSound.SetRelativeFrequency(fFrequencyScaling);
                newSound.SetEnvironment(SOUND_FRONT_END | SOUND_UNDUCKABLE);
                newSound.SetAudioEvent(AUDIO_EVENT_MISSILE_LOCK);
                AESoundManager.RequestNewSound(&newSound);
            }
        }
        break;
    case AUDIO_EVENT_FRONTEND_SCANNER_NOISE_START:
        if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_FRONTEND_GAME, SND_BANK_SLOT_FRONTEND_GAME))
        {
            if (!AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(AUDIO_EVENT_FRONTEND_SCANNER_NOISE_START,
                                                                         this))
            {
                newSound.Initialise(SND_BANK_SLOT_FRONTEND_GAME, SND_GENRL_FRONTEND_GAME_SCANNER_NOISE_LOOP, this,
                                    vFront, fEventVolume, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
                newSound.SetRelativeFrequency(fFrequencyScaling);
                newSound.SetEnvironment(SOUND_FRONT_END | SOUND_UNCANCELLABLE | SOUND_UNDUCKABLE);
                newSound.SetAudioEvent(AUDIO_EVENT_FRONTEND_SCANNER_NOISE_START);
                AESoundManager.RequestNewSound(&newSound);
            }
        }
        break;
    case AUDIO_EVENT_FRONTEND_SCANNER_NOISE_STOP:
        AESoundManager.CancelSoundsOfThisEventPlayingForThisEntity(AUDIO_EVENT_FRONTEND_SCANNER_NOISE_START, this);
        break;
    case AUDIO_EVENT_FRONTEND_SCANNER_CLICK:
        if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_FRONTEND_GAME, SND_BANK_SLOT_FRONTEND_GAME))
        {
            if (!AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(AUDIO_EVENT_FRONTEND_SCANNER_CLICK, this))
            {
                newSound.Initialise(SND_BANK_SLOT_FRONTEND_GAME, SND_GENRL_FRONTEND_GAME_SCANNER_CLICK, this, vFront,
                                    fEventVolume, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
                newSound.SetRelativeFrequency(fFrequencyScaling);
                newSound.SetEnvironment(SOUND_FRONT_END | SOUND_UNCANCELLABLE | SOUND_UNDUCKABLE);
                newSound.SetAudioEvent(AUDIO_EVENT_FRONTEND_SCANNER_CLICK);
                AESoundManager.RequestNewSound(&newSound);
            }
        }
        break;
    case AUDIO_EVENT_FRONTEND_LOADING_TUNE_START:
        // the loading tune's left and right halves, loaded into the collision and weapon slots while the game loads
        if (AEAudioHardware.IsSoundLoaded(SND_BANK_GENRL_LOADING, m_nLoadingTrackIndex * 2, SND_BANK_SLOT_COLLISIONS) &&
            AEAudioHardware.IsSoundLoaded(SND_BANK_GENRL_LOADING, m_nLoadingTrackIndex * 2 + 1,
                                          SND_BANK_SLOT_WEAPON_GEN))
        {
            if (!AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(AUDIO_EVENT_FRONTEND_LOADING_TUNE_START, this))
            {
                newSound.Initialise(SND_BANK_SLOT_COLLISIONS, m_nLoadingTrackIndex * 2, this, vLeft, fEventVolume, 1.0f,
                                    1.0f, 1.0f, 0, 0, 0.0f, 0);
                newSound.SetRelativeFrequency(fFrequencyScaling);
                newSound.SetEnvironment(SOUND_FRONT_END | SOUND_UNCANCELLABLE | SOUND_PLAY_PHYSICALLY |
                                        SOUND_UNPAUSABLE | SOUND_UNDUCKABLE | SOUND_FORCED_FRONT);
                newSound.SetAudioEvent(AUDIO_EVENT_FRONTEND_LOADING_TUNE_START);
                AESoundManager.RequestNewSound(&newSound);
                newSound.Initialise(SND_BANK_SLOT_WEAPON_GEN, m_nLoadingTrackIndex * 2 + 1, this, vRight, fEventVolume,
                                    1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
                newSound.SetRelativeFrequency(fFrequencyScaling);
                newSound.SetEnvironment(SOUND_FRONT_END | SOUND_UNCANCELLABLE | SOUND_PLAY_PHYSICALLY |
                                        SOUND_UNPAUSABLE | SOUND_UNDUCKABLE | SOUND_FORCED_FRONT);
                newSound.SetAudioEvent(AUDIO_EVENT_FRONTEND_LOADING_TUNE_START);
                AESoundManager.RequestNewSound(&newSound);
            }
        }
        return;
    case AUDIO_EVENT_FRONTEND_LOADING_TUNE_STOP:
        AESoundManager.CancelSoundsOfThisEventPlayingForThisEntity(AUDIO_EVENT_FRONTEND_LOADING_TUNE_START, this);
        break;
    }
}

void CAEFrontendAudioEntity::UpdateParameters(CAESound *pSound, Int16 PlayTime)
{
    float ProportionThrough;
    Int32 CurrentTimeMs;
    CVector BulletPassPosition;

    if (pSound)
    {
        switch (pSound->GetAudioEvent())
        {
        case AUDIO_EVENT_FRONTEND_BULLET_PASS_LEFT_REAR:
            if (PlayTime >= 0 && PlayTime <= 350)
            {
                ProportionThrough = PlayTime / 350.0f;
                BulletPassPosition = CVector(-0.1f, 0.0f, 2.0f * ProportionThrough - 1.0f);
                pSound->SetPosition(BulletPassPosition);
            }
            break;
        case AUDIO_EVENT_FRONTEND_BULLET_PASS_LEFT_FRONT:
            if (PlayTime >= 0 && PlayTime <= 350)
            {
                ProportionThrough = PlayTime / -350.0f;
                BulletPassPosition = CVector(-0.1f, 0.0f, 2.0f * ProportionThrough + 1.0f);
                pSound->SetPosition(BulletPassPosition);
            }
            break;
        case AUDIO_EVENT_FRONTEND_BULLET_PASS_RIGHT_REAR:
            if (PlayTime >= 0 && PlayTime <= 350)
            {
                ProportionThrough = PlayTime / 350.0f;
                BulletPassPosition = CVector(0.1f, 0.0f, 2.0f * ProportionThrough - 1.0f);
                pSound->SetPosition(BulletPassPosition);
            }
            break;
        case AUDIO_EVENT_FRONTEND_BULLET_PASS_RIGHT_FRONT:
            if (PlayTime >= 0 && PlayTime <= 350)
            {
                ProportionThrough = PlayTime / -350.0f;
                BulletPassPosition = CVector(0.1f, 0.0f, 2.0f * ProportionThrough + 1.0f);
                pSound->SetPosition(BulletPassPosition);
            }
            break;
        case AUDIO_EVENT_FRONTEND_CAR_RESPRAY:
            if (PlayTime > 0)
            {
                CurrentTimeMs = CTimer::GetTimeInMilliseconds();
                if (CurrentTimeMs > m_nResprayStartTimeMs + 1900)
                    pSound->StopSoundAndForget();
            }
            break;
        case AUDIO_EVENT_FRONTEND_TIMER_COUNT:
            if (PlayTime > 0)
            {
                CurrentTimeMs = CTimer::GetTimeInMilliseconds();
                if (CurrentTimeMs > m_nLastFrontendTimerCountTimeMs + 100)
                    pSound->StopSoundAndForget();
            }
            break;
        }

        if (pSound == m_pWakeupAmplifierSound && PlayTime == -1)
        {
            m_pWakeupAmplifierSound = NULL;
            m_bWakeupAmplifierEventTriggered = false;
        }
    }
}

Bool8 CAEFrontendAudioEntity::IsRadioTuneSoundActive()
{
    if (CTimer::m_UserPause || CTimer::m_CodePause)
        return m_RadioTuneSoundInPause.GetCurrentlyInUse();
    return m_RadioTuneSound.GetCurrentlyInUse();
}
