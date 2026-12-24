#pragma once

#include "../Network/NetGame.h"

class CObject;
class CMatrix;

// SetPlayerAttachedObject: up to 10 objects per player, placed on a ped bone every frame (sa-mp's ped accessories)

#define MAX_PLAYER_ATTACHED_OBJECTS 10

#pragma pack(push, 1)
// wire layout of one attached object (0.3.7, 52 bytes)
struct NET_ATTACHED_OBJECT
{
    int32_t iModel;
    int32_t iBone; // 1..18
    CVector vecOffset;
    CVector vecRot; // degrees
    CVector vecScale;
    uint32_t dwMaterialColor1; // argb, 0 is none
    uint32_t dwMaterialColor2;
};
#pragma pack(pop)
static_assert(sizeof(NET_ATTACHED_OBJECT) == 52, "NET_ATTACHED_OBJECT wire size");

void PlayerAttachObject(uint16 wPlayerID, int iIndex, const NET_ATTACHED_OBJECT* pInfo);
void PlayerRemoveAttachedObject(uint16 wPlayerID, int iIndex);
void PlayerRemoveAllAttachedObjects(uint16 wPlayerID);
void RemoveAllAttachedObjects();
// every frame, after the peds are animated
void RemoveStaleAttachedObjects();
void ProcessAttachedObjects();
// local player's slot for the object editor, the info is live and moves the object next frame
NET_ATTACHED_OBJECT* GetLocalAttachedObject(int iIndex, CObject** ppObject, CMatrix* pBoneMatrix);
