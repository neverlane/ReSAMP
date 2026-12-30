#include "AudioZones.h"

#include "../Core/FileMgr.h"
#include "../Core/Timer.h"
#include "../World/Camera/Camera.h"

#include <tracy/Tracy.hpp>

#include <string.h>

CAudioSphere CAudioZones::m_aSpheres[NUM_AUDIO_SPHERES];
CAudioBox CAudioZones::m_aBoxes[NUM_AUDIO_BOXES];
int32 CAudioZones::m_NumSpheres;
int32 CAudioZones::m_NumBoxes;
int32 CAudioZones::m_NumActiveSpheres;
int32 CAudioZones::m_NumActiveBoxes;
int32 CAudioZones::m_aActiveSpheres[10];
int32 CAudioZones::m_aActiveBoxes[10];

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
    ZoneScopedN("CAudioZones::Update");
    if (!bForceUpdate && (CTimer::m_FrameCounter & 15) != 6 && (TestCoors - LastUpdateCoors).Magnitude() < 20.0f)
        return;

    LastUpdateCoors = TestCoors;

    m_NumActiveSpheres = 0;
    m_NumActiveBoxes = 0;

    for (int32 s = 0; s < m_NumSpheres; s++)
    {
        if (m_aSpheres[s].m_bActive)
        {
            if ((TestCoors - m_aSpheres[s].m_Coors).Magnitude() < m_aSpheres[s].m_Range && m_NumActiveSpheres < 10)
            {
                m_aActiveSpheres[m_NumActiveSpheres++] = s;
            }
        }
    }

    for (int32 b = 0; b < m_NumBoxes; b++)
    {
        if (m_aBoxes[b].m_bActive)
        {
            if (m_aBoxes[b].GetMinX() < TestCoors.x && m_aBoxes[b].GetMaxX() > TestCoors.x)
            {
                if (m_aBoxes[b].GetMinY() < TestCoors.y && m_aBoxes[b].GetMaxY() > TestCoors.y)
                {
                    if (m_aBoxes[b].GetMinZ() < TestCoors.z && m_aBoxes[b].GetMaxZ() > TestCoors.z && m_NumActiveBoxes < 10)
                    {
                        m_aActiveBoxes[m_NumActiveBoxes++] = b;
                    }
                }
            }
        }
    }
}

void CAudioZones::RegisterAudioSphere(char* pName, int32 Sound, bool bActive, float CoorsX, float CoorsY, float CoorsZ, float Range)
{
    if (m_NumSpheres >= NUM_AUDIO_SPHERES)
    {
        CFileMgr::LogError("the map has more than %d round audio zones, the rest is left out", NUM_AUDIO_SPHERES);
        return;
    }

    StrCopy(m_aSpheres[m_NumSpheres].m_Name, pName);
    m_aSpheres[m_NumSpheres].m_Sound = Sound;
    m_aSpheres[m_NumSpheres].m_bActive = bActive;
    m_aSpheres[m_NumSpheres].m_Coors.x = CoorsX;
    m_aSpheres[m_NumSpheres].m_Coors.y = CoorsY;
    m_aSpheres[m_NumSpheres].m_Coors.z = CoorsZ;
    m_aSpheres[m_NumSpheres].m_Range = Range;
    m_NumSpheres++;
}

void CAudioZones::RegisterAudioBox(char* pName, int32 Sound, bool bActive, float MinCoorsX, float MinCoorsY, float MinCoorsZ, float MaxCoorsX, float MaxCoorsY, float MaxCoorsZ)
{
    if (m_NumBoxes >= NUM_AUDIO_BOXES)
    {
        CFileMgr::LogError("the map has more than %d audio zones, the rest is left out", NUM_AUDIO_BOXES);
        return;
    }

    StrCopy(m_aBoxes[m_NumBoxes].m_Name, pName);
    m_aBoxes[m_NumBoxes].m_Sound = Sound;
    m_aBoxes[m_NumBoxes].m_bActive = bActive;
    m_aBoxes[m_NumBoxes].SetMinCoors(CVector(MinCoorsX, MinCoorsY, MinCoorsZ));
    m_aBoxes[m_NumBoxes].SetMaxCoors(CVector(MaxCoorsX, MaxCoorsY, MaxCoorsZ));
    m_NumBoxes++;
}

void CAudioZones::SwitchAudioZone(char* pName, bool bNewActive)
{
    bool bChangeMade = false;

    for (int32 s = 0; s < m_NumSpheres; s++)
    {
        if (!StrICmp(pName, m_aSpheres[s].m_Name))
        {
            m_aSpheres[s].m_bActive = bNewActive;
            bChangeMade = true;
        }
    }

    for (int32 b = 0; b < m_NumBoxes; b++)
    {
        if (!StrICmp(pName, m_aBoxes[b].m_Name))
        {
            m_aBoxes[b].m_bActive = bNewActive;
            bChangeMade = true;
        }
    }
}
