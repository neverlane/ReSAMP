#pragma once

#include "NetGame.h"

class CPed;
class CPlayerPed;
class CVehicle;
class CEntity;
class CRemotePlayerPed;

class CRemotePlayer
{
public:
    static CRemotePlayer* FindFromPed(CPed* pPed);            // the remote player owning pPed, null when none or not connected

    CRemotePlayer();
    ~CRemotePlayer();

    void Process();
    void ResetAllSyncAttributes();

    // incoming sync
    // nCame is TickCount() when it came
    void StoreOnFootFullSyncData(const ONFOOT_SYNC_DATA* pData, uint32 dwTime, uint32 nCame);
    void StoreInCarFullSyncData(const INCAR_SYNC_DATA* pData, uint32 dwTime, uint32 nCame);
    void StorePassengerFullSyncData(const PASSENGER_SYNC_DATA* pData, uint32 nCame);
    void StoreAimSyncData(const AIM_SYNC_DATA* pData);
    void StoreTrailerSyncData(const TRAILER_SYNC_DATA* pData);
    void StoreUnoccupiedSyncData(const UNOCCUPIED_SYNC_DATA* pData);
    void StoreBulletSyncData(const BULLET_SYNC_DATA* pData);

    void ShowGlobalMarker(short sX, short sY, short sZ);
    void HideGlobalMarker();
    bool GetGlobalMarkerPos(CVector* pPos)
    {
        *pPos = CVector(m_sGlobalMarkerPos[0], m_sGlobalMarkerPos[1], m_sGlobalMarkerPos[2]);
        return m_bShowGlobalMarker;
    }

    bool Spawn(uint8 byteTeam, int iSkin, CVector* vecPos, float fRotation, uint32 dwColor, uint8 byteFightingStyle);
    void Remove();
    void HandleDeath();
    void PutInCurrentVehicle();
    void EnterVehicle(uint16 wVehicleID, bool bPassenger);
    void ExitVehicle();
    void Say(const char* szText);

    void SetID(uint16 wPlayerID)
    {
        m_wPlayerID = wPlayerID;
    }
    uint16 GetID()
    {
        return m_wPlayerID;
    }
    CPlayerPed* GetPlayerPed()
    {
        return m_pPlayerPed;
    }
    CVehicle* GetVehicle();
    uint16 GetVehicleID()
    {
        return m_VehicleID;
    }

    uint8 GetState()
    {
        return m_byteState;
    }
    void SetState(uint8 byteState);
    bool IsActive()
    {
        return m_pPlayerPed != nullptr && m_byteState != PLAYER_STATE_NONE;
    }
    void SetNPC(bool bNPC)
    {
        m_bIsNPC = bNPC;
    }
    bool IsNPC()
    {
        return m_bIsNPC;
    }
    void SetTeam(uint8 byteTeam)
    {
        m_byteTeam = byteTeam;
    }
    uint8 GetTeam()
    {
        return m_byteTeam;
    }
    void ShowNameTag(bool bShow)
    {
        m_bShowNameTag = bShow;
    }
    bool IsNameTagShown()
    {
        return m_bShowNameTag;
    }
    uint8 GetSpecialAction()
    {
        return m_byteSpecialAction;
    }
    // set by the ApplyAnimation rpc so the synced anim does not stop it
    void SetScriptedAnimation(bool bOn)
    {
        m_bScriptedAnimation = bOn;
    }
    bool IsPaused();               // sa-mp's GetStatus() == 2: no sync for 1.5s (3s standing still or as a passenger), not while getting in or out
    bool WalksBySync();            // on foot, not riding anything and not getting in or out: its ped goes where the sync says and nothing else moves it
    // where its sync has one on foot now: on from the last packet for a moment, when none come it stays, then it's back
    // where the last one had it. false when it isn't on foot
    bool GetWalkedPlace(uint32 nNow, CVector& vecPos, CVector& vecSpeed);
    bool OnlyWalks();            // it holds nothing but what it walks or runs with
    bool HoldsFire();            // it holds fire or aims, on foot or in a vehicle
    // when its last packet came, and whether it has something new for a ped or a vehicle that did what the one before had
    uint32 GetPacketTime() const
    {
        return m_dwLastRecvTick;
    }
    bool HasNewPlace();
    // the same of the vehicle it drives, false when it drives none
    struct SDrivenPlace
    {
        CVector vecPos;
        CVector vecSpeed;
        CMatrix mat;                 // only the rotation
        float fTurnSpeed;            // around the vertical
    };
    bool GetDrivenPlace(SDrivenPlace& place);
    float GetReportedHealth()
    {
        return m_fReportedHealth;
    }
    float GetReportedArmour()
    {
        return m_fReportedArmour;
    }

    void SetPlayerColor(uint32 dwColor);
    uint32 GetPlayerColorAsRGBA();
    uint32 GetPlayerColorAsARGB();

    float GetDistanceFromLocalPlayer();
    // how far each axis was from the synced position at the last update
    const CVector& GetPositionInaccuracy() const
    {
        return m_vecPositionInaccuracy;
    }

    void UpdatePedControl();            // its synced keys, once a turn, and aim given to its ped: before the ped, the vehicle it drives or its shot

    ONFOOT_SYNC_DATA m_ofSync;
    INCAR_SYNC_DATA m_icSync;
    PASSENGER_SYNC_DATA m_psSync;
    AIM_SYNC_DATA m_aimSync;
    TRAILER_SYNC_DATA m_trSync;

private:
    void UpdateOnFootPositionAndSpeed(CVector* vecPos, CVector* vecMoveSpeed);
    void UpdateOnFootTargetPosition(bool bUpdate);
    void ClearSyncedKeys();
    uint16 GetSyncedKeys();            // no keys while the state doesn't match the ped
    void UpdatePedKeys(CRemotePlayerPed* pPed);
    void UpdatePedAim(CRemotePlayerPed* pPed);
    void UpdatePedTired(CRemotePlayerPed* pPed, bool bSprint);
    void UpdateOnFootRotation();
    template <typename T>
    float UpdateLate(const T& last, const T& next, bool bGoesOn, uint32 nSinceLast, float fForgotten);
    void UpdateInCarClock(const INCAR_SYNC_DATA& next, uint32 nCame);
    bool IsVehicleTouchingOurs();
    void UpdateInCarPosition(const SDrivenPlace& place, bool bUpdate);
    void UpdateVehicleRotation(const SDrivenPlace& place);
    void ApplyVehicleExtras(CVehicle* pVehicle, float fExtra);
    void UpdateTrainDriverMatrixAndSpeed(CVector* vecPos, CVector* vecMoveSpeed, float fSpeed);
    void ProcessSpecialActions(uint8 byteSpecialAction);
    void HandleVehicleEntryExit();
    void HandleAnimations();
    void ArmSyncedWeapon(uint8 byteWeapon);
    CEntity* GetSurfingEntity();
    void ApplySurfingMatrix(CEntity* pEntity);

    uint16 m_wPlayerID;
    CPlayerPed* m_pPlayerPed;
    int m_iGameSlot;            // CWorld::Players slot, 2..209
    CVehicle* m_pCurrentVehicle;
    uint16 m_VehicleID;
    uint8 m_byteState;
    uint8 m_byteUpdateFromNetwork;
    uint8 m_byteSeatID;
    uint8 m_byteTeam;
    uint8 m_byteSpecialAction;
    bool m_bIsNPC;
    bool m_bShowNameTag;
    bool m_bPassengerDriveByMode;
    bool m_bJetpack;
    uint32 m_dwAppliedAnimation;
    bool m_bScriptedAnimation;
    float m_fReportedHealth;
    float m_fReportedArmour;
    uint32 m_dwLastRecvTick;
    uint32 m_dwLastNetworkTimestamp;
    uint32 m_dwLastHeadUpdate;
    uint32 m_dwWaitForEntryExitAnims;
    uint32 m_dwPlayerColor;
    uint8 m_byteStatus;               // sa-mp's status, 2 paused
    bool m_bRemovedForRC;             // the ped is out of the world while driving an rc vehicle
    uint16 m_wLastKeys;               // applied last
    uint16 m_wPressedKeys;            // seen since, a press may be over before its ped's turn (CWorldTick)
    uint32 m_nKeysFrame;              // the keys were given to the ped in
    float m_fSprint;                  // where its synced speed is from its run's to its sprint's with sprint held, smoothed
    bool m_bShotLHand;                // twin weapons' synced shots take turns between the hands, the last from the left

    CVector m_vecOnFootTargetPos;
    CVector m_vecOnFootTargetSpeed;
    CVector m_vecOnFootSpeedFromError;            // the part of its ped's speed that brings it to where it walks
    CGameQuaternion m_InCarQuaternion;
    float m_fLate;            // the last packet came so much later than its player's clock had it, in milliseconds
    float m_fUsualLate;
    float m_fInCarTurnSpeed;            // around the vertical. m_vecInCarTurnFrom was its direction in m_dwInCarTurnTick
    CVector m_vecInCarTurnFrom;
    uint32 m_dwInCarTurnTick;
    uint32 m_dwInCarTouchTick;            // its vehicle last touched us or ours, 0 when it didn't
    CVector m_vecPositionInaccuracy;

    bool m_bShowGlobalMarker;
    short m_sGlobalMarkerPos[3];
    int m_iGlobalMarker;
    int m_iArrowMarker = -1;
};
