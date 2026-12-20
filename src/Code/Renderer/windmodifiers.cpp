#include "windmodifiers.h"
#include "../Core/Camera.h"
#include "../Core/General.h"
#include "../Maths/Maths.h"

Int32 CWindModifiers::Number;
CWindModifier CWindModifiers::Array[NUM_WINDMODIFIERS];

void CWindModifiers::RegisterOne(CVector Coors, Int32 Type, float Multiplier)
{
    if (Number < NUM_WINDMODIFIERS)
    {
        // only those near the camera matter
        if ((Coors - TheCamera.GetPosition()).Magnitude() < 200.0f)
        {
            Array[Number].Coors = Coors;
            Array[Number].Type = Type;
            Array[Number].Multiplier = Multiplier;

            Number++;
        }
    }
}

bool CWindModifiers::FindWindModifier(CVector Coors, float *pX, float *pY)
{
    Int32 C;
    CVector Diff;
    float HeightDist, Dist, HeightFactor, Factor, Mult;
    float dX = 0.0f, dY = 0.0f;
    bool bSomeThingThere = false;

    for (C = 0; C < Number; C++)
    {
        if (Array[C].Type == WINDMODIFIER_HELI)
        {
            HeightDist = ABS(Coors.z + 15.0f - Array[C].Coors.z);

            if (HeightDist < 40.0f)
            {
                HeightFactor = 1.0f - HeightDist / 40.0f;

                Diff = Coors - Array[C].Coors;
                Dist = Diff.Magnitude();

                if (Dist < 50.0f)
                {
                    if (Dist < 20.0f)
                    {
                        Factor = 1.0f;
                    }
                    else
                    {
                        Factor = 1.0f - (Dist - 20.0f) / 30.0f;
                    }

                    Factor *= Array[C].Multiplier;

                    Mult = HeightFactor * 0.2f * Factor;

                    // pushed away from the source (the last one in range wins)
                    dX = Diff.x * Mult / Dist;
                    dY = Diff.y * Mult / Dist;

                    bSomeThingThere = true;
                }
            }
        }
    }

    if (bSomeThingThere)
    {
        Mult = ((CGeneral::GetRandomNumber() & 31) - 16) * 0.0005f + 1.0f;
        dX *= Mult;
        dY *= Mult;

        *pX += dX;
        *pY += dY;

        return true;
    }

    return false;
}
