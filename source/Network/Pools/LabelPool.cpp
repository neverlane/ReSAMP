#include "LabelPool.h"

#include "../../Core/Charset.h"
#include "../../GUI/Gui.h"
#include "../../GUI/Windows/ChatWindow.h"
#include "../../Peds/PlayerPed.h"
#include "../../Vehicles/Vehicle.h"
#include "../../World/Camera/Camera.h"
#include "../LocalPlayer.h"
#include "../RemotePlayer.h"
#include "PlayerPool.h"
#include "VehiclePool.h"

CLabelPool::~CLabelPool()
{
    for (int i = 0; i < MAX_LABELS; i++)
        Delete((uint16)i);
}

void CLabelPool::New(uint16 wLabelID, const char* szText, uint32 dwColor, CVector vecPos, float fDrawDistance, bool bUseLOS, uint16 wAttachedToPlayerID,
                     uint16 wAttachedToVehicleID)
{
    if (wLabelID >= MAX_LABELS)
        return;
    if (GetSlotState(wLabelID))
        Delete(wLabelID);

    TEXT_LABELS* pLabel = TakeSlot(wLabelID);
    // sa-mp: room for 399 characters, ~k~ key tokens expanded as in the chat
    size_t len = szText ? strlen(szText) : 0;
    size_t size = len + 1 < 400 * UTF8_MAX_CHAR ? 400 * UTF8_MAX_CHAR : len + 1;
    pLabel->text = new char[size];
    memcpy(pLabel->text, szText ? szText : "", len + 1);
    ChatPrepareMessage(pLabel->text, 399, (int)size);
    // the server sends rgba, the label draws argb
    pLabel->color = (dwColor << 24) | (dwColor >> 8);
    pLabel->pos = vecPos;
    pLabel->drawDistance = fDrawDistance;
    pLabel->useLineOfSight = bUseLOS;
    pLabel->attachedToPlayerID = wAttachedToPlayerID;
    pLabel->attachedToVehicleID = wAttachedToVehicleID;
}

bool CLabelPool::Delete(uint16 wLabelID)
{
    if (!GetSlotState(wLabelID))
        return false;
    delete[] m_aSlots[wLabelID].text;
    FreeSlot(wLabelID);
    return true;
}

void CLabelPool::Draw()
{
    if (!pLabel)
        return;

    CPlayerPed* pLocalPed = pNetGame->GetPlayerPool()->GetLocalPlayer()->GetPed();
    if (!pLocalPed)
        return;
    CLocalPlayer* pLocal = pNetGame->GetPlayerPool()->GetLocalPlayer();
    CVector vecCam = TheCamera.GetPosition();
    // distance reference is the camera while spectating or in rc mode
    CVector vecRef = (pLocal->IsSpectating() || pLocal->IsInRCMode()) ? vecCam : pLocalPed->GetPosition();

    for (int i = 0; i <= GetLastId(); i++)
    {
        TEXT_LABELS* pText = GetSlot(i);
        if (!pText || !pText->text || !*pText->text)
            continue;
        // sa-mp only shadows fully opaque labels
        bool bShadow = (pText->color & 0xff000000) == 0xff000000;

        CVector vecPos;
        if (pText->attachedToPlayerID != INVALID_PLAYER_ID)
        {
            if (pText->attachedToPlayerID == pNetGame->GetPlayerPool()->GetLocalPlayerID())
                continue;
            CRemotePlayer* pPlayer = pNetGame->GetPlayerPool()->GetAt(pText->attachedToPlayerID);
            CPed* pPed = pPlayer && pPlayer->IsActive() ? (CPed*)pPlayer->GetPlayerPed() : nullptr;
            if (!pPed)
                continue;
            if ((pPed->GetPosition() - vecRef).Magnitude() > pText->drawDistance)
                continue;
            CVector vecBone;
            pPed->GetBonePosition(vecBone, BONETAG_JAW, false);
            float fHeight = (pPed->GetPosition() - vecCam).Magnitude() * 0.05f;
            vecPos.x = vecBone.x + pText->pos.x;
            vecPos.y = vecBone.y + pText->pos.y;
            vecPos.z = fHeight + pText->pos.z + vecBone.z;
        }
        else if (pText->attachedToVehicleID != INVALID_VEHICLE_ID)
        {
            CVehicle* pVehicle = pNetGame->GetVehiclePool()->GetAt(pText->attachedToVehicleID);
            if (!pVehicle)
                continue;
            if ((pVehicle->GetPosition() - vecRef).Magnitude() > pText->drawDistance)
                continue;
            vecPos = pVehicle->GetMatrix() * pText->pos;
        }
        else
        {
            if ((pLocalPed->GetPosition() - pText->pos).Magnitude() > pText->drawDistance)
                continue;
            vecPos = pText->pos;
        }
        pLabel->Draw(&vecPos, pText->text, pText->color, bShadow, pText->useLineOfSight);
    }
}
