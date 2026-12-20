// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/Endianness.h"
#include "../Core/dma.h"
#include "../Maths/Maths.h"

typedef struct
{
    int32 nCarIndex;
    char szNumPlate[9];
} TSpecialPlate;

class CSpecialPlateHandler
{
public:
    // the DWARF's anonymous enum (cargen.h:42)
    enum
    {
        MAX_SPECIAL_PLATES = 15,
    };

    TSpecialPlate m_aSpecialPlates[MAX_SPECIAL_PLATES];
    int32 m_nSpecialPlates;
    void Init();
    void Add(int32 nCarIndex, char *szNumPlate);
    int32 Find(int32 nIndex, char *str);
    bool IsEmpty() { return m_nSpecialPlates == 0; }
    void Remove(int32 nIndex);
};

class CCarGenerator
{
    friend class CTheCarGenerators;

    Int16 VisibleModel;
    uint8 car_remap1;
    uint8 car_remap2;
    Int16 nX;
    Int16 nY;
    Int16 nZ;
    UInt8 rot;
    UInt8 ChanceOfCarAlarm;
    UInt8 ChanceOfCarLocked;
    UInt8 bWaitUntilFarFromPlayer : 1;
    UInt8 bHighPriority : 1;
    UInt8 bActive : 1;
    UInt8 bPlayerHasAlreadyOwnedCar : 1;
    UInt8 bIgnorePopulationLimit : 1;
    UInt16 MinDelay;
    UInt16 MaxDelay;
    UInt32 NextGen;
    Int16 LatestCarID;
    UInt16 GenerateCount;
    uint8 m_level;
    uint8 m_used;
    UInt32 CalcNextGen();
    Bool8 CheckForBlockage(int32 CarModel);
    Bool8 CheckIfWithinRangeOfAnyPlayers();

public:
    float GetRot() { return rot * ((2.0f * PI) / 256.0f); }
    void SetRot(float Radians)
    {
        while (Radians < 0.0f)
            Radians += 2.0f * PI;
        rot = (UInt8)(Radians * (256.0f / (2.0f * PI)));
    }
    float GetX() { return nX / 8.0f; }
    float GetY() { return nY / 8.0f; }
    float GetZ() { return nZ / 8.0f; }
    void SetX(float Crs) { nX = (Int16)(Crs * 8.0f); }
    void SetY(float Crs) { nY = (Int16)(Crs * 8.0f); }
    void SetZ(float Crs) { nZ = (Int16)(Crs * 8.0f); }
    void Setup(const float ix, const float iy, const float iz, const float new_rot, const int visible_model,
               const Int16 remap1_for_car, const Int16 remap2_for_car, const Bool8 high_priority,
               const UInt8 alarm_likelihood, const UInt8 locked_likelihood, const UInt16 imin_delay,
               const UInt16 imax_delay, const uint8 level, const Bool8 ignore_population_limit);
    void SwitchOff();
    void SwitchOn();
    void GenerateNumber(UInt16 number_of_cars_to_generate)
    {
        SwitchOn();
        GenerateCount = number_of_cars_to_generate;
    }
    void Process();
    void DoInternalProcessing();
    void SetPlayerHasAlreadyOwnedCar(bool bSet) { bPlayerHasAlreadyOwnedCar = bSet; }
};

class CTheCarGenerators
{
    friend class CCarGenerator;

    static CCarGenerator CarGeneratorArray[500];
    static Int32 NumOfCarGenerators;

public:
    static UInt8 ProcessCounter;
    static UInt8 GenerateEvenIfPlayerIsCloseCounter;
    static CSpecialPlateHandler m_SpecialPlateHandler;
    static void Init();
    static CCarGenerator *GetCarGenerator(UInt16 Index) { return &CarGeneratorArray[Index]; }
    static Int32 CreateCarGenerator(const float x, const float y, const float z, const float rot, const int VisMod,
                                    const Int16 car_rmap1, const Int16 car_rmap2, const Bool8 high_priority,
                                    const UInt8 chance_of_alarm, const UInt8 chance_of_locked, const UInt16 imin_delay,
                                    const UInt16 imax_delay, const uint8 level, const Bool8 ignore_population_limit);
    static void RemoveCarGenerators(uint8 level);
    static void Process();
    static bool Save();
    static bool Load();
    static void AddSpecialPlate(int32 carID, char *strPlate) { m_SpecialPlateHandler.Add(carID, strPlate); }
};
