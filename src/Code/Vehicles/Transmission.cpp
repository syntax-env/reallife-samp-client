#include "Transmission.h"
#include "handlingMgr.h"
#include "../Core/Timer.h"
#include "../Maths/Maths.h"

#include <string.h>

// A clamp as a macro (its name isn't known): MAX(MIN(x, hi), lo) written out, upper bound inside, evaluating `x` up to
// three times. In CalculateDriveAcceleration every instruction of the clamp, its argument's included, is at one
// column (308:17), and only this form gives both builds' code: arm64's `cset lt/gt/le` with `tst`/`orr` (#238)
#define CLAMP(x, lo, hi) (((x) > (hi) ? (hi) : (x)) < (lo) ? (lo) : ((x) > (hi) ? (hi) : (x)))

float TRANSMISSION_FREE_ACCELERATION = 0.1f;
float TRANSMISSION_SMOOTHER_FRAC = 0.85f;
float TRANSMISSION_AI_CHEAT_MULT = 1.2f;
float TRANSMISSION_NITROS_MULT = 2.0f;
float TRANSMISSION_AI_CHEAT_INERTIA_MULT = 0.75f;
float TRANSMISSION_NITROS_INERTIA_MULT = 0.5f;

// where between two gears' top speeds the box changes down and up: the DWARF's file-scope constants
const float CHANGE_DOWN_RATIO = 0.42f;
const float CHANGE_UP_RATIO = 0.6667f;

cTransmission::cTransmission()
{
}

void cTransmission::InitGearRatios()
{
    float fIntermediate;
    static tGearRatio *pGearRatio1 = NULL;
    static tGearRatio *pGearRatio0 = NULL;

    memset(m_GearRatio, 0, sizeof(m_GearRatio));

    float fGearFraction = 1.0f / m_nNumberOfGears;

    float FIRST_GEAR_EXTRA_VEL = 0.5f;
    float fVelocityLostToFirstGear = m_fMaxVelocity * (fGearFraction * FIRST_GEAR_EXTRA_VEL);
    float fMaxVelocityForGears = m_fMaxVelocity - fVelocityLostToFirstGear;

    for (uint8 i = 1; i <= m_nNumberOfGears; i++)
    {
        pGearRatio1 = &m_GearRatio[i];
        pGearRatio0 = &m_GearRatio[i - 1];

        pGearRatio1->fMaxVelocity = fVelocityLostToFirstGear + fMaxVelocityForGears * (fGearFraction * i);

        fIntermediate = pGearRatio1->fMaxVelocity - pGearRatio0->fMaxVelocity;

        if (i < m_nNumberOfGears)
        {
            m_GearRatio[i + 1].fChangeDownVelocity = pGearRatio0->fMaxVelocity + fIntermediate * CHANGE_DOWN_RATIO;
            pGearRatio1->fChangeUpVelocity = pGearRatio0->fMaxVelocity + fIntermediate * CHANGE_UP_RATIO;
        }
        else
        {
            pGearRatio1->fChangeUpVelocity = m_fMaxVelocity;
        }
    }

    m_GearRatio[0].fMaxVelocity = m_fMaxReverseVelocity;
    m_GearRatio[0].fChangeUpVelocity = -0.01f;
    m_GearRatio[0].fChangeDownVelocity = m_fMaxReverseVelocity;

    m_GearRatio[1].fChangeDownVelocity = -0.01f;
}

float cTransmission::CalculateDriveAcceleration(const float &fThrottleSetting, uint8 &nCurrentGear,
                                                float &fGearChangeCount, const float &v, float *pEngineRevs,
                                                float *pEngineForce, uint8 nDriveWheelsOnGround, uint8 nFasterCheat)
{
    static float fAcceleration = 0.0f;
    static float fVelocity = 0.0f;
    static float fCheat = 0.0f;

    fVelocity = v;

    if (fVelocity < m_fMaxReverseVelocity)
        return 0.0f;

    if (fVelocity > m_fMaxVelocity)
        return 0.0f;

    m_fVelocity = fVelocity;

    if (fVelocity > m_GearRatio[nCurrentGear].fChangeUpVelocity)
    {
        if (nCurrentGear != 0 || fThrottleSetting > 0.0f)
        {
            nCurrentGear++;
            return CalculateDriveAcceleration(fThrottleSetting, nCurrentGear, fGearChangeCount, fVelocity, NULL, NULL,
                                              0, 0);
        }
    }
    else if (nCurrentGear != 0 && fVelocity < m_GearRatio[nCurrentGear].fChangeDownVelocity)
    {
        if (nCurrentGear != 1 || fThrottleSetting < 0.0f)
        {
            nCurrentGear--;
            return CalculateDriveAcceleration(fThrottleSetting, nCurrentGear, fGearChangeCount, fVelocity, NULL, NULL,
                                              0, 0);
        }
    }

    float fMult, fScale;
    if (m_nNumberOfGears == 1)
    {
        fScale = 1.0f;
    }
    else if (nCurrentGear)
    {
        // the DWARF has the gear fraction in fMult and no boost local (#2521). Its line table has the multiplies and
        // the add at line 0 (merged arms), as `fScale = 1.0f + 5.0f * fMult * fMult;` in each arm gives, but that
        // form alone picks 4/3 with two conditional moves, not the original's select. Any statement after the chain
        // that leaves no code (`fMult = 1.0f;` there, even `fScale = fScale;`) keeps the chain's end block and gives
        // the original's bytes, location lists and line-0 rows; which statement the original has there is unknown
        fMult = 1.0f - (nCurrentGear - 1.0f) / (m_nNumberOfGears - 1.0f);
        // m_nFlags holds the handling flags (LoadHandlingData copies them)
        if (m_nFlags & HF_1GEAR_BOOST)
            fScale = 5.0f * fMult * fMult;
        else if (m_nFlags & HF_2GEAR_BOOST)
            fScale = 4.0f * fMult * fMult;
        else
            fScale = 3.0f * fMult * fMult;
        fScale += 1.0f;
    }
    else
    {
        fScale = 4.5f;
    }

    fCheat = 1.0f;
    fMult = 1.0f;
    if (nFasterCheat == 1)
        fCheat *= TRANSMISSION_AI_CHEAT_MULT;
    else if (nFasterCheat == 2)
        fMult *= TRANSMISSION_NITROS_MULT;

    float fVal = m_fEngineAcceleration * fMult * fScale * fCheat / 2.5f;
    fAcceleration = fThrottleSetting * fVal * CTimer::GetTimeStep();

    if (pEngineRevs && pEngineForce)
    {
        float fNewRevs;

        if (!nDriveWheelsOnGround)
        {
            *pEngineRevs =
                MIN(1.0f, *pEngineRevs + CTimer::GetTimeStep() *
                                             (TRANSMISSION_FREE_ACCELERATION * CMaths::Abs(fThrottleSetting)) /
                                             m_fEngineInertia);
            *pEngineForce = 0.1f;
        }
        else
        {
            float fTempCalc;

            if (nCurrentGear == 0)
            {
                fTempCalc = m_fMaxVelocity / m_nNumberOfGears * 0.3333f;
                fNewRevs = (fTempCalc - fVelocity) / (fTempCalc - m_GearRatio[nCurrentGear].fChangeDownVelocity);
            }
            else if (nCurrentGear == 1)
            {
                fTempCalc = m_fMaxVelocity / m_nNumberOfGears * 0.3333f;
                fNewRevs = (fVelocity + fTempCalc) / (m_GearRatio[nCurrentGear].fChangeUpVelocity + fTempCalc);
            }
            else
            {
                fNewRevs =
                    (fVelocity - m_GearRatio[nCurrentGear].fChangeDownVelocity) /
                    (m_GearRatio[nCurrentGear].fChangeUpVelocity - m_GearRatio[nCurrentGear].fChangeDownVelocity);
            }

            fVal = fNewRevs - *pEngineRevs;

            if (nFasterCheat == 1)
                fVal *= TRANSMISSION_AI_CHEAT_INERTIA_MULT;
            else if (nFasterCheat == 2)
                fVal *= TRANSMISSION_NITROS_INERTIA_MULT;

            // The original clamps into fTempCalc (its location list starts after the selects; fVal's ends before)
            fTempCalc = CLAMP(1.0f - fVal * m_fEngineInertia, 0.1f, 1.0f);

            fTempCalc = (1.0f - TRANSMISSION_SMOOTHER_FRAC) * fTempCalc + TRANSMISSION_SMOOTHER_FRAC * *pEngineForce;

            fAcceleration *= fTempCalc;

            *pEngineForce = fTempCalc;
            *pEngineRevs = fNewRevs;
        }
    }

    float MAX_SPEED_LIMIT_RANGE = 0.05f;

    if (m_GearRatio[nCurrentGear].fMaxVelocity < 0.0f && fVelocity < m_GearRatio[nCurrentGear].fMaxVelocity * fCheat)
        fAcceleration *=
            1.0f - MIN(1.0f, (m_GearRatio[nCurrentGear].fMaxVelocity * fCheat - fVelocity) / MAX_SPEED_LIMIT_RANGE);
    else if (m_GearRatio[nCurrentGear].fMaxVelocity > 0.0f &&
             fVelocity > m_GearRatio[nCurrentGear].fMaxVelocity * fCheat)
        fAcceleration *=
            1.0f - MIN(1.0f, (fVelocity - m_GearRatio[nCurrentGear].fMaxVelocity * fCheat) / MAX_SPEED_LIMIT_RANGE);

    return fAcceleration;
}

void cTransmission::CalculateGearForSimpleCar(float CurrentVel, uint8 &nCurrentGear)
{
    m_fVelocity = CurrentVel;

    if (CurrentVel > m_GearRatio[nCurrentGear].fChangeUpVelocity)
        nCurrentGear = nCurrentGear < m_nNumberOfGears ? nCurrentGear + 1 : m_nNumberOfGears;
    else if (CurrentVel < m_GearRatio[nCurrentGear].fChangeDownVelocity)
        nCurrentGear = nCurrentGear != 0 ? nCurrentGear - 1 : 0;
}

void cTransmission::DisplayGearRatios()
{
}
