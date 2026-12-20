// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/Endianness.h"
#include "../Maths/Vector.h"

#include <string.h>

class CVehicleAnimGroup
{
public:
    // m_criticalBlendTimes' indices (the DWARF's anonymous enum, VehicleAnimGroupData.h:22)
    enum
    {
        GET_IN,
        JUMP_OUT,
        GET_OUT,
        JACKED_OUT,
        FALL_OUT,
        MAX_INOUT,
    };

    // the door times' indices (anonymous in the DWARF, VehicleAnimGroupData.h:32)
    enum
    {
        DOOR_TIME_OPEN_OUTSIDE,
        DOOR_TIME_CLOSE_INSIDE,
        DOOR_TIME_OPEN_INSIDE,
        DOOR_TIME_CLOSE_OUTSIDE,
        MAX_DOOR_TIMES,
    };

    // the door offsets' indices (anonymous in the DWARF, VehicleAnimGroupData.h:41)
    enum
    {
        ANIM_OFFSET_GET_IN_FRONT_DOOR,
        ANIM_OFFSET_GET_IN_REAR_DOOR,
        ANIM_OFFSET_GET_IN_WINDOW,
        ANIM_OFFSET_GET_OUT_FRONT_DOOR,
        ANIM_OFFSET_GET_OUT_REAR_DOOR,
        ANIM_OFFSET_JACKED_LHS,
        ANIM_OFFSET_JACKED_RHS,
        MAX_ANIM_OFFSETS,
    };

private:
    int8 m_firstGroup;
    int8 m_secondGroup;
    int m_flags;
    int m_specialFlags;
    float m_criticalBlendTimes[MAX_INOUT];
    float m_processDoorStartTimes[MAX_DOOR_TIMES];
    float m_processDoorStopTimes[MAX_DOOR_TIMES];
    CVector m_offsets[MAX_ANIM_OFFSETS];

public:
    CVehicleAnimGroup()
        : m_firstGroup(0),
          m_secondGroup(0)
    {
        // The original zeroes 30 words from m_flags, which leaves the last two door offsets alone
        memset(&m_flags, 0, 30 * sizeof(int));
    }
    ~CVehicleAnimGroup() {}
    CVehicleAnimGroup &operator=(const CVehicleAnimGroup &src)
    {
        From(src);
        return *this;
    }
    void From(const CVehicleAnimGroup &src)
    {
        int i;
        m_firstGroup = src.m_firstGroup;
        m_secondGroup = src.m_secondGroup;
        m_flags = src.m_flags;
        m_specialFlags = src.m_specialFlags;
        for (i = 0; i < MAX_INOUT; i++)
            m_criticalBlendTimes[i] = src.m_criticalBlendTimes[i];
        // one loop for both door-time arrays: the original's copies are on consecutive lines (98, 99), and arm64's
        // LoadHandlingData interleaves their stores
        for (i = 0; i < MAX_DOOR_TIMES; i++)
        {
            m_processDoorStartTimes[i] = src.m_processDoorStartTimes[i];
            m_processDoorStopTimes[i] = src.m_processDoorStopTimes[i];
        }
    }
    int GetGroup(const int index);
    void Set(const int8 firstGroup, const int8 secondGroup, const int flags, const int specialFlags,
             const float *pCriticalBlendTimes, const float *pProcessDoorStartTimes, const float *pProcessDoorStopTimes)
    {
        int i;
        m_firstGroup = firstGroup;
        m_secondGroup = secondGroup;
        m_flags = flags;
        m_specialFlags = specialFlags;
        for (i = 0; i < MAX_INOUT; i++)
            m_criticalBlendTimes[i] = pCriticalBlendTimes[i];
        for (i = 0; i < MAX_DOOR_TIMES; i++)
            m_processDoorStartTimes[i] = pProcessDoorStartTimes[i];
        for (i = 0; i < MAX_DOOR_TIMES; i++)
            m_processDoorStopTimes[i] = pProcessDoorStopTimes[i];
    }
    float ComputeCriticalBlendTime(const int index);
    CVector ComputeAnimDoorOffsets(const int offsetType);
    void ComputeProcessDoorTimes(const int iProcessType, float &fStart, float &fStop)
    {
        fStart = m_processDoorStartTimes[iProcessType];
        fStop = m_processDoorStopTimes[iProcessType];
    }
    // the flags these test are from their inlined copies (TaskCarAccessories.cpp); the polarity is unconfirmed
    bool DoCloseDoorAfterGettingOut() const { return (m_specialFlags & 0x1) == 0; }
    bool DoCloseDoorAfterGettingIn() const { return (m_specialFlags & 0x2) == 0; }
    bool DoOpenDoorBeforeGettingIn() const { return (m_specialFlags & 0x40) == 0; }
    bool RunSpecialLockedDoor() const { return (m_specialFlags & 0x20) != 0; }
    // from ProcessDrivingAnims's inlined copy (CVehicle)
    bool UseKartDriveAnims() const { return (m_specialFlags & 0x4) != 0; }
    // the body is from its inlined copy (CTaskSimpleCarDrive::ProcessArmBopping)
    bool UseTruckDriveAnims() const { return (m_specialFlags & 0x8) != 0; }
};

class CVehicleAnimGroupData
{
public:
    static CVehicleAnimGroup m_vehicleAnimGroups[30];
    static void Set(const int groupIndex, const CVehicleAnimGroup &a) { m_vehicleAnimGroups[groupIndex] = a; }
    static int GetAnimGroup(const int groupIndex, const int animIndex)
    {
        return m_vehicleAnimGroups[groupIndex].GetGroup(animIndex);
    }
    static float ComputeCriticalBlendTime(const int groupIndex, const int animIndex)
    {
        const int animGroup = GetAnimGroup(groupIndex, animIndex);
        return m_vehicleAnimGroups[groupIndex].ComputeCriticalBlendTime(animIndex);
    }
    static CVector ComputeAnimDoorOffsets(const int groupIndex, const int offsetType)
    {
        return m_vehicleAnimGroups[groupIndex].ComputeAnimDoorOffsets(offsetType);
    }
    static void ComputeProcessDoorTimes(const int groupIndex, const int iProcessType, float &fStart, float &fStop)
    {
        m_vehicleAnimGroups[groupIndex].ComputeProcessDoorTimes(iProcessType, fStart, fStop);
    }
    static bool DoCloseDoorAfterGettingOut(const int groupIndex)
    {
        return m_vehicleAnimGroups[groupIndex].DoCloseDoorAfterGettingOut();
    }
    static bool DoCloseDoorAfterGettingIn(const int groupIndex)
    {
        return m_vehicleAnimGroups[groupIndex].DoCloseDoorAfterGettingIn();
    }
    static bool DoOpenDoorBeforeGettingIn(const int groupIndex)
    {
        return m_vehicleAnimGroups[groupIndex].DoOpenDoorBeforeGettingIn();
    }
    static bool RunSpecialLockedDoor(const int groupIndex)
    {
        return m_vehicleAnimGroups[groupIndex].RunSpecialLockedDoor();
    }
    static bool UseKartDriveAnims(const int groupIndex) { return m_vehicleAnimGroups[groupIndex].UseKartDriveAnims(); }
    static bool UseTruckDriveAnims(const int groupIndex)
    {
        return m_vehicleAnimGroups[groupIndex].UseTruckDriveAnims();
    }
};
