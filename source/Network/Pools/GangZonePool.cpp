#include "GangZonePool.h"

#include "../../Core/Maths/Rect.h"
#include "../../Core/Platform/platform.h"
#include "../../Core/Timer.h"
#include "../../FrontEnd/Radar.h"
#include "../../Renderer/Color.h"
#include "../NetGame.h"

#include <vector>

#define GANG_ZONE_FLASH_TIME 500

void CGangZonePool::New(uint16 wZone, float fMinX, float fMinY, float fMaxX, float fMaxY, uint32 dwColor)
{
    if (wZone >= MAX_GANG_ZONES)
        return;

    GANG_ZONE* pZone = TakeSlot(wZone);
    pZone->fRect[0] = fMinX;
    pZone->fRect[1] = fMinY;
    pZone->fRect[2] = fMaxX;
    pZone->fRect[3] = fMaxY;
    pZone->dwColor = dwColor;
    pZone->dwAltColor = dwColor;
    pZone->bFlashing = false;
}

void CGangZonePool::Flash(uint16 wZone, uint32 dwColor)
{
    GANG_ZONE* pZone = GetSlot(wZone);
    if (!pZone)
        return;
    pZone->dwAltColor = dwColor;
    pZone->bFlashing = true;
}

void CGangZonePool::StopFlash(uint16 wZone)
{
    GANG_ZONE* pZone = GetSlot(wZone);
    if (!pZone)
        return;
    pZone->dwAltColor = pZone->dwColor;
    pZone->bFlashing = false;
}

void CGangZonePool::Delete(uint16 wZone)
{
    if (GetSlotState(wZone))
        FreeSlot(wZone);
}

struct SDrawnGangZone
{
    CRect rect;
    CRGBA colour;
};
static std::vector<SDrawnGangZone> s_aDrawnZones;

void NetGangZonesBeforeRender()
{
    s_aDrawnZones.clear();
    if (pNetGame && pNetGame->GetGangZonePool())
        pNetGame->GetGangZonePool()->BeforeRender();
}

void CGangZonePool::BeforeRender()
{
    bool bAlt = (TickCount() / GANG_ZONE_FLASH_TIME) & 1;
    for (int i = 0; i <= GetLastId(); i++)
    {
        GANG_ZONE* pZone = GetSlot(i);
        if (!pZone)
            continue;
        uint32 c = pZone->bFlashing && bAlt ? pZone->dwAltColor : pZone->dwColor;
        // sa-mp hands over min x, max y, max x, min y as the rect's memory (left, top, right, bottom) and the
        // colour dword as the CRGBA's bytes, so red is the low byte
        s_aDrawnZones.push_back({CRect(pZone->fRect[0], pZone->fRect[1], pZone->fRect[2], pZone->fRect[3]), CRGBA((uint8)c, (uint8)(c >> 8), (uint8)(c >> 16), (uint8)(c >> 24))});
    }
}

void NetDrawGangZones(bool bFullMap)
{
    // the menu's map is drawn without the radar's step
    if (bFullMap)
        NetGangZonesBeforeRender();
    for (const SDrawnGangZone& zone : s_aDrawnZones)
        CRadar::DrawAreaOnRadar(zone.rect, zone.colour, bFullMap);
}
