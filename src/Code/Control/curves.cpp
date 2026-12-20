#include "curves.h"
#include "../Collision/Collision.h"
#include "../Maths/Maths.h"
#include "../Maths/Vector.h"

// names ours, not the original's (unconfirmed)
#define CURVE_MAX_SPEED_VARIATION 0.3333333f  // CalcSpeedVariationInBend's result for a turn of 90 degrees or more
#define CURVE_GENTLE_BEND_DOT \
    0.7f  // above this dot product of the two directions a bend's variation comes from its side distance
#define CURVE_MAX_BEND_SEGMENT 5.0f  // the longest each half of a bend gets

void CCurves::TestCurves()
{
}

float CCurves::DistForLineToCrossOtherLine(float LineBaseX, float LineBaseY, float LineDirX, float LineDirY,
                                           float OtherLineBaseX, float OtherLineBaseY, float OtherLineDirX,
                                           float OtherLineDirY)
{
    float Dir;
    float Dist;
    float DistOfCrossing;

    Dist = (LineBaseX - OtherLineBaseX) * OtherLineDirY - (LineBaseY - OtherLineBaseY) * OtherLineDirX;
    Dir = LineDirX * OtherLineDirY - LineDirY * OtherLineDirX;

    if (Dir == 0.0f)
        return -1.0f;
    DistOfCrossing = -Dist / Dir;

    return DistOfCrossing;
}

float CCurves::CalcSpeedVariationInBend(const CVector &startCoors, const CVector &endCoors, float StartDirX,
                                        float StartDirY, float EndDirX, float EndDirY)
{
    float ReturnVal;

    float DotProduct = StartDirX * EndDirX + StartDirY * EndDirY;

    if (DotProduct <= 0.0f)
        ReturnVal = CURVE_MAX_SPEED_VARIATION;
    else if (DotProduct > CURVE_GENTLE_BEND_DOT)
    {
        float SideDist =
            CCollision::DistToMathematicalLine2D(endCoors.x, endCoors.y, EndDirX, EndDirY, startCoors.x, startCoors.y);
        float LengthDist = (startCoors - endCoors).Magnitude2D();
        float Fraction = SideDist / LengthDist;
        ReturnVal = Fraction * CURVE_MAX_SPEED_VARIATION;
    }
    else
    {
        ReturnVal = (1.0f - DotProduct / CURVE_GENTLE_BEND_DOT) * CURVE_MAX_SPEED_VARIATION;
    }

    return ReturnVal;
}

float CCurves::CalcSpeedScaleFactor(const CVector &startCoors, const CVector &endCoors, float StartDirX,
                                    float StartDirY, float EndDirX, float EndDirY)
{
    float SpeedVariation = CalcSpeedVariationInBend(startCoors, endCoors, StartDirX, StartDirY, EndDirX, EndDirY);
    float DistToPoint1 = DistForLineToCrossOtherLine(startCoors.x, startCoors.y, StartDirX, StartDirY, endCoors.x,
                                                     endCoors.y, EndDirX, EndDirY);
    float DistToPoint2 = DistForLineToCrossOtherLine(endCoors.x, endCoors.y, -EndDirX, -EndDirY, startCoors.x,
                                                     startCoors.y, StartDirX, StartDirY);
    // One line in the DWARF (its order there isn't): StraightDist1 and StraightDist2 first give mem2reg's phi order.
    float StraightDist1 = 0.0f, StraightDist2 = 0.0f, BendDist, BendDist_Time, BendDistOneSegment, TotalDist_Time;

    if (DistToPoint1 > 0.0f && DistToPoint2 > 0.0f)
    {
        BendDistOneSegment = CMaths::Min(DistToPoint1, DistToPoint2);
        BendDistOneSegment = CMaths::Min(CURVE_MAX_BEND_SEGMENT, BendDistOneSegment);
        StraightDist1 = DistToPoint1 - BendDistOneSegment;
        StraightDist2 = DistToPoint2 - BendDistOneSegment;
        BendDist = BendDistOneSegment * 2.0f;
        BendDist_Time = BendDist;
    }
    else
    {
        BendDist = (startCoors - endCoors).Magnitude2D();
        BendDist_Time = BendDist / (1.0f - SpeedVariation);
    }

    TotalDist_Time = StraightDist1 + StraightDist2 + BendDist_Time;
    return TotalDist_Time;
}

void CCurves::CalcCurvePoint(const CVector &startCoors, const CVector &endCoors, const CVector &startDir,
                             const CVector &endDir, float Time, Int32 TraverselTimeInMillis, CVector &resultCoor,
                             CVector &resultSpeed)
{
    Time = MAX(Time, 0.0f);
    Time = MIN(Time, 1.0f);

    // One line in the DWARF, as in CalcSpeedScaleFactor. Time itself is clamped (the line table's columns) and the
    // speed below uses it: OurTime is declared but unused.
    float StraightDist1 = 0.0f, StraightDist2 = 0.0f, BendDist, BendDist_Time, CurrentDist_Time, Interpol,
          TotalDist_Time, OurTime;
    float BendDistOneSegment;
    CVector CoorsOnLine1, CoorsOnLine2;

    float SpeedVariation = CalcSpeedVariationInBend(startCoors, endCoors, startDir.x, startDir.y, endDir.x, endDir.y);

    float DistToPoint1 = DistForLineToCrossOtherLine(startCoors.x, startCoors.y, startDir.x, startDir.y, endCoors.x,
                                                     endCoors.y, endDir.x, endDir.y);

    float DistToPoint2 = DistForLineToCrossOtherLine(endCoors.x, endCoors.y, -endDir.x, -endDir.y, startCoors.x,
                                                     startCoors.y, startDir.x, startDir.y);

    if (DistToPoint1 > 0.0f && DistToPoint2 > 0.0f)
    {
        BendDistOneSegment = CMaths::Min(DistToPoint1, DistToPoint2);
        BendDistOneSegment = CMaths::Min(CURVE_MAX_BEND_SEGMENT, BendDistOneSegment);
        StraightDist1 = DistToPoint1 - BendDistOneSegment;
        StraightDist2 = DistToPoint2 - BendDistOneSegment;

        BendDist = BendDistOneSegment * 2.0f;

        TotalDist_Time = StraightDist1 + BendDist + StraightDist2;

        CurrentDist_Time = Time * TotalDist_Time;

        if (CurrentDist_Time < StraightDist1)
        {
            resultCoor = startDir * CurrentDist_Time + startCoors;
        }
        else if (CurrentDist_Time < StraightDist1 + BendDist)
        {
            float BendInter = (CurrentDist_Time - StraightDist1) / BendDist;

            CVector BendStartCoors = startDir * StraightDist1 + startCoors;
            CVector BendEndCoors = endCoors - endDir * StraightDist2;

            resultCoor = (BendStartCoors + startDir * BendInter * BendDistOneSegment) * (1.0f - BendInter) +
                         (BendEndCoors - endDir * (1.0f - BendInter) * BendDistOneSegment) * BendInter;
        }
        else
        {
            resultCoor = endDir * (CurrentDist_Time - TotalDist_Time) + endCoors;
        }
    }
    else
    {
        BendDist = (startCoors - endCoors).Magnitude2D();
        BendDist_Time = BendDist / (1.0f - SpeedVariation);

        CurrentDist_Time = CalcCorrectedDist(Time * BendDist_Time, BendDist_Time, SpeedVariation, &Interpol);

        CoorsOnLine1 = startDir * CurrentDist_Time + startCoors;
        CoorsOnLine2 = endDir * (CurrentDist_Time - BendDist) + endCoors;

        resultCoor = CoorsOnLine1 * (1.0f - Interpol) + CoorsOnLine2 * Interpol;
    }

    resultSpeed.x = (startDir.x * (1.0f - Time) + endDir.x * Time) * (BendDist + StraightDist1 + StraightDist2) /
                    (TraverselTimeInMillis * 0.001f);
    resultSpeed.y = (startDir.y * (1.0f - Time) + endDir.y * Time) * (BendDist + StraightDist1 + StraightDist2) /
                    (TraverselTimeInMillis * 0.001f);
    resultSpeed.z = 0.0f;
}

float CCurves::CalcCorrectedDist(float Current, float Total, float SpeedVariation, float *pInterPol)
{
    float AverageSpeed;
    float CorrectedDist;

    AverageSpeed = (1.0f - 2.0f * SpeedVariation + 1.0f) / 2.0f;

    if (Total < 0.00001f)
    {
        *pInterPol = 0.5f;
        CorrectedDist = 0.0f;
    }
    else
    {
        CorrectedDist = AverageSpeed * Current;
        CorrectedDist += Total / TWOPI * SpeedVariation * CMaths::Sin(Current * TWOPI / Total);
        *pInterPol = 0.5f - 0.5f * CMaths::Cos(Current / Total * PI);
    }

    return CorrectedDist;
}
