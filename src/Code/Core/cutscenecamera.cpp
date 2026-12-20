#include "Camera.h"
#include "FileLoader.h"
#include "Timer.h"
#include "../Maths/Maths.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// The floats per point of a spline (the DWARF's constants, cutscenecamera.cpp:14-15). A vector path's point is its time,
// its position and the Bezier control points before and after it; a float path's point is its time, its value and the
// control values before and after it. Each path starts with its number of points.
const int NO_OF_ELEMENTS_IN_VECTOR_PATH = 10;
const int NO_OF_ELEMENTS_IN_FLOAT_PATH = 4;

// m_arrPathArray's splines, the DWARF's anonymous enum (cutscenecamera.cpp:17): the field of view, the roll (up),
// the camera's position and the point it looks at
enum
{
    SPLINE_FOV,
    SPLINE_UP,
    SPLINE_SOURCE,
    SPLINE_FRONT,
};

extern "C" float MAX_CUTJUMP_TIME = 32.0f;

void CCamera::LoadPathSplines(u_native fid)
{
    bool isLoading = true;
    int32 filePosn = 0;
    int32 fileSize = 0;
    int32 PathPosn = 0;
    char FloatHolder[15];
    char ExponentialHolder[15];
    float ExponentialAsFloat = 0.0f;
    int ExponentialPosition = 0;  // unused
    int FloatPosition = 0;  // unused
    int SplineType = 0;  // unused

    DeleteCutSceneCamDataMemory();

    int32 loading = -1;
    bool finished = true;
    int32 num = 0;
    int32 numTokens;
    float *pData = NULL;
    char *pLine;
    char *pToken;

    while ((pLine = CFileLoader::LoadLine(fid)) != NULL)
    {
        if (*pLine == '#' || *pLine == '\0')
            continue;

        if (num == 0)
        {
            if (finished)
            {
                loading++;
                if (loading > 3)
                    break;

                sscanf(pLine, "%d", &num);
                // Two allocations: SimplifyCFG sinks the two new[] calls and their stores into one (the store has
                // line 0, the call the else's line 70), and the sunk store is what makes the original reload
                // m_arr_PathData below; numTokens has no location in the DWARF
                if (loading == 0 || loading == 1)
                    m_arrPathArray[loading].m_arr_PathData = new float[NO_OF_ELEMENTS_IN_FLOAT_PATH * num + 1];
                else
                    m_arrPathArray[loading].m_arr_PathData = new float[NO_OF_ELEMENTS_IN_VECTOR_PATH * num + 1];

                m_arrPathArray[loading].m_arr_PathData[0] = num;
                pData = &m_arrPathArray[loading].m_arr_PathData[1];
                finished = false;
            }
            else
            {
                finished = *pLine == ';';
            }
        }
        else
        {
            num--;

            pToken = strtok(pLine, ", \t");
            while (pToken)
            {
                *pData = atof(pToken);
                pData++;
                pToken = strtok(NULL, ", \t");
            }
        }
    }
}

void FindSplinePathPositionVector(CVector *pResult, float *pPath, float Timer, UInt32 &ArrayMarker)
{
    float TimerFraction = 0.0f;
    float PsuedoTime;
    UInt32 PointsInPath = pPath[0];
    CVector VectorDiff;

    float TimeBetClosestPoints = (pPath[ArrayMarker] - pPath[ArrayMarker - NO_OF_ELEMENTS_IN_VECTOR_PATH]) * 1000.0f;
    float TotalFinishTime = pPath[PointsInPath * NO_OF_ELEMENTS_IN_VECTOR_PATH - 9] * 1000.0f;

    if (Timer < TotalFinishTime)
    {
        bool NotAtEnd = true;
        if ((ArrayMarker - 1) / NO_OF_ELEMENTS_IN_VECTOR_PATH > PointsInPath)
        {
            NotAtEnd = false;
            ArrayMarker = PointsInPath * NO_OF_ELEMENTS_IN_VECTOR_PATH - 9;
        }

        if (NotAtEnd)
        {
            if (TimeBetClosestPoints <= MAX_CUTJUMP_TIME)
            {
                ArrayMarker += NO_OF_ELEMENTS_IN_VECTOR_PATH;
                if ((ArrayMarker - 1) / NO_OF_ELEMENTS_IN_VECTOR_PATH > PointsInPath)
                    ArrayMarker = PointsInPath * NO_OF_ELEMENTS_IN_VECTOR_PATH - 9;
            }
        }
    }

    PsuedoTime = pPath[ArrayMarker - NO_OF_ELEMENTS_IN_VECTOR_PATH] * 1000.0f;
    TimerFraction = (Timer - PsuedoTime) / TimeBetClosestPoints;
    if (TimerFraction > 1.0f)
        TimerFraction = 1.0f;
    else if (TimerFraction < 0.0f)
        TimerFraction = 0.0f;

    if (Timer > TotalFinishTime)
        TimerFraction = 1.0f;

    CVector VPrev;
    VPrev.x = pPath[ArrayMarker - 9];
    VPrev.y = pPath[ArrayMarker - 8];
    VPrev.z = pPath[ArrayMarker - 7];

    CVector VCurr;
    VCurr.x = pPath[ArrayMarker + 1];
    VCurr.y = pPath[ArrayMarker + 2];
    VCurr.z = pPath[ArrayMarker + 3];

    CVector VP2;
    VP2.x = pPath[ArrayMarker - 3];
    VP2.y = pPath[ArrayMarker - 2];
    VP2.z = pPath[ArrayMarker - 1];

    CVector VP3;
    VP3.x = pPath[ArrayMarker + 4];
    VP3.y = pPath[ArrayMarker + 5];
    VP3.z = pPath[ArrayMarker + 6];

    bool UseConstantVelocity = VP2.x == VPrev.x && VP2.y == VPrev.y && VP2.z == VPrev.z;

    float t = TimerFraction;

    if (UseConstantVelocity == false)
    {
        float t2 = t * t;
        float t3 = t * t2;
        float OMT = 1.0f - t;
        float OMT2 = OMT * OMT;
        float OMT3 = OMT * OMT2;

        pResult->x = OMT3 * VPrev.x + 3.0f * t * OMT2 * VP2.x + 3.0f * t2 * VP3.x * OMT + t3 * VCurr.x;
        pResult->y = OMT3 * VPrev.y + 3.0f * t * OMT2 * VP2.y + 3.0f * t2 * VP3.y * OMT + t3 * VCurr.y;
        pResult->z = OMT3 * VPrev.z + 3.0f * t * OMT2 * VP2.z + 3.0f * t2 * VP3.z * OMT + t3 * VCurr.z;
    }
    else
    {
        pResult->x = VPrev.x + t * (VCurr.x - VPrev.x);
        pResult->y = VPrev.y + t * (VCurr.y - VPrev.y);
        pResult->z = VPrev.z + t * (VCurr.z - VPrev.z);
    }

    *pResult += TheCamera.m_vecCutSceneOffset;
}

void FindSplinePathPositionFloat(float *pResult, float *pPath, float Timer, UInt32 &ArrayMarker)
{
    float TimerFraction = 0.0f;
    float PsuedoTime;
    UInt32 PointsInPath = pPath[0];
    CVector VectorDiff;

    float TimeBetClosestPoints = (pPath[ArrayMarker] - pPath[ArrayMarker - NO_OF_ELEMENTS_IN_FLOAT_PATH]) * 1000.0f;
    float TotalFinishTime = pPath[PointsInPath * NO_OF_ELEMENTS_IN_FLOAT_PATH - 3] * 1000.0f;

    if (Timer < TotalFinishTime)
    {
        bool NotAtEnd = true;
        if ((ArrayMarker - 1) / NO_OF_ELEMENTS_IN_FLOAT_PATH > PointsInPath)
        {
            NotAtEnd = false;
            ArrayMarker = PointsInPath * NO_OF_ELEMENTS_IN_FLOAT_PATH - 3;
        }

        if (NotAtEnd)
        {
            if (TimeBetClosestPoints <= MAX_CUTJUMP_TIME)
            {
                ArrayMarker += NO_OF_ELEMENTS_IN_FLOAT_PATH;
                if ((ArrayMarker - 1) / NO_OF_ELEMENTS_IN_FLOAT_PATH > PointsInPath)
                    ArrayMarker = PointsInPath * NO_OF_ELEMENTS_IN_FLOAT_PATH - 3;
            }
        }
    }

    TimeBetClosestPoints = (pPath[ArrayMarker] - pPath[ArrayMarker - NO_OF_ELEMENTS_IN_FLOAT_PATH]) * 1000.0f;
    PsuedoTime = pPath[ArrayMarker - NO_OF_ELEMENTS_IN_FLOAT_PATH] * 1000.0f;
    TimerFraction = (Timer - PsuedoTime) / TimeBetClosestPoints;
    TimerFraction = MIN(TimerFraction, 1.0f);
    TimerFraction = MAX(TimerFraction, 0.0f);

    if (Timer > TotalFinishTime)
        TimerFraction = 1.0f;

    int NoOfPoints;
    float OneMinusT = 1.0f - TimerFraction;
    float OneMinusTSquared = OneMinusT * OneMinusT;
    float OneMinusTCubed = OneMinusT * OneMinusTSquared;
    float SingleP2 = pPath[ArrayMarker - 1];
    float SingleP3 = pPath[ArrayMarker + 2];

    bool UseConstantVelocity = false;
    if (SingleP2 == pPath[ArrayMarker - 3])
        UseConstantVelocity = true;

    if (UseConstantVelocity == false)
    {
        *pResult = OneMinusTCubed * pPath[ArrayMarker - 3] + 3.0f * TimerFraction * OneMinusTSquared * SingleP2 +
                   3.0f * TimerFraction * TimerFraction * SingleP3 * OneMinusT +
                   TimerFraction * TimerFraction * TimerFraction * (pPath[ArrayMarker + 1]);
    }
    else
    {
        *pResult = pPath[ArrayMarker - 3] + TimerFraction * (pPath[ArrayMarker + 1] - pPath[ArrayMarker - 3]);
    }
}

void CCam::Process_FlyBy(const CVector &ThisCamsTarget, float TargetOrientation, float SpeedVar, float SpeedVarDesired)
{
    CVector TempRight, TempUp;
    float RollValue = 0.0f;
    float Timer;
    int NoOfPoints;
    static UInt32 ArrayMarkerSource = 0;
    static UInt32 ArrayMarkerFront = 0;
    static UInt32 ArrayMarkerUp = 0;
    static UInt32 ArrayMarkerFOV = 0;
    static float PsuedoFOV;
    static float FirstFOVValue;

    if (!TheCamera.m_bcutsceneFinished)
    {
        Up = CVector(0.0f, 0.0f, 1.0f);

        if (!TheCamera.m_bStartingSpline)
        {
            m_fTimeElapsedFloat = 0.0f;
            NoOfPoints = TheCamera.m_arrPathArray[SPLINE_SOURCE].m_arr_PathData[0];
            // the last point's time. An unsigned index (arm64's uxtw): the original's operand after the * is about 29
            // characters long (the line table's columns), as NO_OF_ELEMENTS_IN_VECTOR_PATH is, but that constant is a
            // signed int in the DWARF, which gives a signed index (unconfirmed)
            m_uiFinishTime = TheCamera.m_arrPathArray[SPLINE_SOURCE].m_arr_PathData[NoOfPoints * 10u - 9] * 1000.0f;
            TheCamera.m_bStartingSpline = true;
            // each marker starts at the second point's time: the segment from the first point to the second
            ArrayMarkerSource = 11;
            ArrayMarkerFront = 11;
            ArrayMarkerUp = 5;
            ArrayMarkerFOV = 5;
            FirstFOVValue = TheCamera.m_arrPathArray[SPLINE_FOV].m_arr_PathData[2];
            PsuedoFOV = FirstFOVValue;
        }
        else
        {
            m_fTimeElapsedFloat += CTimer::GetTimeStepInSecondsNonClipped() * 1000.0f;
        }
        Timer = (UInt32)m_fTimeElapsedFloat;

        if (Timer < m_uiFinishTime)
        {
            TheCamera.m_fPositionAlongSpline = Timer / m_uiFinishTime;

            while ((TheCamera.m_arrPathArray[SPLINE_SOURCE].m_arr_PathData[ArrayMarkerSource] -
                    TheCamera.m_arrPathArray[SPLINE_SOURCE].m_arr_PathData[1]) *
                       1000.0f <=
                   Timer)
            {
                ArrayMarkerSource += NO_OF_ELEMENTS_IN_VECTOR_PATH;
            }
            FindSplinePathPositionVector(&Source, TheCamera.m_arrPathArray[SPLINE_SOURCE].m_arr_PathData, Timer,
                                         ArrayMarkerSource);

            while ((TheCamera.m_arrPathArray[SPLINE_FRONT].m_arr_PathData[ArrayMarkerFront] -
                    TheCamera.m_arrPathArray[SPLINE_FRONT].m_arr_PathData[1]) *
                       1000.0f <=
                   Timer)
            {
                ArrayMarkerFront += NO_OF_ELEMENTS_IN_VECTOR_PATH;
            }
            FindSplinePathPositionVector(&Front, TheCamera.m_arrPathArray[SPLINE_FRONT].m_arr_PathData, Timer,
                                         ArrayMarkerFront);

            while ((TheCamera.m_arrPathArray[SPLINE_UP].m_arr_PathData[ArrayMarkerUp] -
                    TheCamera.m_arrPathArray[SPLINE_UP].m_arr_PathData[1]) *
                       1000.0f <=
                   Timer)
            {
                ArrayMarkerUp += NO_OF_ELEMENTS_IN_FLOAT_PATH;
            }
            FindSplinePathPositionFloat(&RollValue, TheCamera.m_arrPathArray[SPLINE_UP].m_arr_PathData, Timer,
                                        ArrayMarkerUp);
            RollValue = RollValue * PI / 180.0f;
            RollValue = RollValue + HALFPI;
            Up.x = CMaths::Cos(RollValue);
            Up.z = CMaths::Sin(RollValue);

            while ((TheCamera.m_arrPathArray[SPLINE_FOV].m_arr_PathData[ArrayMarkerFOV] -
                    TheCamera.m_arrPathArray[SPLINE_FOV].m_arr_PathData[1]) *
                       1000.0f <=
                   Timer)
            {
                ArrayMarkerFOV += NO_OF_ELEMENTS_IN_FLOAT_PATH;
            }
            FindSplinePathPositionFloat(&PsuedoFOV, TheCamera.m_arrPathArray[SPLINE_FOV].m_arr_PathData, Timer,
                                        ArrayMarkerFOV);

            m_cvecTargetCoorsForFudgeInter = Front;
            Front = Front - Source;
            Front.Normalise();
            TempRight = CrossProduct(Up, Front);
            Up = CrossProduct(Front, TempRight);
            Up.Normalise();
        }
        else if (Timer >= m_uiFinishTime)
        {
            ArrayMarkerSource =
                (int)TheCamera.m_arrPathArray[SPLINE_SOURCE].m_arr_PathData[0] * NO_OF_ELEMENTS_IN_VECTOR_PATH - 9;
            ArrayMarkerFront =
                (int)TheCamera.m_arrPathArray[SPLINE_FRONT].m_arr_PathData[0] * NO_OF_ELEMENTS_IN_VECTOR_PATH - 9;
            ArrayMarkerUp =
                (int)TheCamera.m_arrPathArray[SPLINE_UP].m_arr_PathData[0] * NO_OF_ELEMENTS_IN_FLOAT_PATH - 3;
            ArrayMarkerFOV =
                (int)TheCamera.m_arrPathArray[SPLINE_FOV].m_arr_PathData[0] * NO_OF_ELEMENTS_IN_FLOAT_PATH - 3;

            FindSplinePathPositionVector(&Source, TheCamera.m_arrPathArray[SPLINE_SOURCE].m_arr_PathData, Timer,
                                         ArrayMarkerSource);
            FindSplinePathPositionVector(&Front, TheCamera.m_arrPathArray[SPLINE_FRONT].m_arr_PathData, Timer,
                                         ArrayMarkerFront);
            FindSplinePathPositionFloat(&RollValue, TheCamera.m_arrPathArray[SPLINE_UP].m_arr_PathData, Timer,
                                        ArrayMarkerUp);
            RollValue = RollValue * PI / 180.0f;
            RollValue = RollValue + HALFPI;
            Up.x = CMaths::Cos(RollValue);
            Up.z = CMaths::Sin(RollValue);
            FindSplinePathPositionFloat(&PsuedoFOV, TheCamera.m_arrPathArray[SPLINE_FOV].m_arr_PathData, Timer,
                                        ArrayMarkerFOV);

            TheCamera.m_fPositionAlongSpline = 1.0f;
            ArrayMarkerSource = 0;
            ArrayMarkerFront = 0;
            ArrayMarkerUp = 0;
            ArrayMarkerFOV = 0;

            m_cvecTargetCoorsForFudgeInter = Front;
            Front = Front - Source;
            Front.Normalise();
            TempRight = CrossProduct(Up, Front);
            Up = CrossProduct(Front, TempRight);
            Up.Normalise();
        }

        FOV = PsuedoFOV;
    }
}

void CCamera::DeleteCutSceneCamDataMemory()
{
    int SplineType;
    for (SplineType = 0; SplineType < 4; SplineType++)
    {
        if (m_arrPathArray[SplineType].m_arr_PathData)
        {
            delete[] m_arrPathArray[SplineType].m_arr_PathData;
            m_arrPathArray[SplineType].m_arr_PathData = NULL;
        }
    }
}
