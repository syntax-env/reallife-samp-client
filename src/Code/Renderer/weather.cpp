#include "weather.h"
#include "specialfx.h"
#include "zonecull.h"
#include "PostEffects.h"
#include "Sprite.h"
#include "../../RWMBR/SDK/src/pipe/p2/baim3d.h"
#include "../Animation/CutsceneMgr.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "../Collision/Collision.h"
#include "../Core/Camera.h"
#include "../Core/Clock.h"
#include "../Core/Game.h"
#include "../Core/General.h"
#include "../Core/Pad.h"
#include "../Core/TimeCycle.h"
#include "../Core/Timer.h"
#include "../Core/player.h"
#include "../Core/World.h"
#include "../Collision/ColPoint.h"
#include "../Vehicles/Vehicle.h"
#include "../Effects/fx.h"
#include "../Effects/fxSystem.h"
#include "../Effects/fxUtils.h"
#include "../FrontEnd/MobileSettings.h"
#include "../Maths/Maths.h"
#include "../Peds/Ped.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/PedIntelligence.h"
#include "../Task/Task.h"
#include "../Task/TaskManager.h"

#define WEATHER_MAX(a, b) ((a) > (b) ? (a) : (b))
#define WEATHER_MIN(a, b) ((a) < (b) ? (a) : (b))

// Names ours, not the original's (unconfirmed)
#define WEATHER_LIST_LENGTH 64  // a region's weather list: one entry per game hour, so a cycle of 64 hours
#define NUM_RAIN_STREAKS 128
// name ours, not the original's (unconfirmed)
#define WEATHER_CHANGE_MAX_CAMERA_Z 950.0f  // the weather moves on through its list only with the camera below this
#define LIGHTNING_START_CHANCE 200  // a burst starts on a frame with this chance in 65536,
#define LIGHTNING_END_CHANCE 24  // and ends with this chance in 256
#define LIGHTNING_FLASH_TOGGLE_MS 50  // a burst's flash turns on or off at most this often
#define THUNDER_DELAY_PER_FRAME_MS 150  // the thunder comes later the shorter the burst
#define WEATHER_MAX_CHANGE_PER_STEP 0.005f  // rain and sandstorm move this much at most per time step
#define NUM_WIND_VARIATIONS 16  // WindVariation's and DyingDown's entries

float Windyness[23] = {0.0f, 0.25f, 0.0f, 0.2f, 0.7f, 0.25f, 0.0f, 0.7f, 1.0f, 0.0f, 0.2f, 0.0f,
                       0.4f, 0.0f,  0.3f, 0.7f, 1.0f, 0.0f,  0.3f, 1.5f, 0.0f, 0.0f, 0.0f};

CAEWeatherAudioEntity CWeather::m_WeatherAudioEntity;
Int16 CWeather::OldWeatherType;
Int16 CWeather::NewWeatherType;
Int16 CWeather::ForcedWeatherType;
Int16 CWeather::WeatherRegion;
Int32 CWeather::WeatherTypeInList;
float CWeather::InterpolationValue;
float CWeather::WetRoads;
float CWeather::CloudCoverage;
float CWeather::Foggyness;
float CWeather::Foggyness_SF;
float CWeather::ExtraSunnyness;
float CWeather::UnderWaterness;
float CWeather::WaterDepth;
float CWeather::InTunnelness;
float CWeather::Rain;
float CWeather::Sandstorm;
float CWeather::Wind;
CVector CWeather::WindDir;
float CWeather::WindClipped;
float CWeather::Wavyness;
float CWeather::Rainbow;
float CWeather::SunGlare;
float CWeather::HeatHaze;
float CWeather::HeatHazeFXControl;
float CWeather::WaterFog;
float CWeather::WaterFogFXControl;
float CWeather::HeadLightsSpectrum;
bool CWeather::LightningBurst;
bool CWeather::LightningFlash;
UInt32 CWeather::LightningStart;
UInt32 CWeather::LightningDuration;
UInt32 CWeather::WhenToPlayLightningSound;
UInt32 CWeather::LightningFlashLastChange;
Int32 CWeather::LightningStartX;
Int32 CWeather::LightningStartY;
Int32 CWeather::CurrentRainParticleStrength;
CVector CWeather::TwisterPos[3];
Int32 CWeather::TwisterIndex;
float CWeather::Earthquake;
Int32 CWeather::StreamAfterRainTimer = 800;
bool CWeather::bScriptsForceRain;
float CWeather::TrafficLightsBrightness;

// Each region's weather (WEATHER_* types) for each hour of the cycle
Int8 WeatherTypesListDefault[WEATHER_LIST_LENGTH] = {
    13, 13, 13, 13, 13, 13, 13, 13, 14, 15, 9,  9,  15, 14, 13, 14, 14, 13, 13, 13, 13, 14,
    14, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 14, 14, 14, 14, 14, 14, 15, 9,  9,  15,
    16, 16, 16, 16, 15, 14, 14, 14, 14, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13,
};

Int8 WeatherTypesListLA[WEATHER_LIST_LENGTH] = {
    2, 2, 0, 0, 0, 2, 2, 2, 3, 0, 3, 2, 0, 0, 3,  3, 3, 4, 4, 0, 0, 1, 1, 0, 2, 2, 2, 2, 2, 2, 2, 2,
    2, 2, 3, 3, 3, 3, 3, 3, 2, 2, 3, 3, 0, 0, 16, 0, 4, 1, 1, 1, 1, 0, 0, 2, 2, 2, 2, 2, 2, 2, 2, 2,
};

Int8 WeatherTypesListSF[WEATHER_LIST_LENGTH] = {
    5, 5, 5, 5, 5, 7, 7, 9, 9, 7, 5, 5, 5, 5, 5, 7, 7, 7, 8, 8, 7, 7, 5, 5, 5, 5, 6, 6, 5, 7, 9, 9,
    7, 5, 5, 7, 5, 5, 6, 6, 5, 5, 5, 7, 7, 8, 8, 7, 7, 9, 9, 5, 5, 6, 6, 6, 5, 5, 6, 7, 7, 6, 6, 5,
};

Int8 WeatherTypesListVegas[WEATHER_LIST_LENGTH] = {
    11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 10, 10, 10,
    10, 10, 11, 11, 11, 11, 11, 11, 11, 11, 11, 10, 11, 11, 11, 11, 10, 11, 11, 11, 11, 11,
    11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 10, 10, 12, 12, 10, 12, 10, 10,
};

Int8 WeatherTypesListDesert[WEATHER_LIST_LENGTH] = {
    17, 17, 17, 19, 19, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 18, 18, 18,
    18, 18, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 19, 19, 19, 17, 17, 17, 17,
    17, 17, 17, 17, 17, 17, 18, 18, 18, 17, 17, 17, 17, 17, 17, 17, 19, 19, 19, 17,
};

void CWeather::Init()
{
    NewWeatherType = 0;
    OldWeatherType = 0;
    WeatherRegion = WEATHERREGION_DEFAULT;
    InterpolationValue = 0.0f;
    WeatherTypeInList = 0;
    ForcedWeatherType = -1;  // none: the region's list decides
    WhenToPlayLightningSound = 0;

    bScriptsForceRain = false;
    Rain = 0.0f;
    Sandstorm = 0.0f;
    CurrentRainParticleStrength = 0;
    InTunnelness = 0.0f;

    LightningStartX = 0;
    LightningStartY = 0;
    StreamAfterRainTimer = 0;
}

void CWeather::Update()
{
    float NewInterpolationValue;
    float DesiredRain, DesiredSandstorm, NewWindyness, OldWindyness;

    if (EVERY_N_FRAMES(16))
        UpdateWeatherRegion(NULL);

    NewInterpolationValue = (CClock::GetGameClockMinutes() + CClock::GetGameClockSeconds() / 60.0f) / 60.0f;

    if (NewInterpolationValue < InterpolationValue)
    {
        UpdateWeatherRegion(NULL);

        OldWeatherType = NewWeatherType;

        if (ForcedWeatherType < 0)
        {
            if (TheCamera.GetPosition().z < WEATHER_CHANGE_MAX_CAMERA_Z)
            {
                WeatherTypeInList = (WeatherTypeInList + 1) % WEATHER_LIST_LENGTH;

                Int8 *pWeatherList = FindWeatherTypesList();
                NewWeatherType = pWeatherList[WeatherTypeInList];
            }
        }
        else
        {
            NewWeatherType = ForcedWeatherType;
        }
    }

#ifdef SAMP_BUILD
    // Multiplayer: keep weather strictly locked to server's ForcedWeatherType without regional drift.
    if (ForcedWeatherType >= 0)
    {
        OldWeatherType = ForcedWeatherType;
        NewWeatherType = ForcedWeatherType;
    }
#endif

    InterpolationValue = NewInterpolationValue;

    if (IsRainy(NewWeatherType) && IsRainy(OldWeatherType) && !CCullZones::CamNoRain() &&
        !(CCullZones::PlayerNoRain()) && UnderWaterness <= 0.0f && CGame::currArea == AREA_MAIN_MAP)
    {
        if (LightningBurst)
        {
            if ((CGeneral::GetRandomNumber() & 255) < LIGHTNING_END_CHANCE)
            {
                LightningBurst = false;
                LightningDuration = WEATHER_MIN(CTimer::m_FrameCounter - LightningStart, 20u);
                WhenToPlayLightningSound =
                    CTimer::GetTimeInMilliseconds() + (20 - LightningDuration) * THUNDER_DELAY_PER_FRAME_MS;
                LightningFlash = false;
            }
            else
            {
                if (CTimer::GetTimeInMilliseconds() - LightningFlashLastChange > LIGHTNING_FLASH_TOGGLE_MS)
                {
                    bool OldLightingFlash = LightningFlash;
                    LightningFlash = CGeneral::GetRandomNumber() & 1;
                    if (LightningFlash != OldLightingFlash)
                        LightningFlashLastChange = CTimer::GetTimeInMilliseconds();
                }
            }
        }
        else
        {
            if ((CGeneral::GetRandomNumber() & 0xffff) < LIGHTNING_START_CHANCE)
            {
                LightningBurst = true;
                LightningStart = CTimer::m_FrameCounter;
                LightningFlash = true;
                LightningFlashLastChange = CTimer::GetTimeInMilliseconds();
            }
            else
            {
                LightningFlash = false;
            }
        }
    }
    else
    {
        LightningBurst = LightningFlash = false;
    }

    if (WhenToPlayLightningSound != 0 && CTimer::GetTimeInMilliseconds() > WhenToPlayLightningSound)
    {
        m_WeatherAudioEntity.AddAudioEvent(AUDIO_EVENT_THUNDER);

        CPad::GetPad(0)->StartShake(40 * LightningDuration + 100, 2 * LightningDuration + 80, 0);

        WhenToPlayLightningSound = 0;
    }

    if (IsRainy(OldWeatherType))
    {
        if (IsRainy(NewWeatherType))
            WetRoads = 1.0f;
        else
            WetRoads = 1.0f - InterpolationValue;
    }
    else
    {
        if (IsRainy(NewWeatherType))
            WetRoads = InterpolationValue;
        else
            WetRoads = 0.0f;
    }

    DesiredRain = 0.0f;
    if (IsRainy(NewWeatherType))
        DesiredRain = InterpolationValue;
    if (IsRainy(OldWeatherType))
        DesiredRain += 1.0f - InterpolationValue;

    DesiredRain *= 0.7f + 0.1f * ((CTimer::GetTimeInMilliseconds() >> 13) & 3);

    float MaxRainChange = CTimer::GetTimeStep() * WEATHER_MAX_CHANGE_PER_STEP;
    float Diff = DesiredRain - Rain;
    if (CMaths::Abs(Diff) < MaxRainChange)
        Rain = DesiredRain;
    else if (Diff > 0.0f)
        Rain += MaxRainChange;
    else
        Rain -= MaxRainChange;

    DesiredSandstorm = 0.0f;
    if (NewWeatherType == WEATHER_SANDSTORM_DESERT)
        DesiredSandstorm = InterpolationValue;
    if (OldWeatherType == WEATHER_SANDSTORM_DESERT)
        DesiredSandstorm += 1.0f - InterpolationValue;

    DesiredSandstorm *= 0.7f + 0.1f * ((CTimer::GetTimeInMilliseconds() >> 13) & 3);

    float MaxSandstormChange = CTimer::GetTimeStep() * WEATHER_MAX_CHANGE_PER_STEP;
    Diff = DesiredSandstorm - Sandstorm;
    if (CMaths::Abs(Diff) < MaxSandstormChange)
        Sandstorm = DesiredSandstorm;
    else if (Diff > 0.0f)
        Sandstorm += MaxSandstormChange;
    else
        Sandstorm -= MaxSandstormChange;

    if (IsSunny(OldWeatherType) || IsExtraSunny(OldWeatherType))
        CloudCoverage = 0.0f;
    else
        CloudCoverage = 1.0f - InterpolationValue;
    if (!IsSunny(NewWeatherType) && !IsExtraSunny(NewWeatherType))
        CloudCoverage += InterpolationValue;

    if (OldWeatherType == WEATHER_SANDSTORM_DESERT || OldWeatherType == WEATHER_FOGGY_SF)
        Foggyness = 1.0f - InterpolationValue;
    else
        Foggyness = 0.0f;
    // FOGGY_SF first: the other order lets the second jump threading duplicate the Foggyness_SF block for this
    // test's false edge (the original computes it once after the join); the line table can't tell the order
    if (NewWeatherType == WEATHER_FOGGY_SF || NewWeatherType == WEATHER_SANDSTORM_DESERT)
        Foggyness += InterpolationValue;

    if (OldWeatherType == WEATHER_FOGGY_SF)
        Foggyness_SF = 1.0f - InterpolationValue;
    else
        Foggyness_SF = 0.0f;
    if (NewWeatherType == WEATHER_FOGGY_SF)
        Foggyness_SF += InterpolationValue;

    if (IsExtraSunny(OldWeatherType))
        ExtraSunnyness = 1.0f - InterpolationValue;
    else
        ExtraSunnyness = 0.0f;
    if (IsExtraSunny(NewWeatherType))
        ExtraSunnyness += InterpolationValue;

    if (IsCloudy(OldWeatherType) && IsSunny(NewWeatherType) && InterpolationValue < 0.5f &&
        CClock::GetGameClockHours() > 6 && CClock::GetGameClockHours() < 21)
        Rainbow = 1.0f - ABS(InterpolationValue - 0.25f) * 4.0f;
    else
        Rainbow = 0.0f;

    if (IsExtraSunny(OldWeatherType) || IsSunny(OldWeatherType))
        SunGlare = 1.0f - InterpolationValue;
    else
        SunGlare = 0.0f;
    if (IsExtraSunny(NewWeatherType) || IsSunny(NewWeatherType))
        SunGlare += InterpolationValue;

    if (SunGlare > 0.0f)
    {
        float SunHeight = CTimeCycle::m_VectorToSun[CTimeCycle::m_CurrentStoredValue].z;
        SunGlare *= WEATHER_MIN(SunHeight * 7.0f, 1.0f);
        SunGlare = WEATHER_MIN(WEATHER_MAX(SunGlare, 0.0f), 1.0f);

        if (!CSpecialFX::bSnapShotActive)
            SunGlare *= 1.0f - (CGeneral::GetRandomNumber() & 31) * 0.007f;
    }

    Int32 hhw01 = WEATHER_SUNNY_DESERT;
    Int32 hhw02 = WEATHER_EXTRASUNNY_DESERT;
    Int32 hhw03 = WEATHER_EXTRASUNNY_VEGAS;
    Int32 hhw04 = WEATHER_EXTRASUNNY_LA;

    if (OldWeatherType == hhw01 || OldWeatherType == hhw02 || OldWeatherType == hhw03 || OldWeatherType == hhw04)
        HeatHaze = 1.0f - InterpolationValue;
    else
        HeatHaze = 0.0f;
    if (NewWeatherType == hhw01 || NewWeatherType == hhw02 || NewWeatherType == hhw03 || NewWeatherType == hhw04)
        HeatHaze += InterpolationValue;

    if (HeatHaze > 0.0f)
    {
        Int32 hStart = CPostEffects::m_HeatHazeFXHourOfDayStart;
        Int32 hEnd = CPostEffects::m_HeatHazeFXHourOfDayEnd;

        Int32 hCurrent = CClock::ms_nGameClockHours;
        Int32 mCurrent = CClock::ms_nGameClockMinutes;
        static Int32 mLast = -1;

        static float fHeatHaze;

        bool bMinuteUpdate = false;
        if (mCurrent != mLast)
            bMinuteUpdate = true;

        HeatHazeFXControl = 0.0f;

        bool bFadeIn = false;
        bool bFadeOut = false;
        float fFadeSpeed = CPostEffects::m_fHeatHazeFXFadeSpeed;

        if (hCurrent >= hStart && hCurrent < hEnd)
            bFadeIn = true;
        else if (hCurrent >= hEnd)
            bFadeOut = true;

        if (CGame::currArea != AREA_MAIN_MAP || FindPlayerPed(-1)->GetAreaCode() != AREA_MAIN_MAP ||
            CCullZones::CamNoRain() || CCullZones::PlayerNoRain())
        {
            // in this order: bFadeOut's location list has its `true` from this block's first instruction
            bFadeIn = false;
            bFadeOut = true;
            fFadeSpeed = CPostEffects::m_fHeatHazeFXInsideBuildingFadeSpeed;
        }

        if (bFadeIn)
        {
            if (bMinuteUpdate)
                fHeatHaze += fFadeSpeed;
            if (fHeatHaze > 1.0f)
                fHeatHaze = 1.0f;

            HeatHazeFXControl = fHeatHaze;
        }

        // A separate `if` at two tabs (648:7, the condition's start: one term), not an `else`: on the fade-in path,
        // bFadeOut is false and jump threading skips the test; inside buildings it's true and the building block goes
        // straight to the fade-out arm, so only the hCurrent >= hEnd compare (624's, re-emitted) is left at 648.
        // (`if (hCurrent >= hEnd) bFadeOut = true;` without the `else` gives the same code and DWARF.)
        if (bFadeOut)
        {
            if (bMinuteUpdate)
                fHeatHaze -= fFadeSpeed;
            if (fHeatHaze < 0.0f)
                fHeatHaze = 0.0f;

            HeatHazeFXControl = fHeatHaze;
        }

        HeatHazeFXControl *= HeatHaze;

        mLast = mCurrent;
    }

    static bool bMaximumWaterFogIntensityReached;
    static float fWaterFogProcessed;
    float fWaterFogCurrent = CTimeCycle::GetWaterFogIntensityPercent() / 100.0f;

    if (CTimeCycle::GetWaterFogIntensityPercent() == 0)
        fWaterFogProcessed = 0.0f;
    if (CTimeCycle::GetWaterFogIntensityPercent() >= 95)
        bMaximumWaterFogIntensityReached = true;

    if (!bMaximumWaterFogIntensityReached)
    {
        if (fWaterFogCurrent > fWaterFogProcessed)
            fWaterFogProcessed = fWaterFogCurrent;
    }
    else
    {
        if (fWaterFogCurrent < fWaterFogProcessed)
            fWaterFogProcessed = fWaterFogCurrent;
        if (fWaterFogProcessed <= 0.0f)
            bMaximumWaterFogIntensityReached = false;
    }

    WaterFogFXControl = fWaterFogProcessed * 1.4f;

    if (WaterFogFXControl < 0.0f)
        WaterFogFXControl = 0.0f;
    if (WaterFogFXControl > 1.0f)
        WaterFogFXControl = 1.0f;

#ifdef SAMP_BUILD
    OldWindyness = (OldWeatherType >= 0 && OldWeatherType < 23) ? Windyness[OldWeatherType] : 0.0f;
    NewWindyness = (NewWeatherType >= 0 && NewWeatherType < 23) ? Windyness[NewWeatherType] : 0.0f;
#else
    OldWindyness = Windyness[OldWeatherType];
    NewWindyness = Windyness[NewWeatherType];
#endif
    Wind = (1.0f - InterpolationValue) * OldWindyness + InterpolationValue * NewWindyness;

    WindClipped = WEATHER_MIN(Wind, 1.0f);

    static float WindVariation[NUM_WIND_VARIATIONS] = {0.5f,  -0.3f, 0.8f, 0.0f, -0.4f, -0.8f, 0.3f, -0.1f,
                                                       -0.9f, -0.5f, 0.7f, 0.7f, 0.3f,  0.7f,  0.0f, -0.5f};
    static float DyingDown[NUM_WIND_VARIATIONS] = {1.0f, 0.5f, 1.0f, 0.2f, 0.4f, 1.0f, 1.0f, 1.0f,
                                                   1.0f, 0.8f, 0.0f, 1.0f, 1.0f, 0.7f, 1.0f, 1.0f};

    WindDir.x = WindClipped * 0.7f;
    WindDir.y = WindClipped * 0.7f;
    WindDir.z = 0.0f;

    Int32 VarIndex;
    float VarInterp, Erratic;

    VarIndex = (CTimer::GetTimeInMilliseconds() >> 10) % NUM_WIND_VARIATIONS;
    VarInterp = (CTimer::GetTimeInMilliseconds() & 1023) / 1024.0f;
    VarInterp = 0.5f - 0.5f * CMaths::Cos(VarInterp * PI);
    WindDir.x += WindClipped * 0.4f *
                 (WindVariation[VarIndex] * (1.0f - VarInterp) +
                  WindVariation[(VarIndex + 1) % NUM_WIND_VARIATIONS] * VarInterp);
    WindDir.y += WindClipped * 0.4f *
                 (WindVariation[(VarIndex + 3) % NUM_WIND_VARIATIONS] * (1.0f - VarInterp) +
                  WindVariation[(VarIndex + 4) % NUM_WIND_VARIATIONS] * VarInterp);
    WindDir.z += WindClipped * 0.2f *
                 (WindVariation[(VarIndex + 6) % NUM_WIND_VARIATIONS] * (1.0f - VarInterp) +
                  WindVariation[(VarIndex + 7) % NUM_WIND_VARIATIONS] * VarInterp);

    Erratic = (WindClipped - 0.5f) * 0.4f;
    if (Erratic > 0.0f)
    {
        VarIndex = (CTimer::GetTimeInMilliseconds() >> 8) % NUM_WIND_VARIATIONS;
        VarInterp = (CTimer::GetTimeInMilliseconds() & 255) / 256.0f;
        WindDir.x += Erratic * (WindVariation[VarIndex] * (1.0f - VarInterp) +
                                WindVariation[(VarIndex + 1) % NUM_WIND_VARIATIONS] * VarInterp);
        WindDir.y += Erratic * (WindVariation[(VarIndex + 3) % NUM_WIND_VARIATIONS] * (1.0f - VarInterp) +
                                WindVariation[(VarIndex + 4) % NUM_WIND_VARIATIONS] * VarInterp);
        WindDir.z += Erratic * (WindVariation[(VarIndex + 6) % NUM_WIND_VARIATIONS] * (1.0f - VarInterp) +
                                WindVariation[(VarIndex + 7) % NUM_WIND_VARIATIONS] * VarInterp);
    }

    VarIndex = (CTimer::GetTimeInMilliseconds() >> 11) % NUM_WIND_VARIATIONS;
    VarInterp = (CTimer::GetTimeInMilliseconds() & 2047) / 2048.0f;
    VarInterp = 0.5f - 0.5f * CMaths::Cos(VarInterp * PI);
    WindDir *= DyingDown[VarIndex] * (1.0f - VarInterp) + DyingDown[(VarIndex + 1) % NUM_WIND_VARIATIONS] * VarInterp;

    Wavyness = WEATHER_MIN(WindClipped + 0.3f, 1.0f);

    Rain = WEATHER_MIN(Rain, 1.0f - UnderWaterness);

    if (CClock::GetGameClockHours() > 20)
        TrafficLightsBrightness = 1.0f;
    else if (CClock::GetGameClockHours() == 20)
        TrafficLightsBrightness = CClock::GetGameClockMinutes() / 60.0f;
    else if (CClock::GetGameClockHours() > 6)
        TrafficLightsBrightness = 0.0f;
    else if (CClock::GetGameClockHours() == 6)
        TrafficLightsBrightness = 1.0f - CClock::GetGameClockMinutes() / 60.0f;
    else
        TrafficLightsBrightness = 1.0f;

    HeadLightsSpectrum = WEATHER_MIN(WEATHER_MAX(Foggyness, Rain), 1.0f);

    TrafficLightsBrightness = WEATHER_MAX(TrafficLightsBrightness, WetRoads);
    TrafficLightsBrightness = WEATHER_MAX(TrafficLightsBrightness, Foggyness);
    TrafficLightsBrightness = WEATHER_MAX(TrafficLightsBrightness, Rain);

    AddRain();

    bool bPlayerInAir = FindPlayerPed(-1)->GetPedIntelligence()->GetTaskActiveSimplest() == NULL ||
                        FindPlayerPed(-1)->GetPedIntelligence()->GetTaskActiveSimplest()->GetTaskType() !=
                            CTaskTypes::TASK_SIMPLE_CLIMB;

    if ((IsSunny(NewWeatherType) || IsExtraSunny(NewWeatherType)) && CGame::currArea == AREA_MAIN_MAP &&
        !CCutsceneMgr::IsCutsceneRunning())
    {
        if (EVERY_N_FRAMES(8) && !bPlayerInAir)
            FindPlayerPed(-1);
    }

    // The original calls the (empty) AddHeatHaze somewhere between AddRain (line 853) and UpdateInTunnelness (876):
    // the call leaves no code, but it creates AddHeatHaze's function there, which is where the original emits it.
    AddHeatHaze();

    UpdateInTunnelness();

    m_WeatherAudioEntity.Service();
}

void CWeather::UpdateWeatherRegion(CVector *pCoors)
{
    CVector Coors = TheCamera.GetPosition();
    if (pCoors)
        Coors = *pCoors;

    if (Coors.x > 1000.0f && Coors.y > 910.0f)
        WeatherRegion = WEATHERREGION_VEGAS;
    else if (Coors.x > -850.0f && Coors.x < 1000.0f && Coors.y > 1280.0f)
        WeatherRegion = WEATHERREGION_DESERT;
    else if (Coors.x < -1430.0f && Coors.y > -580.0f && Coors.y < 1430.0f)
        WeatherRegion = WEATHERREGION_SF;
    else if (Coors.x > 250.0f && Coors.x < 3000.0f && Coors.y > -3000.0f && Coors.y < -850.0f)
        WeatherRegion = WEATHERREGION_LA;
    else
        WeatherRegion = WEATHERREGION_DEFAULT;
}

void CWeather::ForceWeather(Int16 Type)
{
    ForcedWeatherType = Type;
}

void CWeather::ForceWeatherNow(Int16 Type)
{
    ForcedWeatherType = Type;
    NewWeatherType = OldWeatherType = Type;
}

void CWeather::SetWeatherToAppropriateTypeNow()
{
#ifdef SAMP_BUILD
    // Multiplayer: never let single-player regional weather overwrite server weather.
    if (ForcedWeatherType >= 0)
        return;
#endif
    Int8 *pWeatherList;

    CVector Coors = FindPlayerCoors(-1);
    UpdateWeatherRegion(&Coors);

    pWeatherList = FindWeatherTypesList();

    ForcedWeatherType = -1;
    NewWeatherType = OldWeatherType = pWeatherList[0];
}

void CWeather::ReleaseWeather()
{
#ifdef SAMP_BUILD
    // Multiplayer: server controls weather exclusively via RPC_InitGame / RPC_Weather.
    return;
#endif
    ForcedWeatherType = -1;
}

Int8 *CWeather::FindWeatherTypesList()
{
    switch (WeatherRegion)
    {
    case WEATHERREGION_LA:
        return WeatherTypesListLA;
    case WEATHERREGION_SF:
        return WeatherTypesListSF;
    case WEATHERREGION_VEGAS:
        return WeatherTypesListVegas;
    case WEATHERREGION_DESERT:
        return WeatherTypesListDesert;
    default:
        return WeatherTypesListDefault;
    }
}

void CWeather::AddStreamAfterRain()
{
}

void CWeather::AddSandStormParticles()
{
    FxPrtMult_c fxMults(0.67f, 0.65f, 0.55f, 0.25f, 1.0f, 0.0f, 0.2f);
    CVector RoughPos, Pos;

    RoughPos = TheCamera.GetPosition();
    RoughPos.x += TheCamera.GetMatrix().GetForward().x * 10.0f;
    RoughPos.y += TheCamera.GetMatrix().GetForward().y * 10.0f;

    if (MobileSettings::Get(MS_Visuals) == 0)
    {
        if (!(CGeneral::GetRandomNumber() & 1))
            return;
    }

    if (CGeneral::GetRandomNumber() % 3 == 0)
    {
        Pos = RoughPos;
        Pos.x += CGeneral::GetRandomNumberInRange(-20.0f, 20.0f);
        Pos.y += CGeneral::GetRandomNumberInRange(-20.0f, 20.0f);
        Pos.z += CGeneral::GetRandomNumberInRange(-2.0f, 5.0f);

        CVector vel = WindDir * 25.0f;

        g_fx.m_fxSysSand2->AddParticle(&Pos, &vel, 0.0f, &fxMults, -1.0f, 1.2f, 0.6f, 0);
    }
}

static bool pPrevRain;

void CWeather::AddRain()
{
    if (CCullZones::CamNoRain() || CCullZones::PlayerNoRain() || UnderWaterness > 0.0f ||
        CGame::currArea != AREA_MAIN_MAP || (FindPlayerPed(-1) && FindPlayerPed(-1)->GetAreaCode() != AREA_MAIN_MAP))
        return;

    if (TheCamera.GetPosition().z > 900.0f)
        return;

    if (TheCamera.GetLookingLRBFirstPerson() == true)
    {
        CVehicle *vehicle = FindPlayerVehicle(-1, false);
        if (vehicle && vehicle->CarHasRoof())
            return;
    }

    if (Rain > 0.0f)
    {
        StreamAfterRainTimer = 800;
        pPrevRain = true;
    }
    else if (pPrevRain == true)
    {
        if (StreamAfterRainTimer > 0)
        {
            StreamAfterRainTimer--;
        }
        else
        {
            StreamAfterRainTimer = 800;
            pPrevRain = false;
        }
    }

    if (Wind > 1.01f && !CCullZones::CamNoRain() && !CCullZones::PlayerNoRain() && UnderWaterness <= 0.0f)
        AddSandStormParticles();

    static float rainAlpha;

    if (Rain > 0.1f || rainAlpha != 0.0f)
    {
        CRGBA dummyCol(0, 0, 0, 0);
        const int32 NumOfRainDrop = Rain * 5.0f;
        const float range = WEATHER_MAX(Rain * 10.0f, 40.0f);
        const int32 Splash_Num = 15 + (int32)(CWeather::Rain * 2.0f);
        Int32 i, j;
        Int16 Random;
        float Distance, Angle;
        CVector Pos, Speed, SplashPos;
        CColPoint TestColPoint;
        CEntity *TestEntity;

        for (i = 0; i < NumOfRainDrop; i++)
        {
            FxPrtMult_c fxMults(1.0f, 1.0f, 1.0f, 0.25f, 0.02f, 0.0f, 0.03f);
            RwV3d zeroVec = {0.0f, 0.0f, 0.0f};

            Distance = CGeneral::GetRandomNumberInRange(0.0f, range * 0.5f);

            Random = CGeneral::GetRandomNumber();
            if (Random & 1)
                Angle = (CGeneral::GetRandomNumber() & 255) * (6.28f / 256.0f);
            else
                Angle = ((Random & 255) - 128) * 0.00625f + TheCamera.Orientation;

            Pos.x = TheCamera.GetPosition().x + Distance * CMaths::Sin(Angle);
            Pos.y = TheCamera.GetPosition().y + Distance * CMaths::Cos(Angle);
            Pos.z = 0.0f;

            if (CWorld::ProcessVerticalLine(Pos + CVector(0.0f, 0.0f, 40.0f), -40.0f, TestColPoint, TestEntity, true,
                                            false, false, false, true, false, NULL))
            {
                Pos.z = TestColPoint.GetPosition().z + 0.1f;

                for (j = 0; j < Splash_Num; j++)
                {
                    SplashPos = Pos;
                    SplashPos.x += CGeneral::GetRandomNumberInRange(-15.0f, 15.0f);
                    SplashPos.y += CGeneral::GetRandomNumberInRange(-15.0f, 15.0f);
                    CGeneral::GetRandomNumber();

                    g_fx.m_fxSysSplash->AddParticle(&SplashPos, &zeroVec, 0.0f, &fxMults, -1.0f, 1.2f, 0.6f, 0);
                }
            }
        }

        {
            if (rainAlpha < Rain * 0.2f)
                rainAlpha += 0.0025f;
            if (rainAlpha > Rain * 0.2f)
                rainAlpha -= 0.0025f;
            rainAlpha = WEATHER_MAX(rainAlpha, 0.0f);

            // The DWARF has a block from the rainAlpha updates to the end, and rainAlphaMult at function scope
            // with no location: a block-scope static.
            static float rainAlphaMult = 1.0f;
            rainAlpha = WEATHER_MIN(rainAlpha * rainAlphaMult, 1.0f);

            FxPrtMult_c fxMults(0.9f, 0.9f, 1.0f, rainAlpha, 1.0f, 0.0f, 0.2f);

            CVector RoughPos = TheCamera.GetPosition();
            RoughPos.x += TheCamera.GetMatrix().GetForward().x * 10.0f;
            RoughPos.y += TheCamera.GetMatrix().GetForward().y * 10.0f;

            if (CGeneral::GetRandomNumber() % 3 == 0)
            {
                Pos = RoughPos;
                Pos.x += CGeneral::GetRandomNumberInRange(-20.0f, 20.0f);
                Pos.y += CGeneral::GetRandomNumberInRange(-20.0f, 20.0f);
                Pos.z += CGeneral::GetRandomNumberInRange(-2.0f, 5.0f);

                CVector vel = WindDir * 15.0f;

                g_fx.m_fxSysSand2->AddParticle(&Pos, &vel, 0.0f, &fxMults, -1.0f, 1.2f, 0.6f, 0);
            }
        }
    }
}

void CWeather::RenderRainStreaks()
{
    Int32 RainStrength = Rain * 110.0f;

    if (CTimer::m_CodePause)
        return;

    RainStrength = (64.0f - CTimeCycle::m_FogReduction) / 64.0f * RainStrength;

    if (CurrentRainParticleStrength < RainStrength)
        CurrentRainParticleStrength++;
    if (CurrentRainParticleStrength > RainStrength)
        CurrentRainParticleStrength--;
    CurrentRainParticleStrength = CurrentRainParticleStrength > 0 ? CurrentRainParticleStrength : 0;
    if (CurrentRainParticleStrength == 0)
        return;

    if (CCullZones::CamNoRain() || CCullZones::PlayerNoRain() || UnderWaterness > 0.0f ||
        CGame::currArea != AREA_MAIN_MAP || TheCamera.GetPosition().z > 900.0f)
        return;

    TempBufferIndicesStored = 0;
    TempBufferVerticesStored = 0;

    static RwInt32 *yCoor = NULL;
    static RwInt32 *xCoor = NULL;
    static RwInt32 *zCoor = NULL;
    static RwUInt8 *rainAlpha = NULL;
    int32 i;

    if (xCoor == NULL)
    {
        xCoor = new RwInt32[NUM_RAIN_STREAKS];
        yCoor = new RwInt32[NUM_RAIN_STREAKS];
        zCoor = new RwInt32[NUM_RAIN_STREAKS];
        rainAlpha = new RwUInt8[NUM_RAIN_STREAKS];

        for (i = 0; i < NUM_RAIN_STREAKS; i++)
        {
            yCoor[i] = 0;
            xCoor[i] = 0;
            zCoor[i] = 0;
            rainAlpha[i] = CurrentRainParticleStrength * 0.6f;
        }
    }

    float x, z, y;
    float ySize;

    CVector vec;

    for (i = 0; i < NUM_RAIN_STREAKS; i++)
    {
        vec.x = xCoor[i] - TheCamera.GetPosition().x;
        vec.y = yCoor[i] - TheCamera.GetPosition().y;
        vec.z = zCoor[i] - TheCamera.GetPosition().z;
        if (rainAlpha[i] == 0 || zCoor[i] <= 0 || vec.Magnitude() > 8.0f)
        {
            xCoor[i] = TheCamera.GetPosition().x + TheCamera.m_cameraMatrix.GetForward().x * 6.0f +
                       CGeneral::GetRandomNumberInRange(-2.5f, 2.5f);
            yCoor[i] = TheCamera.GetPosition().y + TheCamera.m_cameraMatrix.GetForward().y * 6.0f +
                       CGeneral::GetRandomNumberInRange(-2.5f, 2.5f);
            zCoor[i] = TheCamera.GetPosition().z + TheCamera.m_cameraMatrix.GetForward().z * 6.0f +
                       CGeneral::GetRandomNumberInRange(-2.5f, 2.5f);
            rainAlpha[i] = CurrentRainParticleStrength * 0.6f;
        }

        if (i & 1)
        {
            x = xCoor[i] - 0.1f * Wind * WindDir.x;
            y = yCoor[i] - 0.1f * Wind * WindDir.y;
            z = zCoor[i] - 0.1f * Wind * WindDir.z;
        }
        else
        {
            x = xCoor[i] - 0.1f * Rain * Wind * WindDir.x;
            y = yCoor[i] - 0.1f * Rain * Wind * WindDir.y;
            z = zCoor[i] - 0.1f * Rain * Wind * WindDir.z;
        }

        ySize = CGeneral::GetRandomNumberInRange(0.1f, 0.5f);

        TempBufferRenderIndexList[TempBufferIndicesStored] = TempBufferVerticesStored;
        TempBufferRenderIndexList[TempBufferIndicesStored + 1] = TempBufferVerticesStored + 1;

        CVector ShiftRandom;
        float fDropRandom = 0.2f;
        ShiftRandom.x = CGeneral::GetRandomNumberInRange(-0.2f, 0.2f);
        ShiftRandom.y = CGeneral::GetRandomNumberInRange(-0.2f, 0.2f);
        ShiftRandom.z = CGeneral::GetRandomNumberInRange(-0.1f, 0.1f);

        RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStored], 210, 210, 230, rainAlpha[i]);
        RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStored], ShiftRandom.x + xCoor[i],
                           ShiftRandom.y + yCoor[i], ShiftRandom.z + zCoor[i]);
        RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 1], 210, 210, 230, rainAlpha[i] / 2);
        RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 1], x + ShiftRandom.x, y + ShiftRandom.y,
                           z + ySize + ShiftRandom.z);

        TempBufferVerticesStored += 2;
        TempBufferIndicesStored += 2;

        zCoor[i] -= CGeneral::GetRandomNumberInRange(0.01f, 0.1f);

        int32 alphaSub = CGeneral::GetRandomNumberInRange(2, 5);
        if (rainAlpha[i] > alphaSub)
            rainAlpha[i] -= alphaSub;
        else
            rainAlpha[i] = 0;

        // the lowest visuals setting draws every other streak
        if (MobileSettings::Get(MS_Visuals) == 0)
            i++;
    }

    if (TempBufferIndicesStored)
    {
        RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
        RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
        RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);
        RwRenderStateSet(rwRENDERSTATEFOGTYPE, (void *)rwFOGTYPELINEAR);
        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
        RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
        RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)NULL);

        if (RwIm3DTransform(TempVertexBuffer.m_3d, TempBufferVerticesStored, NULL, rwIM3D_VERTEXXYZ))
        {
            RwIm3DRenderIndexedPrimitive(rwPRIMTYPELINELIST, TempBufferRenderIndexList, TempBufferIndicesStored);
            RwIm3DEnd();
        }

        RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
        RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
        RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);
        RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
    }

    TempBufferIndicesStored = 0;
    TempBufferVerticesStored = 0;
}

void CWeather::AddHeatHaze()
{
}

bool CWeather::ForecastWeather(Int32 WeatherType, Int32 HoursAhead)
{
    for (Int32 C = 0; C <= HoursAhead; C++)
    {
        Int32 Index = (WeatherTypeInList + C) % WEATHER_LIST_LENGTH;
        Int8 *pWeatherList = FindWeatherTypesList();
        Int32 PredictedWeatherType = pWeatherList[Index];
        if (PredictedWeatherType == WeatherType)
            return true;
    }

    return false;
}

void CWeather::UpdateInTunnelness()
{
    float RequestedInTunnelness = 0.0f;

    if (CCullZones::CurrentFlags_Camera & ATTRZONE_INTUNNELNESS)
    {
        float DistFromTheLight;
        CVector LineStart = TheCamera.GetPosition();
        LineStart.z = 0.0f;
        CVector LineEnd = TheCamera.GetForward();
        LineEnd.z = 0.0f;
        LineEnd.Normalise();
        LineEnd *= 100.0f;
        LineEnd += LineStart;

        static CVector TunnelEnd1(85.0f, -1020.0f, 0.0f);
        static CVector TunnelEnd2(1683.0f, -1956.0f, 0.0f);

        DistFromTheLight = CMaths::Min(CCollision::DistToLine(&LineStart, &LineEnd, &TunnelEnd1), 100.0f);
        DistFromTheLight = CMaths::Min(DistFromTheLight, CCollision::DistToLine(&LineStart, &LineEnd, &TunnelEnd2));

        RequestedInTunnelness = CMaths::Min(DistFromTheLight / 100.0f, 1.0f);
    }

    float Diff = RequestedInTunnelness - InTunnelness;
    float MaxChange = CTimer::GetTimeStep() * 0.01f;

    if (CMaths::Abs(Diff) < MaxChange)
        InTunnelness = RequestedInTunnelness;
    else
        InTunnelness += (Diff < 0.0f) ? -MaxChange : MaxChange;
}
