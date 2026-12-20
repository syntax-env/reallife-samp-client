// AddAudioEvent: the right-hand thunder sounds (the second and fourth Initialise) play at `0.4f *
// gfThunderFrequencyVariations[...]` with no `* 0.8909f`: the line table has a single multiply for them (655:55,
// 669:68) where the left ones have two (649:55 and 650:55, 663:68 and 664:55).
// UpdateParameters: the wind code reads the DWARF's non-const statics (AE_WIND_*,
// AE_SWITCH_PROBABILITY; no location, so GlobalOpt folds them late) and the frequency step writes sfOldFreqLeft with
// MIN/MAX in each arm and calls SetRelativeFrequency(sfOldFreqLeft) once (fWindFreq stays declared and unused, as the
// DWARF lists it with no location): the loads of the statics make the MIN/MAX diamonds too costly for the first
// SimplifyCFG, and the line-408 MAX's false edge then reaches the shared store as a branch (vcmpe + vorrgt).
#include "AEWeatherAudioEntity.h"
#include "PC/GameAudioEvents.h"
#include "PC/SoundBankSlots.h"
#include "PC/SoundBanks.h"
#include "PC/Sounds.h"
#include "AEAudioHardware.h"
#include "AEAudioUtility.h"
#include "AESoundManager.h"
#include "AETwinLoopSoundManager.h"
#include "../Collision/ColPoint.h"
#include "../Core/Camera.h"
#include "../Core/Game.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Maths/Maths.h"
#include "../Peds/PlayerPed.h"
#include "../Renderer/weather.h"
#include "../Renderer/zonecull.h"
#include "../Vehicles/Vehicle.h"

// name ours, not the original's (unconfirmed)
#define WEATHER_LOOP_MIN_VOLUME_DB -50.0f  // the loops start at this volume, and fade down to it before they stop
#define RAIN_VOLUME_STEP_DB 0.5f  // the rain's volume moves this much per update towards its target
#define RAIN_DROP_VOLUME_OFFSET_DB -15.0f  // a drop plays this far under the rain,
#define RAIN_DROP_VOLUME_VARIATION_DB 6.0f  // give or take a random amount up to this
#define WIND_MAX_CAMERA_HEIGHT 500.0f  // the wind's height ratio is the camera's height over this, clamped to 0-1
#define CITY_NOISE_MIN_RELATIVE_SPEED 0.35f  // the city noise is boosted by what the camera passes faster than this,
#define CITY_NOISE_MAX_RELATIVE_SPEED 1.3f  // fully at this speed,
#define CITY_NOISE_RANGE 6.0f  // and within this distance (and height difference)
#define CITY_NOISE_VOLUME_STEP_DB 0.3f

// The weather's own tags for its sounds (CAESound::SetAudioEvent), which UpdateParameters switches on: names ours, not
// the original's (unconfirmed). Macros: the original unit's DWARF has no enum for them
#define AE_WEATHER_SOUND_THUNDER_NEAR 1  // the explosions bank's near crack, fading in
#define AE_WEATHER_SOUND_THUNDER_DISTANT 2  // its distant rumble
#define AE_WEATHER_SOUND_CITY_NOISE 3
#define AE_WEATHER_SOUND_WIND_LEFT 4
#define AE_WEATHER_SOUND_WIND_RIGHT 5

float gfThunderFrequencyVariations[3] = {1.15f, 1.0f, 0.85f};

float CAEWeatherAudioEntity::m_sfRainVolume = AE_VOLUME_SILENT_DB;
Int16 CAEWeatherAudioEntity::m_snLastRainDropSoundID = SND_GENRL_RAIN_DROP01;
CAETwinLoopSoundEntity CAEWeatherAudioEntity::m_sRainSoundL;
CAETwinLoopSoundEntity CAEWeatherAudioEntity::m_sRainSoundR;

static float AE_WIND_MIN_VOLUME = -33.0f;
static float AE_WIND_VOLUME_STEP_UP_SIZE = 0.6f;
static float AE_WIND_VOLUME_STEP_DOWN_SIZE = 0.6f;
static float AE_WIND_MAX_VOLUME = 21.0f;
static float AE_WIND_MAX_FREQ = 1.2f;
static float AE_WIND_FREQ_STEP_UP_SIZE = 0.1f;
static float AE_WIND_FREQ_STEP_DOWN_SIZE = 0.1f;
static float sfWindOffset;
static bool sbWindOffset = true;
static float sfWindFreq;
static float sfOldFreqLeft = 1.0f;
static float AE_SWITCH_PROBABILITY = 0.07f;
static float fWindRatioLowerRange[3][2] = {{0.0f, 0.0f}, {0.3f, 0.4f}, {1.0001f, 0.5f}};
static float fWindRatioUpperRange[3][2] = {{0.0f, 0.5f}, {0.3f, 1.0f}, {1.0001f, 1.0f}};

void CAEWeatherAudioEntity::StaticReset()
{
    m_sfRainVolume = AE_VOLUME_SILENT_DB;

    if (m_sRainSoundL.GetCurrentlyInUse())
        m_sRainSoundL.StopSoundAndForget();
    if (m_sRainSoundR.GetCurrentlyInUse())
        m_sRainSoundR.StopSoundAndForget();
}

void CAEWeatherAudioEntity::Service()
{
    Int16 RainDropSoundID;
    float fNewRainVolume, fRainDropVolume;
    CVector vLeft(-1.0f, 0.0f, 0.0f);
    CVector vLeft65(-0.906f, 0.423f, 0.0f);
    CVector vLeft115(-0.906f, -0.423f, 0.0f);
    CVector vRight(1.0f, 0.0f, 0.0f);
    CVector vRight65(0.906f, 0.423f, 0.0f);
    CVector vRight115(0.906f, -0.423f, 0.0f);
    CVector vRainDropPosition;
    CAESound newSound;

    if (CGame::currArea == AREA_MAIN_MAP)
    {
        if (!AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(AE_WEATHER_SOUND_CITY_NOISE, this))
        {
            if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_FRONTEND_GAME, SND_BANK_SLOT_FRONTEND_GAME))
            {
                newSound.Initialise(SND_BANK_SLOT_FRONTEND_GAME, SND_GENRL_FRONTEND_GAME_CITY_NOISE_L, this, vLeft65,
                                    WEATHER_LOOP_MIN_VOLUME_DB, 1.0f, 1.0f, 1.0f, 0,
                                    SOUND_FRONT_END | SOUND_REQUEST_UPDATES | SOUND_FORCED_FRONT, 0.0f, 0);
                newSound.SetAudioEvent(AE_WEATHER_SOUND_CITY_NOISE);
                AESoundManager.RequestNewSound(&newSound);

                newSound.Initialise(
                    SND_BANK_SLOT_FRONTEND_GAME, SND_GENRL_FRONTEND_GAME_CITY_NOISE_L, this, vRight65,
                    WEATHER_LOOP_MIN_VOLUME_DB, 1.0f, 1.0f, 1.0f, 0,
                    SOUND_FRONT_END | SOUND_REQUEST_UPDATES | SOUND_START_PERCENTAGE | SOUND_FORCED_FRONT, 0.0f, 50);
                newSound.SetAudioEvent(AE_WEATHER_SOUND_CITY_NOISE);
                AESoundManager.RequestNewSound(&newSound);
            }
            else
                AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_FRONTEND_GAME, SND_BANK_SLOT_FRONTEND_GAME);
        }

        if (!AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(AE_WEATHER_SOUND_WIND_LEFT, this))
        {
            if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_FRONTEND_GAME, SND_BANK_SLOT_FRONTEND_GAME))
            {
                newSound.Initialise(SND_BANK_SLOT_FRONTEND_GAME, SND_GENRL_FRONTEND_GAME_WIND_L, this, vLeft65,
                                    WEATHER_LOOP_MIN_VOLUME_DB, 1.0f, 1.0f, 1.0f, 0,
                                    SOUND_FRONT_END | SOUND_REQUEST_UPDATES | SOUND_FORCED_FRONT, 0.0f, 0);
                newSound.SetAudioEvent(AE_WEATHER_SOUND_WIND_LEFT);
                AESoundManager.RequestNewSound(&newSound);
            }
            else
                AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_FRONTEND_GAME, SND_BANK_SLOT_FRONTEND_GAME);
        }

        if (!AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(AE_WEATHER_SOUND_WIND_RIGHT, this))
        {
            if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_FRONTEND_GAME, SND_BANK_SLOT_FRONTEND_GAME))
            {
                newSound.Initialise(
                    SND_BANK_SLOT_FRONTEND_GAME, SND_GENRL_FRONTEND_GAME_WIND_R, this, vRight65,
                    WEATHER_LOOP_MIN_VOLUME_DB, 1.0f, 1.0f, 1.0f, 0,
                    SOUND_FRONT_END | SOUND_REQUEST_UPDATES | SOUND_START_PERCENTAGE | SOUND_FORCED_FRONT, 0.0f, 50);
                newSound.SetAudioEvent(AE_WEATHER_SOUND_WIND_RIGHT);
                AESoundManager.RequestNewSound(&newSound);
            }
            else
                AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_FRONTEND_GAME, SND_BANK_SLOT_FRONTEND_GAME);
        }
    }

    fNewRainVolume = AE_VOLUME_SILENT_DB;
    if (CWeather::Rain > 0.0f && !CCullZones::PlayerNoRain() && !CCullZones::CamNoRain())
    {
        // `!CGame::currArea`, not `== AREA_MAIN_MAP` as elsewhere: the comparison gives other code here
        if (!CGame::currArea)
        {
            m_sfRainVolume = m_sfRainVolume > WEATHER_LOOP_MIN_VOLUME_DB ? m_sfRainVolume : WEATHER_LOOP_MIN_VOLUME_DB;
            fNewRainVolume =
                m_pAudioEventVolumes[AUDIO_EVENT_RAIN] +
                CMaths::Log10((CWeather::Rain - 0.2f > 0.0f ? CWeather::Rain - 0.2f : 0.0f) / 0.8f) * 20.0f;
        }
    }

    if (fNewRainVolume < m_sfRainVolume)
        m_sfRainVolume = m_sfRainVolume - RAIN_VOLUME_STEP_DB > fNewRainVolume ? m_sfRainVolume - RAIN_VOLUME_STEP_DB
                                                                               : fNewRainVolume;
    else if (fNewRainVolume > m_sfRainVolume)
        m_sfRainVolume = m_sfRainVolume + RAIN_VOLUME_STEP_DB < fNewRainVolume ? m_sfRainVolume + RAIN_VOLUME_STEP_DB
                                                                               : fNewRainVolume;

    if (fNewRainVolume == AE_VOLUME_SILENT_DB && m_sfRainVolume <= WEATHER_LOOP_MIN_VOLUME_DB)
    {
        m_sfRainVolume = AE_VOLUME_SILENT_DB;

        if (m_sRainSoundL.GetCurrentlyInUse())
            m_sRainSoundL.StopSoundAndForget();
        if (m_sRainSoundR.GetCurrentlyInUse())
            m_sRainSoundR.StopSoundAndForget();
    }
    else
    {
        if (m_sRainSoundL.GetCurrentlyInUse())
        {
            m_sRainSoundL.UpdateTwinLoopSound(vLeft65, m_sfRainVolume, 1.0f);

            if (m_sRainSoundL.DoSoundsSwitchThisFrame())
            {
                RainDropSoundID = m_snLastRainDropSoundID + 1;
                if (RainDropSoundID > SND_GENRL_RAIN_DROP10)
                    RainDropSoundID = SND_GENRL_RAIN_DROP01;

                fRainDropVolume = m_sfRainVolume + RAIN_DROP_VOLUME_OFFSET_DB +
                                  CAEAudioUtility::GetRandomNumberInRange(-RAIN_DROP_VOLUME_VARIATION_DB,
                                                                          RAIN_DROP_VOLUME_VARIATION_DB);

                if (CAEAudioUtility::ResolveProbability(0.5f))
                    vRainDropPosition = vLeft65;
                else
                    vRainDropPosition = vLeft115;

                newSound.Initialise(SND_BANK_SLOT_WEATHER, RainDropSoundID, this, vRainDropPosition, fRainDropVolume,
                                    1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
                newSound.SetEnvironment(SOUND_FRONT_END | SOUND_UNCANCELLABLE);
                AESoundManager.RequestNewSound(&newSound);

                m_snLastRainDropSoundID = RainDropSoundID;
            }
        }
        else
        {
            if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_RAIN, SND_BANK_SLOT_WEATHER))
            {
                AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_RAIN, SND_BANK_SLOT_WEATHER);
                return;
            }

            m_sRainSoundL.Initialise(SND_BANK_SLOT_WEATHER, SND_GENRL_RAIN_RAINSHORT, SND_GENRL_RAIN_RAINLONG, this, 65,
                                     350, 0, 0);
            m_sRainSoundL.PlayTwinLoopSound(vLeft65, m_sfRainVolume, 1.0f, 1.0f, 1.0f, 35);
        }

        if (m_sRainSoundR.GetCurrentlyInUse())
        {
            m_sRainSoundR.UpdateTwinLoopSound(vRight65, m_sfRainVolume, 1.0f);

            if (m_sRainSoundR.DoSoundsSwitchThisFrame())
            {
                RainDropSoundID = m_snLastRainDropSoundID + 1;
                if (RainDropSoundID > SND_GENRL_RAIN_DROP10)
                    RainDropSoundID = SND_GENRL_RAIN_DROP01;

                fRainDropVolume = m_sfRainVolume + RAIN_DROP_VOLUME_OFFSET_DB +
                                  CAEAudioUtility::GetRandomNumberInRange(-RAIN_DROP_VOLUME_VARIATION_DB,
                                                                          RAIN_DROP_VOLUME_VARIATION_DB);

                if (CAEAudioUtility::ResolveProbability(0.5f))
                    vRainDropPosition = vRight65;
                else
                    vRainDropPosition = vRight115;

                newSound.Initialise(SND_BANK_SLOT_WEATHER, RainDropSoundID, this, vRainDropPosition, fRainDropVolume,
                                    1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
                newSound.SetEnvironment(SOUND_FRONT_END | SOUND_UNCANCELLABLE);
                AESoundManager.RequestNewSound(&newSound);

                m_snLastRainDropSoundID = RainDropSoundID;
            }
        }
        else
        {
            if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_RAIN, SND_BANK_SLOT_WEATHER))
            {
                AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_RAIN, SND_BANK_SLOT_WEATHER);
                return;
            }

            m_sRainSoundR.Initialise(SND_BANK_SLOT_WEATHER, SND_GENRL_RAIN_RAINLONG, SND_GENRL_RAIN_RAINSHORT, this, 65,
                                     350, 50, 50);
            m_sRainSoundR.PlayTwinLoopSound(vRight65, m_sfRainVolume, 1.0f, 1.0f, 1.0f, 35);
        }
    }
}

void CAEWeatherAudioEntity::UpdateParameters(CAESound *pSound, Int16 PlayTime)
{
    UInt32 FadeInMs;
    float fEventVolume, fLinearVolume, fCityNoiseVolumeBoost, fMaxWindVolume, fOldEmittedVolume, fMaxCityNoiseVolume;
    float fRelativeVelocity = 0.0f, fCityNoiseFrequencyScaling;
    static float fCityNoiseVolumeBoostResidueLeft = 0.0f;
    static float fCityNoiseVolumeBoostResidueRight = 0.0f;
    CVector vLeft65(-0.906f, 0.423f, 0.0f);
    CVector vRight65(0.906f, 0.423f, 0.0f);
    CVector vPlayerMoveSpeed;
    CVector vEntityMoveSpeed;
    CVector vRelativeMoveSpeed;
    static CEntity *pLastEntityLeft = NULL;
    static CEntity *pLastEntityRight = NULL;
    float fHeightRatio, fWindRatioLower, fWindRatioUpper, fWind, fWindRatio, fWindFreq;

    if (PlayTime > 0)
    {
        switch (pSound->GetAudioEvent())
        {
        case AE_WEATHER_SOUND_THUNDER_NEAR:
            fEventVolume = m_pAudioEventVolumes[AUDIO_EVENT_THUNDER] +
                           CMaths::Log10(CWeather::LightningDuration * 0.75f / 20.0f + 0.25f) * 20.0f;
            FadeInMs = (1 - CWeather::LightningDuration / 20) * 500 + 100;

            if (PlayTime <= FadeInMs)
                pSound->SetEmittedVolume(fEventVolume + CMaths::Log10((float)PlayTime / FadeInMs) * 20.0f);
            else if (fEventVolume > 0.0f && PlayTime <= FadeInMs + 200)
            {
                fLinearVolume = CMaths::Pow(10.0f, fEventVolume / 20.0f);
                pSound->SetEmittedVolume(
                    CMaths::Log10(fLinearVolume + (1.0f - fLinearVolume) * (PlayTime - FadeInMs) / 200.0f) * 20.0f);
            }
            else
                pSound->SetEmittedVolume(fEventVolume < 0.0f ? fEventVolume : 0.0f);
            break;

        case AE_WEATHER_SOUND_WIND_LEFT:
        case AE_WEATHER_SOUND_WIND_RIGHT:
            fHeightRatio = (((TheCamera.GetPosition().z / WIND_MAX_CAMERA_HEIGHT) > 1.0f
                                 ? 1.0f
                                 : (TheCamera.GetPosition().z / WIND_MAX_CAMERA_HEIGHT)) < 0.0f
                                ? 0.0f
                                : ((TheCamera.GetPosition().z / WIND_MAX_CAMERA_HEIGHT) > 1.0f
                                       ? 1.0f
                                       : (TheCamera.GetPosition().z / WIND_MAX_CAMERA_HEIGHT)));
            fWindRatioLower = CAEAudioUtility::GetPiecewiseLinear(fHeightRatio, 3, fWindRatioLowerRange);
            fWindRatioUpper = CAEAudioUtility::GetPiecewiseLinear(fHeightRatio, 3, fWindRatioUpperRange);
            fWind = CWeather::WindClipped < 1.0f ? CWeather::WindClipped : 1.0f;
            fWind = fWind > 0.0f ? fWind : 0.0f;
            fWindRatio = fWindRatioLower + (fWindRatioUpper - fWindRatioLower) * fWind;

            if (CAEAudioUtility::ResolveProbability(AE_SWITCH_PROBABILITY))
                sbWindOffset = !sbWindOffset;

            sfWindOffset = fWindRatio * AE_WIND_MAX_VOLUME * (sbWindOffset ? 1.0f : 0.0f);
            sfWindFreq = fWindRatio * AE_WIND_MAX_FREQ * (sbWindOffset ? 1.0f : 0.0f);

            if (CGame::currArea == AREA_MAIN_MAP)
            {
                fMaxWindVolume = sfWindOffset + AE_WIND_MIN_VOLUME;

                if (pSound->GetEmittedVolume() < fMaxWindVolume)
                    pSound->SetEmittedVolume(pSound->GetEmittedVolume() + AE_WIND_VOLUME_STEP_UP_SIZE < fMaxWindVolume
                                                 ? pSound->GetEmittedVolume() + AE_WIND_VOLUME_STEP_UP_SIZE
                                                 : fMaxWindVolume);
                else if (pSound->GetEmittedVolume() > fMaxWindVolume)
                    pSound->SetEmittedVolume(pSound->GetEmittedVolume() - AE_WIND_VOLUME_STEP_DOWN_SIZE > fMaxWindVolume
                                                 ? pSound->GetEmittedVolume() - AE_WIND_VOLUME_STEP_DOWN_SIZE
                                                 : fMaxWindVolume);

                if (sfOldFreqLeft < sfWindFreq)
                    sfOldFreqLeft = MIN(sfOldFreqLeft + AE_WIND_FREQ_STEP_UP_SIZE, sfWindFreq);
                else if (sfOldFreqLeft > sfWindFreq)
                    sfOldFreqLeft = MAX(sfOldFreqLeft - AE_WIND_FREQ_STEP_DOWN_SIZE, 1.0f);

                pSound->SetRelativeFrequency(sfOldFreqLeft);
            }
            else
            {
                if (pSound->GetEmittedVolume() > WEATHER_LOOP_MIN_VOLUME_DB)
                    pSound->SetEmittedVolume(pSound->GetEmittedVolume() - 0.6f > WEATHER_LOOP_MIN_VOLUME_DB
                                                 ? pSound->GetEmittedVolume() - 0.6f
                                                 : WEATHER_LOOP_MIN_VOLUME_DB);
                else
                    pSound->StopSoundAndForget();
            }
            break;

        case AE_WEATHER_SOUND_CITY_NOISE:
            if (CGame::currArea == AREA_MAIN_MAP)
            {
                fMaxCityNoiseVolume = m_pAudioEventVolumes[AUDIO_EVENT_CITY_NOISE];

                CVector vCentre = TheCamera.GetPosition();
                CPlayerPed *pPlayerPed = FindPlayerPed(-1);
                if (pPlayerPed)
                    vCentre.z = pPlayerPed->GetPosition().z;

                CVector vLeftStartOffset = TheCamera.GetRight();
                vLeftStartOffset.Normalise();
                CVector vLeftEndOffset = vLeftStartOffset * 4.0f;

                CEntity *pEntity = NULL;
                CColPoint CamColPoint;

                fCityNoiseFrequencyScaling = 1.0f;
                fCityNoiseVolumeBoost = 0.0f;

                if (*pSound->GetpPosition() == vLeft65)
                {
                    CWorld::ProcessLineOfSight(vCentre + vLeftStartOffset, vCentre + vLeftEndOffset, CamColPoint,
                                               pEntity, true, true, false, true, true, false, false, false);

                    if (pEntity && pEntity != pLastEntityLeft &&
                        CMaths::Abs(TheCamera.GetPosition().z - vCentre.z) < CITY_NOISE_RANGE)
                    {
                        vPlayerMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
                        if (pPlayerPed && pPlayerPed->m_nPedFlags.bInVehicle && pPlayerPed->m_pMyVehicle)
                            vPlayerMoveSpeed = pPlayerPed->m_pMyVehicle->GetMoveSpeed();

                        vEntityMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
                        if (pEntity->GetIsPhysical())
                            vEntityMoveSpeed = ((CPhysical *)pEntity)->GetMoveSpeed();

                        CVector vFront = TheCamera.GetForward();
                        vFront.Normalise();
                        vRelativeMoveSpeed = DotProduct(vPlayerMoveSpeed, vFront) * vFront -
                                             DotProduct(vEntityMoveSpeed, vFront) * vFront;
                        fRelativeVelocity = vRelativeMoveSpeed.Magnitude();

                        if (fRelativeVelocity > CITY_NOISE_MIN_RELATIVE_SPEED)
                        {
                            float fVelocityScalingFactor =
                                (fRelativeVelocity - CITY_NOISE_MIN_RELATIVE_SPEED) /
                                (CITY_NOISE_MAX_RELATIVE_SPEED - CITY_NOISE_MIN_RELATIVE_SPEED);
                            CVector vRelativeDistance = vCentre + vLeftStartOffset - CamColPoint.GetPosition();
                            float fDistanceScalingFactor = vRelativeDistance.Magnitude() / -CITY_NOISE_RANGE + 1.0f;
                            fCityNoiseVolumeBoost =
                                CMaths::Log10(fVelocityScalingFactor * fDistanceScalingFactor) * 20.0f + 30.0f;
                            fCityNoiseFrequencyScaling = fVelocityScalingFactor * 1.75f + 1.75f;
                        }
                    }

                    fOldEmittedVolume = pSound->GetEmittedVolume();
                    if (fOldEmittedVolume < fMaxCityNoiseVolume + fCityNoiseVolumeBoost)
                    {
                        pSound->SetEmittedVolume(
                            MIN(fCityNoiseVolumeBoost + (fOldEmittedVolume + CITY_NOISE_VOLUME_STEP_DB),
                                fMaxCityNoiseVolume + fCityNoiseVolumeBoost));
                        fCityNoiseVolumeBoostResidueLeft = fCityNoiseVolumeBoost;
                    }
                    else if (fOldEmittedVolume > fMaxCityNoiseVolume + fCityNoiseVolumeBoost)
                    {
                        if (fCityNoiseVolumeBoostResidueLeft > 0.0f)
                        {
                            fOldEmittedVolume -= CITY_NOISE_VOLUME_STEP_DB;
                            fCityNoiseVolumeBoost = MIN(fCityNoiseVolumeBoostResidueLeft, 1.3f);
                            pSound->SetEmittedVolume(
                                (fOldEmittedVolume - fCityNoiseVolumeBoost > fMaxCityNoiseVolume - fCityNoiseVolumeBoost
                                     ? fOldEmittedVolume
                                     : fMaxCityNoiseVolume) -
                                fCityNoiseVolumeBoost);
                            fCityNoiseVolumeBoostResidueLeft -= fCityNoiseVolumeBoost;
                        }
                        else
                            pSound->SetEmittedVolume(
                                MAX(fOldEmittedVolume - CITY_NOISE_VOLUME_STEP_DB, fMaxCityNoiseVolume));
                    }
                    pLastEntityLeft = pEntity;
                    pSound->SetRelativeFrequency(fCityNoiseFrequencyScaling);
                }
                else
                {
                    CVector vRightStartOffset = -vLeftStartOffset;
                    CVector vRightEndOffset = -vLeftEndOffset;

                    CWorld::ProcessLineOfSight(vCentre + vRightStartOffset, vCentre + vRightEndOffset, CamColPoint,
                                               pEntity, true, true, false, true, true, false, false, false);

                    if (pEntity && pEntity != pLastEntityRight &&
                        CMaths::Abs(TheCamera.GetPosition().z - vCentre.z) < CITY_NOISE_RANGE)
                    {
                        vPlayerMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
                        if (pPlayerPed && pPlayerPed->m_nPedFlags.bInVehicle && pPlayerPed->m_pMyVehicle)
                            vPlayerMoveSpeed = pPlayerPed->m_pMyVehicle->GetMoveSpeed();

                        vEntityMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
                        if (pEntity->GetIsPhysical())
                            vEntityMoveSpeed = ((CPhysical *)pEntity)->GetMoveSpeed();

                        CVector vFront = TheCamera.GetForward();
                        vFront.Normalise();
                        vRelativeMoveSpeed = DotProduct(vPlayerMoveSpeed, vFront) * vFront -
                                             DotProduct(vEntityMoveSpeed, vFront) * vFront;
                        fRelativeVelocity = vRelativeMoveSpeed.Magnitude();

                        if (fRelativeVelocity > CITY_NOISE_MIN_RELATIVE_SPEED)
                        {
                            float fVelocityScalingFactor =
                                (fRelativeVelocity - CITY_NOISE_MIN_RELATIVE_SPEED) /
                                (CITY_NOISE_MAX_RELATIVE_SPEED - CITY_NOISE_MIN_RELATIVE_SPEED);
                            CVector vRelativeDistance = vCentre + vLeftStartOffset - CamColPoint.GetPosition();
                            float fDistanceScalingFactor = vRelativeDistance.Magnitude() / -CITY_NOISE_RANGE + 1.0f;
                            fCityNoiseVolumeBoost =
                                CMaths::Log10(fVelocityScalingFactor * fDistanceScalingFactor) * 20.0f + 30.0f;
                            fCityNoiseFrequencyScaling = fVelocityScalingFactor * 1.75f + 1.75f;
                        }
                    }

                    fOldEmittedVolume = pSound->GetEmittedVolume();
                    if (fOldEmittedVolume < fMaxCityNoiseVolume + fCityNoiseVolumeBoost)
                    {
                        pSound->SetEmittedVolume(
                            MIN(fCityNoiseVolumeBoost + (fOldEmittedVolume + CITY_NOISE_VOLUME_STEP_DB),
                                fMaxCityNoiseVolume + fCityNoiseVolumeBoost));
                        fCityNoiseVolumeBoostResidueRight = fCityNoiseVolumeBoost;
                    }
                    else if (fOldEmittedVolume > fMaxCityNoiseVolume + fCityNoiseVolumeBoost)
                    {
                        if (fCityNoiseVolumeBoostResidueRight > 0.0f)
                        {
                            fOldEmittedVolume -= CITY_NOISE_VOLUME_STEP_DB;
                            fCityNoiseVolumeBoost = MIN(fCityNoiseVolumeBoostResidueRight, 1.3f);
                            pSound->SetEmittedVolume(
                                (fOldEmittedVolume - fCityNoiseVolumeBoost > fMaxCityNoiseVolume - fCityNoiseVolumeBoost
                                     ? fOldEmittedVolume
                                     : fMaxCityNoiseVolume) -
                                fCityNoiseVolumeBoost);
                            fCityNoiseVolumeBoostResidueRight -= fCityNoiseVolumeBoost;
                        }
                        else
                            pSound->SetEmittedVolume(
                                MAX(fOldEmittedVolume - CITY_NOISE_VOLUME_STEP_DB, fMaxCityNoiseVolume));
                    }
                    pLastEntityRight = pEntity;
                    pSound->SetRelativeFrequency(fCityNoiseFrequencyScaling);
                }
            }
            else
            {
                if (pSound->GetEmittedVolume() > WEATHER_LOOP_MIN_VOLUME_DB)
                    pSound->SetEmittedVolume(pSound->GetEmittedVolume() - 0.6f > WEATHER_LOOP_MIN_VOLUME_DB
                                                 ? pSound->GetEmittedVolume() - 0.6f
                                                 : WEATHER_LOOP_MIN_VOLUME_DB);
                else
                    pSound->StopSoundAndForget();
            }
            break;
        }
    }
}

void CAEWeatherAudioEntity::AddAudioEvent(tAudioEvent AudioEvent)
{
    Int8 ThunderFrequencyIndex;
    float fEventVolume;
    CVector vLeft65(-0.906f, 0.423f, 0.0f);
    CVector vRight65(0.906f, 0.423f, 0.0f);
    CAESound LocalSound;

    if (AudioEvent == AUDIO_EVENT_THUNDER)
    {
        if (CGame::currArea == AREA_MAIN_MAP && !CCullZones::PlayerNoRain() && !CCullZones::CamNoRain())
        {
            if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_EXPLOSIONS, SND_BANK_SLOT_EXPLOSIONS))
            {
                fEventVolume = m_pAudioEventVolumes[AUDIO_EVENT_THUNDER] +
                               CMaths::Log10(CWeather::LightningDuration * 0.75f / 20.0f + 0.25f) * 20.0f;

                ThunderFrequencyIndex = (m_nLastThunderFrequencyIndex + 1) % 3;
                m_nLastThunderFrequencyIndex = ThunderFrequencyIndex;

                LocalSound.Initialise(SND_BANK_SLOT_EXPLOSIONS, SND_GENRL_EXPLOSIONS_NEAR_L, this, vLeft65,
                                      AE_VOLUME_SILENT_DB, 1.0f,
                                      gfThunderFrequencyVariations[ThunderFrequencyIndex] * 0.4f * 0.8909f, 1.0f, 0,
                                      SOUND_FRONT_END | SOUND_UNCANCELLABLE | SOUND_REQUEST_UPDATES, 0.0f, 0);
                LocalSound.SetAudioEvent(AE_WEATHER_SOUND_THUNDER_NEAR);
                AESoundManager.RequestNewSound(&LocalSound);
                LocalSound.Initialise(SND_BANK_SLOT_EXPLOSIONS, SND_GENRL_EXPLOSIONS_NEAR_L, this, vRight65,
                                      AE_VOLUME_SILENT_DB, 1.0f,
                                      gfThunderFrequencyVariations[ThunderFrequencyIndex] * 0.4f, 1.0f, 0,
                                      SOUND_FRONT_END | SOUND_UNCANCELLABLE | SOUND_REQUEST_UPDATES, 0.0f, 0);
                LocalSound.SetAudioEvent(AE_WEATHER_SOUND_THUNDER_NEAR);
                AESoundManager.RequestNewSound(&LocalSound);

                LocalSound.Initialise(SND_BANK_SLOT_EXPLOSIONS, SND_GENRL_EXPLOSIONS_DISTANT_L, this, vLeft65,
                                      fEventVolume < 0.0f ? fEventVolume : 0.0f, 1.0f,
                                      gfThunderFrequencyVariations[ThunderFrequencyIndex] * 0.4f * 0.8909f, 1.0f, 0,
                                      SOUND_FRONT_END | SOUND_UNCANCELLABLE | SOUND_REQUEST_UPDATES | SOUND_ROLLED_OFF,
                                      0.0f, 0);
                LocalSound.SetAudioEvent(AE_WEATHER_SOUND_THUNDER_DISTANT);
                AESoundManager.RequestNewSound(&LocalSound);
                LocalSound.Initialise(SND_BANK_SLOT_EXPLOSIONS, SND_GENRL_EXPLOSIONS_DISTANT_L, this, vRight65,
                                      fEventVolume < 0.0f ? fEventVolume : 0.0f, 1.0f,
                                      gfThunderFrequencyVariations[ThunderFrequencyIndex] * 0.4f, 1.0f, 0,
                                      SOUND_FRONT_END | SOUND_UNCANCELLABLE | SOUND_REQUEST_UPDATES | SOUND_ROLLED_OFF,
                                      0.0f, 0);
                LocalSound.SetAudioEvent(AE_WEATHER_SOUND_THUNDER_DISTANT);
                AESoundManager.RequestNewSound(&LocalSound);
            }
            else
                AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_EXPLOSIONS, SND_BANK_SLOT_EXPLOSIONS);
        }
    }
}
