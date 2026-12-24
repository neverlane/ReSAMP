#pragma once

#include "NetGame.h"

class CPed;
class CPlayerPed;
class CVehicle;
class CEntity;

#pragma pack(push, 1)
// wire layout of SetSpawnInfo / RequestClass replies (0.3.7, no custom model)
struct PLAYER_SPAWN_INFO
{
    uint8_t byteTeam;
    int32_t iSkin;
    uint8_t unk;
    CVector vecPos;
    float fRotation;
    int32_t iSpawnWeapons[3];
    int32_t iSpawnWeaponsAmmo[3];
};
#pragma pack(pop)
static_assert(sizeof(PLAYER_SPAWN_INFO) == 46, "PLAYER_SPAWN_INFO wire size");

class CLocalPlayer;

// null without a net game or before the player pool
CLocalPlayer* NetLocalPlayer();

class CLocalPlayer
{
public:
    CLocalPlayer();
    ~CLocalPlayer();

    void ResetData();
    bool Process();

    CPlayerPed* GetPed();
    bool IsActive()
    {
        return m_bIsActive;
    }
    void SetActive(bool bActive)
    {
        m_bIsActive = bActive;
    }

    // sync senders
    void SendOnFootFullSyncData();
    void SendInCarFullSyncData();
    void SendPassengerFullSyncData();
    void SendAimSyncData();
    void SendTrailerData(uint16 wTrailerID);
    void SendUnoccupiedData(uint16 wVehicleID, uint8 byteSeat);
    void SendSpectatorData();
    void SendStatsUpdate();
    void SendWastedNotification();
    bool IsWasted()
    {
        return m_bIsWasted;
    }
    void SendBulletSyncData(BULLET_SYNC_DATA* pData);
    void SendTakeDamage(uint16 wPlayerID, float fDamage, int iWeapon, int iBodyPart);
    void SendGiveDamage(uint16 wPlayerID, float fDamage, int iWeapon, int iBodyPart);
    void SendGiveActorDamage(uint16 wActorID, float fDamage, int iWeapon, int iBodyPart);
    void SendEnterVehicleNotification(uint16 wVehicleID, bool bPassenger);
    void SendExitVehicleNotification(uint16 wVehicleID);
    void SendInteriorChange(uint8 byteInterior);
    void SendVehicleDamage(uint16 wVehicleID);
    void UpdateWeapons();
    void UpdateCameraTarget();

    int GetOptimumInCarSendRate();
    int GetOptimumOnFootSendRate();

    // spawn and class selection
    void SetSpawnInfo(PLAYER_SPAWN_INFO* pSpawn);
    bool Spawn();
    void RequestClass(int iClass);
    void RequestSpawn();
    void HandleClassSelection();
    void HandleClassSelectionOutcome(bool bOutcome);
    void ProcessClassSelection();
    // samp's PrevClass and NextClass, the keys and the spawn screen's buttons
    void SelectPrevClass();
    void SelectNextClass();
    void HandleSpawnScreenButton(int iButton);
    void CloseClassSelection();
    void ReturnToClassSelection()
    {
        m_bWantsAnotherClass = true;
    }
    bool IsInRCMode()
    {
        return m_bInRCMode;
    }

    // chat and commands
    void Say(const char* szText);
    void SendCommand(const char* szCmd);

    // spectating
    void ToggleSpectating(bool bToggle);
    void SpectatePlayer(uint16 wPlayerID);
    void SpectateVehicle(uint16 wVehicleID);
    bool IsSpectating()
    {
        return m_bIsSpectating;
    }
    void ProcessSpectating();

    // misc state used by rpcs and gui
    void SetPlayerColor(uint32 dwColor);
    uint32 GetPlayerColorAsRGBA();
    uint32 GetPlayerColorAsARGB();
    void SetTeam(uint8 byteTeam)
    {
        m_byteTeam = byteTeam;
    }
    uint8 GetTeam()
    {
        return m_byteTeam;
    }
    void ApplySpecialAction(uint8 byteSpecialAction);
    uint8 GetSpecialAction();
    void ProcessSpecialActions();
    bool ProcessUnoccupiedSync(uint16 wVehicleID, CVehicle* pVehicle);
    uint32 m_dwAnimation = 0;
    bool m_bAnimationSent = false;
    void ProcessSurfing();
    void ApplySurfingPhysics();
    CEntity* GetSurfingEntity()
    {
        return m_pSurfingEntity;
    }
    // stops surfing; with pEntity only when surfing that one (it is going away)
    void ClearSurfing(CEntity* pEntity = nullptr);
    // sa-mp's !g_localSkipInitialState: scm events are dropped until this
    bool HasSpawnedOnce()
    {
        return !m_bFirstSpawn;
    }
    bool OnExitVehicle(CVehicle* pVehicle);
    // the local player asks to enter a vehicle, false cancels it (locked, a model with no entry, cuffed...)
    bool OnEnterVehicle(CVehicle* pVehicle, bool bPassenger);
    // sa-mp's first spawn turns every later camera fade off for good, so death goes straight to the respawn
    static bool ms_bCameraFadeDisabled;
    bool OnPedDamage(CPed* pVictim, CEntity* pAttacker, int iWeapon, float fDamage, int iBodyPart);
    void SendBullet(CEntity* pEntity, const CVector& vecOrigin, const CVector& vecTarget, CVector vecOffset);

    // sa-mp's own key bitmask from the pad (KEY_* in the server includes)
    static uint16 GetKeys(uint16* pLR, uint16* pUD);

    PLAYER_SPAWN_INFO m_SpawnInfo;
    bool m_bHasSpawnInfo;
    bool m_bClearedToSpawn;
    bool m_bWaitingForSpawnRequestReply;
    // samp: the spawn screen is up, set by the first ProcessClassSelection
    bool m_bClassSelectionActive;
    bool m_bWantsAnotherClass;
    int m_iSelectedClass;
    uint32 m_dwLastSpawnSelectionTick;
    uint32 m_dwInitialSelectionTick;
    bool m_bIsSpectating;
    uint8 m_byteSpectateMode;
    uint8 m_byteSpectateType; // 0 none, 1 player, 2 vehicle
    uint32 m_dwSpectateID;
    bool m_bSpectateProcessed;
    uint16 m_wLastVehicleID;
    uint16 m_wCurrentVehicleID;
    bool m_bInRCMode;

    // object, vehicle, player, actor id under the camera (0xffff none)
    uint16 GetCameraTarget(int iKind)
    {
        return m_wCameraTarget[iKind];
    }

private:
    bool m_bIsActive;
    bool m_bIsWasted;
    uint8 m_byteTeam;
    uint16 m_wAimedPlayer;
    uint16 m_wAimedActor;
    uint8 m_byteLastInterior;

    ONFOOT_SYNC_DATA m_OnFootData;
    INCAR_SYNC_DATA m_InCarData;
    PASSENGER_SYNC_DATA m_PassengerData;
    TRAILER_SYNC_DATA m_TrailerData;
    AIM_SYNC_DATA m_AimData;

    uint32 m_dwLastSendTick;
    uint32 m_dwLastSendSpecTick;
    uint32 m_dwLastAimSendTick;
    uint32 m_dwLastStatsUpdateTick;
    uint32 m_dwLastWeaponsUpdateTick;
    uint32 m_dwLastHeadUpdate;
    // one tick for every HasDataChanged, as sa-mp
    uint32 m_dwLastChangedDataTick;
    uint8 m_byteLastWeapon[13];
    uint32 m_dwLastAmmo[13];
    uint8 m_byteCurrentWeapon;
    bool m_bPassengerDriveByMode;

    CEntity* m_pSurfingEntity;
    uint16 m_wSurfingID;
    CVector m_vecSurfOffset;

    // last damage state of the vehicle we drive, compared to send DamageVehicle
    uint16 m_wDamageVehicle;
    uint32 m_dwLastPanelDamage;
    uint32 m_dwLastDoorDamage;
    uint8 m_byteLastLightDamage;
    uint8 m_byteLastTireDamage;

    bool HasDataChanged(const void* pNew, void* pOld, int iSize);
    uint8 GetDeathInfo(uint16* pKiller);
    void ProcessPassengerEntry();
    void ProcessVehicleWorldBounds(CVehicle* pVehicle);
    void ProcessOnFootWorldBounds();
    uint8 GetPassengerSeat(CVehicle* pVehicle);

    uint8 m_byteSpecialAction;
    uint32 m_dwPlayerColor;
    bool m_bFirstSpawn;
    uint32 m_dwLastSurfTick;
    uint8 m_byteSurfMode; // 1 vehicle, 2 object
    bool m_bSurfLocked;
    uint32 m_dwSurfContactState;
    uint32 m_dwTrainCamTick;
    uint32 m_dwLastCameraTargetTick;
    uint16 m_wCameraTarget[4];
    uint32 m_dwZoneDisplayTick;
};

// send rates in ms, changed by InitGame
extern int iNetModeNormalOnfootSendRate;
extern int iNetModeNormalIncarSendRate;
extern int iNetModeFiringSendRate;
extern int iNetModeSendMultiplier;
