#include "restart.h"
#include "../Core/Stats.h"
#include "../Core/zones.h"

CVector CRestart::HospitalRestartPoints[MAX_RESTART_POINTS];
float CRestart::HospitalRestartHeadings[MAX_RESTART_POINTS];
Int32 CRestart::HospitalRestartWhenToUse[MAX_RESTART_POINTS];
CVector CRestart::PoliceRestartPoints[MAX_RESTART_POINTS];
float CRestart::PoliceRestartHeadings[MAX_RESTART_POINTS];
Int32 CRestart::PoliceRestartWhenToUse[MAX_RESTART_POINTS];
UInt16 CRestart::NumberOfHospitalRestarts;
UInt16 CRestart::NumberOfPoliceRestarts;
Bool8 CRestart::bOverrideRestart;
CVector CRestart::OverridePosition;
float CRestart::OverrideHeading;
Bool8 CRestart::bFadeInAfterNextDeath;
Bool8 CRestart::bFadeInAfterNextArrest;
CVector CRestart::ExtraHospitalRestartCoors;
float CRestart::ExtraHospitalRestartRadius;
float CRestart::ExtraHospitalRestartHeading;
CVector CRestart::ExtraPoliceStationRestartCoors;
float CRestart::ExtraPoliceStationRestartRadius;
float CRestart::ExtraPoliceStationRestartHeading;
bool CRestart::bOverrideRespawnBasePointForMission;
CVector CRestart::OverrideRespawnBasePointForMission;

void CRestart::Initialise()
{
    UInt16 loop;

    for (loop = 0; loop < MAX_RESTART_POINTS; loop++)
    {
        HospitalRestartPoints[loop] = CVector(0.0f, 0.0f, 0.0f);
        HospitalRestartHeadings[loop] = 0.0f;
    }

    for (loop = 0; loop < MAX_RESTART_POINTS; loop++)
    {
        PoliceRestartPoints[loop] = CVector(0.0f, 0.0f, 0.0f);
        PoliceRestartHeadings[loop] = 0.0f;
    }

    NumberOfHospitalRestarts = 0;
    NumberOfPoliceRestarts = 0;

    bOverrideRestart = false;
    OverridePosition = CVector(0.0f, 0.0f, 0.0f);
    OverrideHeading = 0.0f;

    bFadeInAfterNextDeath = true;
    bFadeInAfterNextArrest = true;

    ExtraHospitalRestartRadius = 0.0f;
    ExtraPoliceStationRestartRadius = 0.0f;

    bOverrideRespawnBasePointForMission = false;
}

void CRestart::AddHospitalRestartPoint(const CVector &NewPoint, const float NewHeading, Int32 WhenToUse)
{
    HospitalRestartPoints[NumberOfHospitalRestarts] = NewPoint;
    HospitalRestartHeadings[NumberOfHospitalRestarts] = NewHeading;
    HospitalRestartWhenToUse[NumberOfHospitalRestarts] = WhenToUse;
    NumberOfHospitalRestarts++;
}

void CRestart::AddPoliceRestartPoint(const CVector &NewPoint, const float NewHeading, Int32 WhenToUse)
{
    PoliceRestartPoints[NumberOfPoliceRestarts] = NewPoint;
    PoliceRestartHeadings[NumberOfPoliceRestarts] = NewHeading;
    PoliceRestartWhenToUse[NumberOfPoliceRestarts] = WhenToUse;
    NumberOfPoliceRestarts++;
}

void CRestart::FindClosestHospitalRestartPoint(CVector TestPoint, CVector *ClosestPoint, float *pHeading)
{
    float ClosestMag, DiffDist;
    Int16 ClosestIndex;
    UInt16 loop;
    CVector Diff;

    if (bOverrideRestart)
    {
        *ClosestPoint = OverridePosition;
        *pHeading = OverrideHeading;
        bOverrideRestart = false;
    }
    else
    {
        if (bOverrideRespawnBasePointForMission)
        {
            TestPoint = OverrideRespawnBasePointForMission;
            bOverrideRespawnBasePointForMission = false;
        }

        if (ExtraHospitalRestartRadius > 0.0f &&
            (TestPoint - ExtraHospitalRestartCoors).Magnitude2D() < ExtraHospitalRestartRadius)
        {
            *ClosestPoint = ExtraHospitalRestartCoors;
            *pHeading = ExtraHospitalRestartHeading;
            return;
        }

        eLevelName LevelForTestPoint = CTheZones::GetLevelFromPosition(&TestPoint);

        ClosestMag = 10000000.0f;
        ClosestIndex = -1;
        for (loop = 0; loop < NumberOfHospitalRestarts; loop++)
        {
            if (HospitalRestartWhenToUse[loop] <= CStats::GetStatValue(CITIES_PASSED))
            {
                DiffDist = (TestPoint - HospitalRestartPoints[loop]).Magnitude();

                if (LevelForTestPoint != LEVEL_GENERIC &&
                    LevelForTestPoint != CTheZones::GetLevelFromPosition(&HospitalRestartPoints[loop]))
                    DiffDist *= 6.0f;  // a point in another level counts as six times as far

                if (DiffDist < ClosestMag)
                {
                    ClosestMag = DiffDist;
                    ClosestIndex = loop;
                }
            }
        }

        if (ClosestIndex < 0)
            return;

        *ClosestPoint = HospitalRestartPoints[ClosestIndex];
        *pHeading = HospitalRestartHeadings[ClosestIndex];
    }
}

void CRestart::FindClosestPoliceRestartPoint(CVector TestPoint, CVector *ClosestPoint, float *pHeading)
{
    float ClosestMag, DiffDist;
    Int16 ClosestIndex;
    UInt16 loop;
    CVector Diff;

    if (bOverrideRestart)
    {
        *ClosestPoint = OverridePosition;
        *pHeading = OverrideHeading;
        bOverrideRestart = false;
    }
    else
    {
        if (bOverrideRespawnBasePointForMission)
        {
            TestPoint = OverrideRespawnBasePointForMission;
            bOverrideRespawnBasePointForMission = false;
        }

        if (ExtraPoliceStationRestartRadius > 0.0f &&
            (TestPoint - ExtraPoliceStationRestartCoors).Magnitude2D() < ExtraPoliceStationRestartRadius)
        {
            *ClosestPoint = ExtraPoliceStationRestartCoors;
            *pHeading = ExtraPoliceStationRestartHeading;
            return;
        }

        eLevelName LevelForTestPoint = CTheZones::GetLevelFromPosition(&TestPoint);

        ClosestMag = 99999.9f;
        ClosestIndex = -1;
        for (loop = 0; loop < NumberOfPoliceRestarts; loop++)
        {
            if (PoliceRestartWhenToUse[loop] <= CStats::GetStatValue(CITIES_PASSED))
            {
                DiffDist = (TestPoint - PoliceRestartPoints[loop]).Magnitude();

                if (LevelForTestPoint != LEVEL_GENERIC &&
                    LevelForTestPoint != CTheZones::GetLevelFromPosition(&PoliceRestartPoints[loop]))
                    DiffDist *= 6.0f;  // a point in another level counts as six times as far

                if (DiffDist < ClosestMag)
                {
                    ClosestMag = DiffDist;
                    ClosestIndex = loop;
                }
            }
        }

        if (ClosestIndex < 0)
            return;

        *ClosestPoint = PoliceRestartPoints[ClosestIndex];
        *pHeading = PoliceRestartHeadings[ClosestIndex];
    }
}

void CRestart::OverrideNextRestart(const CVector &OverridePoint, const float OverrideHdng)
{
    OverridePosition = OverridePoint;
    OverrideHeading = OverrideHdng;
    bOverrideRestart = true;
}

void CRestart::CancelOverrideRestart()
{
    bOverrideRestart = false;
}

void CRestart::SetRespawnPointForDurationOfMission(CVector Coors)
{
    bOverrideRespawnBasePointForMission = true;
    OverrideRespawnBasePointForMission = Coors;
}

void CRestart::ClearRespawnPointForDurationOfMission()
{
    bOverrideRespawnBasePointForMission = false;
}
