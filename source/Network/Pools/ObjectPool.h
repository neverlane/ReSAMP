#pragma once

#include "../../Core/Templates/NetPool.h"
#include "../../World/Objects/ObjectData.h"
#include "../NetGame.h"

class CObject;
class CEntity;

#define MAX_OBJECT_MATERIALS 16

// one material override of an object (SetObjectMaterial / SetObjectMaterialText)
struct NetObjectMaterial
{
    uint8 byteType;            // 0 none, 1 texture, 2 text
    int iModel;
    char szTxd[64];
    char szTexture[64];
    uint32 dwColor;
    char* szText;
    uint8 byteMaterialSize;
    char szFont[64];
    uint8 byteFontSize;
    uint8 byteBold;
    uint32 dwFontColor;
    uint32 dwBackgroundColor;
    uint8 byteAlignment;
    // engine side: the txd texture (ref held, with its txd slot) or the rendered text texture
    rw::Texture* pTexture;
    int iTxdSlot;
    bool bTextDrawn;            // the text is in pTexture's raster
};

// sa-mp side state for one networked object (what sa-mp's CObject wrapper held)
struct NetObject
{
    CObject* pObject;
    int iModel;
    int iServerModel;            // what the server said, iModel can be the question mark for it
    float fDrawDistance;
    CObjectInfo ObjectInfo;            // per-object copy of the model's object info, camera avoidance off for SetObjectNoCameraCol
    // MoveObject, as sa-mp's CObject motion state
    bool bIsMoving;
    bool bRotationEnabled;
    CVector vecTarget;
    CVector vecTargetRot;            // last euler rotation set (sa-mp's eulerRotation), degrees
    CGameQuaternion quatStart;
    CGameQuaternion quatTarget;
    CVector vecTargetEuler;
    CVector vecEulerDelta;
    float fMoveSpeed;
    // the move is placed from where it started and a high resolution clock, where sa-mp steps it a frame
    // at a time in whole ms and a slow move never arrives at a high frame rate
    CVector vecStart;
    uint64 qwMoveStartCounter;
    float fMoveDistance;
    float fTurnDistance;            // the distance the move began with, the rotation goes by how much of it is left
    uint16 wAttachedVehicleID;
    uint16 wAttachedObjectID;
    CVector vecAttachOffset;
    CVector vecAttachRot;
    bool bSyncRotation;
    // a custom model's hours, none with both 0
    uint8 nHourOn, nHourOff;
    bool bHidden;
    NetObjectMaterial Materials[MAX_OBJECT_MATERIALS];
};

class CNetObjectPool : public CNetPool<NetObject, MAX_OBJECTS>
{
public:
    ~CNetObjectPool();

    void Process();

    bool New(uint16 wObjectID, int iModel, CVector vecPos, CVector vecRot, float fDrawDistance);
    bool Delete(uint16 wObjectID);
    void RefreshCustomModels();            // the ones that were made before their models came

    CObject* GetAt(uint16 wObjectID)
    {
        return GetSlotState(wObjectID) ? m_aSlots[wObjectID].pObject : nullptr;
    }
    uint16 FindIDFromGtaPtr(CEntity* pGtaObject);

    void SetPosition(uint16 wObjectID, CVector vecPos);
    void SetRotation(uint16 wObjectID, CVector vecRot);
    void MoveObject(uint16 wObjectID, CVector vecTarget, float fSpeed, CVector vecTargetRot);
    void StopObject(uint16 wObjectID);
    void AttachToVehicle(uint16 wObjectID, uint16 wVehicleID, CVector vecOffset, CVector vecRot);
    void AttachToObject(uint16 wObjectID, uint16 wParentID, CVector vecOffset, CVector vecRot, bool bSyncRotation);
    void SetMaterial(uint16 wObjectID, uint8 byteIndex, int iModel, const char* szTxd, const char* szTexture, uint32 dwColor);
    void SetMaterialText(uint16 wObjectID, uint8 byteIndex, uint8 byteMaterialSize, const char* szFont, uint8 byteFontSize, uint8 byteBold, uint32 dwFontColor,
                         uint32 dwBackgroundColor, uint8 byteAlignment, const char* szText);
    void SetNoCameraCol(uint16 wObjectID);

private:
    void ProcessHours(NetObject* pNetObject);
    void ProcessMovement(NetObject* pNetObject);
    void ProcessAttachment(NetObject* pNetObject);
};
