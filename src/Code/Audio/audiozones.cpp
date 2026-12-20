#include "audiozones.h"
#include <string.h>
#include <strings.h>
#include "../Core/Timer.h"

CAudioSphere CAudioZones::m_aSpheres[3];
CAudioBox CAudioZones::m_aBoxes[158];
Int32 CAudioZones::m_NumSpheres;
Int32 CAudioZones::m_NumBoxes;
Int32 CAudioZones::m_NumActiveSpheres;
Int32 CAudioZones::m_NumActiveBoxes;
Int32 CAudioZones::m_aActiveSpheres[10];
Int32 CAudioZones::m_aActiveBoxes[10];
bool CAudioZones::m_bRenderAudioZones;

CVector LastUpdateCoors;

void CAudioZones::Init()
{
    m_NumSpheres = 0;
    m_NumBoxes = 0;
    m_NumActiveSpheres = 0;
    m_NumActiveBoxes = 0;
}

void CAudioZones::Update(bool bForceUpdate, CVector TestCoors)
{
    // the active zones are found again when forced, once every 16 frames, or after a move of 20 m or more
    if (!bForceUpdate && (CTimer::m_FrameCounter & 15) != 6 && (TestCoors - LastUpdateCoors).Magnitude() < 20.0f)
        return;

    LastUpdateCoors = TestCoors;

    m_NumActiveSpheres = 0;
    m_NumActiveBoxes = 0;

    for (Int32 s = 0; s < m_NumSpheres; s++)
    {
        if (m_aSpheres[s].m_bActive)
        {
            if ((TestCoors - m_aSpheres[s].m_Coors).Magnitude() < m_aSpheres[s].m_Range && m_NumActiveSpheres < 10)
            {
                m_aActiveSpheres[m_NumActiveSpheres++] = s;
            }
        }
    }

    for (Int32 b = 0; b < m_NumBoxes; b++)
    {
        if (m_aBoxes[b].m_bActive)
        {
            // The coordinate first in each test: arm64 compares `fcmp x, min` and branches on `le`
            if (TestCoors.x > m_aBoxes[b].GetMinX() && TestCoors.x < m_aBoxes[b].GetMaxX())
            {
                if (TestCoors.y > m_aBoxes[b].GetMinY() && TestCoors.y < m_aBoxes[b].GetMaxY())
                {
                    if (TestCoors.z > m_aBoxes[b].GetMinZ() && TestCoors.z < m_aBoxes[b].GetMaxZ() &&
                        m_NumActiveBoxes < 10)
                    {
                        m_aActiveBoxes[m_NumActiveBoxes++] = b;
                    }
                }
            }
        }
    }
}

void CAudioZones::RegisterAudioSphere(char *pName, Int32 Sound, bool bActive, float CoorsX, float CoorsY, float CoorsZ,
                                      float Range)
{
    strcpy(m_aSpheres[m_NumSpheres].m_Name, pName);
    m_aSpheres[m_NumSpheres].m_Sound = Sound;
    m_aSpheres[m_NumSpheres].m_bActive = bActive;
    m_aSpheres[m_NumSpheres].m_Coors.x = CoorsX;
    m_aSpheres[m_NumSpheres].m_Coors.y = CoorsY;
    m_aSpheres[m_NumSpheres].m_Coors.z = CoorsZ;
    m_aSpheres[m_NumSpheres].m_Range = Range;
    m_NumSpheres++;
}

void CAudioZones::RegisterAudioBox(char *pName, Int32 Sound, bool bActive, float MinCoorsX, float MinCoorsY,
                                   float MinCoorsZ, float MaxCoorsX, float MaxCoorsY, float MaxCoorsZ)
{
    strcpy(m_aBoxes[m_NumBoxes].m_Name, pName);
    m_aBoxes[m_NumBoxes].m_Sound = Sound;
    m_aBoxes[m_NumBoxes].m_bActive = bActive;
    m_aBoxes[m_NumBoxes].SetMinCoors(CVector(MinCoorsX, MinCoorsY, MinCoorsZ));
    m_aBoxes[m_NumBoxes].SetMaxCoors(CVector(MaxCoorsX, MaxCoorsY, MaxCoorsZ));
    m_NumBoxes++;
}

void CAudioZones::SwitchAudioZone(char *pName, bool bNewActive)
{
    bool bChangeMade = false;

    for (Int32 s = 0; s < m_NumSpheres; s++)
    {
        if (!strcasecmp(pName, m_aSpheres[s].m_Name))
        {
            m_aSpheres[s].m_bActive = bNewActive;
            bChangeMade = true;
        }
    }

    for (Int32 b = 0; b < m_NumBoxes; b++)
    {
        if (!strcasecmp(pName, m_aBoxes[b].m_Name))
        {
            m_aBoxes[b].m_bActive = bNewActive;
            bChangeMade = true;
        }
    }
}
