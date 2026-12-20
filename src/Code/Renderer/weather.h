#pragma once

#include "../Core/dma.h"
#include "../Maths/Vector.h"
#include "../Audio/AEWeatherAudioEntity.h"

class CVector;

// The weather types (indices into timecyc.dat's columns)
enum
{
    WEATHER_EXTRASUNNY_LA,
    WEATHER_SUNNY_LA,
    WEATHER_EXTRASUNNY_SMOG_LA,
    WEATHER_SUNNY_SMOG_LA,
    WEATHER_CLOUDY_LA,
    WEATHER_SUNNY_SF,
    WEATHER_EXTRASUNNY_SF,
    WEATHER_CLOUDY_SF,
    WEATHER_RAINY_SF,
    WEATHER_FOGGY_SF,
    WEATHER_SUNNY_VEGAS,
    WEATHER_EXTRASUNNY_VEGAS,
    WEATHER_CLOUDY_VEGAS,
    WEATHER_EXTRASUNNY_COUNTRYSIDE,
    WEATHER_SUNNY_COUNTRYSIDE,
    WEATHER_CLOUDY_COUNTRYSIDE,
    WEATHER_RAINY_COUNTRYSIDE,
    WEATHER_EXTRASUNNY_DESERT,
    WEATHER_SUNNY_DESERT,
    WEATHER_SANDSTORM_DESERT,
    WEATHER_UNDERWATER,
    WEATHER_EXTRACOLOURS_1,
    WEATHER_EXTRACOLOURS_2,
    WEATHER_LAST,
};

enum
{
    WEATHERREGION_DEFAULT,
    WEATHERREGION_LA,
    WEATHERREGION_SF,
    WEATHERREGION_VEGAS,
    WEATHERREGION_DESERT,
};

class CWeather
{
public:
    static Int16 OldWeatherType;
    static Int16 NewWeatherType;
    static Int16 ForcedWeatherType;
    static Int16 WeatherRegion;
    static Int32 WeatherTypeInList;
    static float InterpolationValue;
    static float WetRoads;
    static float CloudCoverage;
    static float Foggyness;
    static float Foggyness_SF;
    static float ExtraSunnyness;
    static float UnderWaterness;
    static float InTunnelness;
    static float WaterDepth;
    static float Rain;
    static float Sandstorm;
    static float Wind;
    static CVector WindDir;
    static float WindClipped;
    static float Wavyness;
    static float Rainbow;
    static float SunGlare;
    static float HeatHaze;
    static float HeatHazeFXControl;
    static float WaterFog;
    static float WaterFogFXControl;
    static float HeadLightsSpectrum;
    static bool LightningBurst;
    static bool LightningFlash;
    static UInt32 LightningStart;
    static UInt32 LightningDuration;
    static UInt32 WhenToPlayLightningSound;
    static UInt32 LightningFlashLastChange;
    static Int32 LightningStartX;
    static Int32 LightningStartY;
    static Int32 CurrentRainParticleStrength;
    static float Earthquake;
    static Int16 Stored_OldWeatherType;
    static Int16 Stored_NewWeatherType;
    static float Stored_InterpolationValue;
    static float Stored_Rain;
    static bool Stored_StateStored;
    static Int32 StreamAfterRainTimer;
    static bool bScriptsForceRain;
    static float TrafficLightsBrightness;
private:
    static CVector TwisterPos[3];
    static Int32 TwisterIndex;
    static CAEWeatherAudioEntity m_WeatherAudioEntity;
public:
    static void Init();
    static void Update();
    static void UpdateWeatherRegion(CVector *pCoors);
    static void UpdateInTunnelness();
    static void ForceWeather(Int16 Type);
    static void ForceWeatherNow(Int16 Type);
    static void ReleaseWeather();
    static Int8 *FindWeatherTypesList();
    static void SetWeatherToAppropriateTypeNow();
    static void AddStreamAfterRain();
    static void AddSandStormParticles();
    static void AddRain();
    static void AddHeatHaze();
    static void RenderRainStreaks();
    static bool ForecastWeather(Int32 WeatherType, Int32 HoursAhead);
    // the body is from its inlined copies (CEventAttractor::AffectsPed)
    static bool IsRaining() { return Rain >= 0.2f; }
};

inline bool IsSunny(Int16 WeatherType)
{
    return WeatherType == WEATHER_SUNNY_LA || WeatherType == WEATHER_SUNNY_SMOG_LA || WeatherType == WEATHER_SUNNY_SF ||
           WeatherType == WEATHER_SUNNY_VEGAS || WeatherType == WEATHER_SUNNY_COUNTRYSIDE ||
           WeatherType == WEATHER_SUNNY_DESERT;
}

inline bool IsExtraSunny(Int16 WeatherType)
{
    return WeatherType == WEATHER_EXTRASUNNY_LA || WeatherType == WEATHER_EXTRASUNNY_SMOG_LA ||
           WeatherType == WEATHER_EXTRASUNNY_SF || WeatherType == WEATHER_EXTRASUNNY_VEGAS ||
           WeatherType == WEATHER_EXTRASUNNY_COUNTRYSIDE || WeatherType == WEATHER_EXTRASUNNY_DESERT;
}

inline bool IsCloudy(Int16 WeatherType)
{
    return WeatherType == WEATHER_CLOUDY_LA || WeatherType == WEATHER_CLOUDY_SF ||
           WeatherType == WEATHER_CLOUDY_VEGAS || WeatherType == WEATHER_CLOUDY_COUNTRYSIDE;
}

inline bool IsRainy(Int16 WeatherType)
{
    return WeatherType == WEATHER_RAINY_COUNTRYSIDE || WeatherType == WEATHER_RAINY_SF;
}

inline bool IsSandStorm(Int16 WeatherType)
{
    return WeatherType == WEATHER_SANDSTORM_DESERT;
}
