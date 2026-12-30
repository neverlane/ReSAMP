#pragma once

#include "NetRecords.h"
#include "RPCIDs.h"

#include <PacketEnumerations.h>
#include <RakNetStatistics.h>

#include <memory>
#include <string>
#include <vector>

namespace RakNet
{
class BitStream;
}

// what comes from the server, read out of its bits: the network's thread reads it, the game gets it whole and applies it.
// text the client shows is in utf-8 already, the rest as it came. what a short message leaves out is zero

struct CNetMessage
{
    uint8 nId = 0;            // the call's, or the packet's
    bool bCall = false;
    bool bValid = false;            // false for one whose numbers or lengths make no sense: only the plugins' hook sees it
    // TickCount() when it came, and the server's time of a packet that has one
    uint32 nCame = 0;
    uint32 nTime = 0;
    std::vector<uint8> aData;            // as it came, for the plugins' hook. a byte more than there is, which the readers may touch
    uint32 nBits = 0;

    virtual ~CNetMessage() = default;

    template <class T>
    const T& Get() const;

    // null for an id that isn't known. pData and nBits are the whole packet, or what a call came with
    static std::unique_ptr<CNetMessage> Read(uint8 nId, bool bCall, const uint8* pData, uint32 nBits);
    static bool IsKnownCall(uint8 nId);
    static void SetDL(bool bDL);            // what comes from now on is as 0.3.DL has it, not 0.3.7
};

template <class T>
struct TNetMessage : CNetMessage
{
    T data;
};

template <class T>
const T& CNetMessage::Get() const
{
    return static_cast<const TNetMessage<T>*>(this)->data;
}

struct SObjectMaterial
{
    bool bText = false;
    uint8 nIndex = 0;
    uint32 nColor = 0;            // the text's too
    uint16 nModel = 0;
    std::string txd, texture;
    uint8 nSize = 0, nFontSize = 0, bBold = 0, nAlign = 0;
    uint32 nBackColor = 0;
    std::string font, text;
};

struct SAnimation
{
    std::string library, name;
    float fDelta = 0.0f;
    bool bLoop = false, bLockX = false, bLockY = false, bFreeze = false;
    int32 nTime = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SMenuColumn
{
    std::string header;
    std::vector<std::string> items;
};

struct SPlayerScore
{
    uint16 nPlayer;
    int32 nScore;
    uint32 nPing;
};

struct SPlayerMarker
{
    uint16 nPlayer;
    bool bActive;
    int16 x, y, z;
};

// a call that says it all by its id
struct SEmptyCall
{
    bool Read(RakNet::BitStream&)
    {
        return true;
    }
};

struct SSetPlayerName
{
    static constexpr uint8 ID = RPC_ScrSetPlayerName;
    uint16 nPlayer = 0;
    std::string name;
    uint8 nStatus = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SSetPlayerPosition
{
    static constexpr uint8 ID = RPC_ScrSetPlayerPosition;
    CVector vecPos = CVector(0.0f, 0.0f, 0.0f);

    bool Read(RakNet::BitStream& bs);
};

struct SSetPlayerPositionFindZ
{
    static constexpr uint8 ID = RPC_ScrSetPlayerPositionFindZ;
    CVector vecPos = CVector(0.0f, 0.0f, 0.0f);

    bool Read(RakNet::BitStream& bs);
};

struct SSetPlayerHealth
{
    static constexpr uint8 ID = RPC_ScrSetPlayerHealth;
    float fHealth = 0.0f;

    bool Read(RakNet::BitStream& bs);
};

struct STogglePlayerControllable
{
    static constexpr uint8 ID = RPC_ScrTogglePlayerControllable;
    uint8 bControllable = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SPlaySound
{
    static constexpr uint8 ID = RPC_ScrPlaySound;
    int32 nSound = 0;
    CVector vecPos = CVector(0.0f, 0.0f, 0.0f);

    bool Read(RakNet::BitStream& bs);
};

struct SSetPlayerWorldBounds
{
    static constexpr uint8 ID = RPC_ScrSetPlayerWorldBounds;
    float aBounds[4] = {};            // max x, min x, max y, min y

    bool Read(RakNet::BitStream& bs);
};

struct SGivePlayerMoney
{
    static constexpr uint8 ID = RPC_ScrGivePlayerMoney;
    int32 nAmount = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SSetPlayerFacingAngle
{
    static constexpr uint8 ID = RPC_ScrSetPlayerFacingAngle;
    float fAngle = 0.0f;

    bool Read(RakNet::BitStream& bs);
};

struct SResetPlayerMoney : SEmptyCall
{
    static constexpr uint8 ID = RPC_ScrResetPlayerMoney;
};

struct SResetPlayerWeapons : SEmptyCall
{
    static constexpr uint8 ID = RPC_ScrResetPlayerWeapons;
};

struct SGivePlayerWeapon
{
    static constexpr uint8 ID = RPC_ScrGivePlayerWeapon;
    int32 nWeapon = 0, nAmmo = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SSetVehicleParamsEx
{
    static constexpr uint8 ID = RPC_ScrSetVehicleParamsEx;
    uint16 nVehicle = 0;
    uint8 aParams[16] = {};            // engine, lights, alarm, doors, bonnet, boot, objective, the doors' and windows' own

    bool Read(RakNet::BitStream& bs);
};

struct SEnterVehicle
{
    static constexpr uint8 ID = RPC_EnterVehicle;
    uint16 nPlayer = 0, nVehicle = 0;
    uint8 bPassenger = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SEnterEditObject : SEmptyCall
{
    static constexpr uint8 ID = RPC_EnterEditObject;
};

struct SCancelEdit : SEmptyCall
{
    static constexpr uint8 ID = RPC_ScrCancelEdit;
};

struct SSetPlayerTime
{
    static constexpr uint8 ID = RPC_ScrSetPlayerTime;
    uint8 nHour = 0, nMinute = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SToggleClock
{
    static constexpr uint8 ID = RPC_ScrToggleClock;
    uint8 bEnabled = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SWorldPlayerAdd
{
    static constexpr uint8 ID = RPC_ScrWorldPlayerAdd;
    uint16 nPlayer = 0;
    uint8 nTeam = 0;
    int32 nSkin = 0;
    int32 nCustomSkin = 0;            // 0.3.DL's, 0 for none. nSkin is the one it's made from
    CVector vecPos = CVector(0.0f, 0.0f, 0.0f);
    float fRotation = 0.0f;
    uint32 nColor = 0;
    uint8 nFightingStyle = 0;
    uint16 aSkills[11] = {};

    bool Read(RakNet::BitStream& bs);
};

struct SSetPlayerShopName
{
    static constexpr uint8 ID = RPC_ScrSetPlayerShopName;
    char aName[33] = {};

    bool Read(RakNet::BitStream& bs);
};

struct SSetPlayerSkillLevel
{
    static constexpr uint8 ID = RPC_ScrSetPlayerSkillLevel;
    uint16 nPlayer = 0;
    int32 nSkill = 0;
    uint16 nLevel = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SSetPlayerDrunkLevel
{
    static constexpr uint8 ID = RPC_ScrSetPlayerDrunkLevel;
    uint32 nLevel = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SCreate3DTextLabel
{
    static constexpr uint8 ID = RPC_ScrCreate3DTextLabel;
    uint16 nLabel = 0;
    uint32 nColor = 0;
    CVector vecPos = CVector(0.0f, 0.0f, 0.0f);
    float fDistance = 0.0f;
    uint8 bLineOfSight = 0;
    uint16 nPlayer = 0, nVehicle = 0;
    std::string text;

    bool Read(RakNet::BitStream& bs);
};

struct SDisableCheckpoint : SEmptyCall
{
    static constexpr uint8 ID = RPC_ScrDisableCheckpoint;
};

struct SSetRaceCheckpoint
{
    static constexpr uint8 ID = RPC_ScrSetRaceCheckpoint;
    uint8 nType = 0;
    CVector vecPos = CVector(0.0f, 0.0f, 0.0f), vecNext = CVector(0.0f, 0.0f, 0.0f);
    float fSize = 0.0f;

    bool Read(RakNet::BitStream& bs);
};

struct SDisableRaceCheckpoint : SEmptyCall
{
    static constexpr uint8 ID = RPC_ScrDisableRaceCheckpoint;
};

struct SGamemodeRestart : SEmptyCall
{
    static constexpr uint8 ID = RPC_ScrGamemodeRestart;
};

struct SPlayAudioStream
{
    static constexpr uint8 ID = RPC_ScrPlayAudioStream;
    std::string url;
    CVector vecPos = CVector(0.0f, 0.0f, 0.0f);
    float fRadius = 0.0f;
    uint8 bUsePos = 0;            // a whole byte on the wire (sa-mp's ReadBits 8), not a bool bit

    bool Read(RakNet::BitStream& bs);
};

struct SStopAudioStream : SEmptyCall
{
    static constexpr uint8 ID = RPC_ScrStopAudioStream;
};

struct SRemoveBuildingForPlayer
{
    static constexpr uint8 ID = RPC_ScrRemoveBuildingForPlayer;
    int32 nModel = 0;
    CVector vecPos = CVector(0.0f, 0.0f, 0.0f);
    float fRadius = 0.0f;

    bool Read(RakNet::BitStream& bs);
};

struct SCreateObject
{
    static constexpr uint8 ID = RPC_ScrCreateObject;
    uint16 nObject = 0;
    int32 nModel = 0;
    CVector vecPos = CVector(0.0f, 0.0f, 0.0f), vecRot = CVector(0.0f, 0.0f, 0.0f);
    float fDrawDistance = 0.0f;
    uint8 bNoCameraCol = 0;
    uint16 nAttachVehicle = 0, nAttachObject = 0;
    CVector vecAttachOffset = CVector(0.0f, 0.0f, 0.0f), vecAttachRot = CVector(0.0f, 0.0f, 0.0f);
    uint8 bSyncRotation = 0;
    std::vector<SObjectMaterial> materials;

    bool Read(RakNet::BitStream& bs);
};

struct SSetObjectPosition
{
    static constexpr uint8 ID = RPC_ScrSetObjectPosition;
    uint16 nObject = 0;
    CVector vecPos = CVector(0.0f, 0.0f, 0.0f);

    bool Read(RakNet::BitStream& bs);
};

struct SSetObjectRotation
{
    static constexpr uint8 ID = RPC_ScrSetObjectRotation;
    uint16 nObject = 0;
    CVector vecRot = CVector(0.0f, 0.0f, 0.0f);

    bool Read(RakNet::BitStream& bs);
};

struct SDestroyObject
{
    static constexpr uint8 ID = RPC_ScrDestroyObject;
    uint16 nObject = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SDeathMessage
{
    static constexpr uint8 ID = RPC_ScrDeathMessage;
    uint16 nKiller = 0, nVictim = 0;
    uint8 nWeapon = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SSetPlayerMapIcon
{
    static constexpr uint8 ID = RPC_ScrSetPlayerMapIcon;
    uint8 nIndex = 0;
    CVector vecPos = CVector(0.0f, 0.0f, 0.0f);
    uint8 nIcon = 0;
    uint32 nColor = 0;
    uint8 nStyle = 0;

    bool Read(RakNet::BitStream& bs);
};

// a vehicle's upgrade is taken off
struct SMoveVehicleComponent
{
    static constexpr uint8 ID = RPC_ScrMoveVehicleComponent;
    uint16 nVehicle = 0, nComponent = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SDestroy3DTextLabel
{
    static constexpr uint8 ID = RPC_ScrDestroy3DTextLabel;
    uint16 nLabel = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SChatBubble
{
    static constexpr uint8 ID = RPC_ScrChatBubble;
    uint16 nPlayer = 0;
    uint32 nColor = 0;
    float fDistance = 0.0f;
    int32 nDuration = 0;
    std::string text;

    bool Read(RakNet::BitStream& bs);
};

struct SSetIngameTimer
{
    static constexpr uint8 ID = RPC_ScrSetIngameTimer;
    uint32 nTime = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SShowDialog
{
    static constexpr uint8 ID = RPC_ScrShowDialog;
    int16 nDialog = 0;
    uint8 nStyle = 0;
    std::string caption, button1, button2, info;

    bool Read(RakNet::BitStream& bs);
};

struct SDestroyPickup
{
    static constexpr uint8 ID = RPC_ScrDestroyPickup;
    int32 nPickup = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SDestroyWeaponPickupEx : SEmptyCall
{
    static constexpr uint8 ID = RPC_ScrDestroyWeaponPickupEx;
};

struct SLinkVehicleToInterior
{
    static constexpr uint8 ID = RPC_ScrLinkVehicleToInterior;
    uint16 nVehicle = 0;
    uint8 nInterior = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SSetPlayerArmor
{
    static constexpr uint8 ID = RPC_ScrSetPlayerArmor;
    float fArmour = 0.0f;

    bool Read(RakNet::BitStream& bs);
};

struct SSetPlayerArmedWeapon
{
    static constexpr uint8 ID = RPC_ScrSetPlayerArmedWeapon;
    int32 nWeapon = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SSetSpawnInfo
{
    static constexpr uint8 ID = RPC_ScrSetSpawnInfo;
    PLAYER_SPAWN_INFO spawn = {};
    int32 nCustomSkin = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SSetPlayerTeam
{
    static constexpr uint8 ID = RPC_ScrSetPlayerTeam;
    uint16 nPlayer = 0;
    uint8 nTeam = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SPutPlayerInVehicle
{
    static constexpr uint8 ID = RPC_ScrPutPlayerInVehicle;
    uint16 nVehicle = 0;
    uint8 nSeat = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SRemovePlayerFromVehicle : SEmptyCall
{
    static constexpr uint8 ID = RPC_ScrRemovePlayerFromVehicle;
};

struct SSetPlayerColor
{
    static constexpr uint8 ID = RPC_ScrSetPlayerColor;
    uint16 nPlayer = 0;
    uint32 nColor = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SDisplayGametext
{
    static constexpr uint8 ID = RPC_ScrDisplayGametext;
    int32 nStyle = 0, nTime = 0;
    std::string text;

    bool Read(RakNet::BitStream& bs);
};

struct SForceClassSelection : SEmptyCall
{
    static constexpr uint8 ID = RPC_ScrForceClassSelection;
};

struct SAttachObjectToPlayer
{
    static constexpr uint8 ID = RPC_ScrAttachObjectToPlayer;
    uint16 nObject = 0, nPlayer = 0;
    CVector vecOffset = CVector(0.0f, 0.0f, 0.0f), vecRot = CVector(0.0f, 0.0f, 0.0f);

    bool Read(RakNet::BitStream& bs);
};

struct SInitMenu
{
    static constexpr uint8 ID = RPC_ScrInitMenu;
    uint8 nMenu = 0;
    std::string title;
    float fX = 0.0f, fY = 0.0f;
    float fColumn1Width = 0.0f, fColumn2Width = 0.0f;
    MENU_INT interaction = {};
    std::vector<SMenuColumn> columns;

    bool Read(RakNet::BitStream& bs);
};

struct SShowMenu
{
    static constexpr uint8 ID = RPC_ScrShowMenu;
    uint8 nMenu = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SHideMenu
{
    static constexpr uint8 ID = RPC_ScrHideMenu;
    uint8 nMenu = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SCreateExplosion
{
    static constexpr uint8 ID = RPC_ScrCreateExplosion;
    CVector vecPos = CVector(0.0f, 0.0f, 0.0f);
    int32 nType = 0;
    float fRadius = 0.0f;

    bool Read(RakNet::BitStream& bs);
};

struct SShowPlayerNametag
{
    static constexpr uint8 ID = RPC_ScrShowPlayerNametagForPlayer;
    uint16 nPlayer = 0;
    uint8 bShow = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SAttachCameraToObject
{
    static constexpr uint8 ID = RPC_ScrAttachCameraToObject;
    uint16 nObject = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SInterpolateCamera
{
    static constexpr uint8 ID = RPC_ScrInterpolateCamera;
    bool bMove = false;            // else it's what the camera looks at
    CVector vecFrom = CVector(0.0f, 0.0f, 0.0f), vecTo = CVector(0.0f, 0.0f, 0.0f);
    int32 nTime = 0;
    uint8 nMode = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SClickTextDraw
{
    static constexpr uint8 ID = RPC_ClickTextDraw;
    bool bEnable = false;
    uint32 nColor = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SSetObjectMaterial
{
    static constexpr uint8 ID = RPC_ScrSetObjectMaterial;
    uint16 nObject = 0;
    std::vector<SObjectMaterial> materials;            // one, none if it's no use

    bool Read(RakNet::BitStream& bs);
};

struct SGangZoneStopFlash
{
    static constexpr uint8 ID = RPC_ScrGangZoneStopFlash;
    uint16 nZone = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SApplyAnimation
{
    static constexpr uint8 ID = RPC_ScrApplyAnimation;
    uint16 nPlayer = 0;
    SAnimation animation = {};

    bool Read(RakNet::BitStream& bs);
};

struct SClearAnimations
{
    static constexpr uint8 ID = RPC_ScrClearAnimations;
    uint16 nPlayer = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SSetPlayerSpecialAction
{
    static constexpr uint8 ID = RPC_ScrSetPlayerSpecialAction;
    uint8 nAction = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SSetPlayerFightingStyle
{
    static constexpr uint8 ID = RPC_ScrSetPlayerFightingStyle;
    uint16 nPlayer = 0;
    uint8 nStyle = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SSetPlayerVelocity
{
    static constexpr uint8 ID = RPC_ScrSetPlayerVelocity;
    CVector vecSpeed = CVector(0.0f, 0.0f, 0.0f);

    bool Read(RakNet::BitStream& bs);
};

struct SSetVehicleVelocity
{
    static constexpr uint8 ID = RPC_ScrSetVehicleVelocity;
    uint8 bTurn = 0;
    CVector vecSpeed = CVector(0.0f, 0.0f, 0.0f);

    bool Read(RakNet::BitStream& bs);
};

struct SSetPlayerDrunkVisuals
{
    static constexpr uint8 ID = RPC_ScrSetPlayerDrunkVisuals;
    uint32 nVisuals = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SClientMessage
{
    static constexpr uint8 ID = RPC_ScrClientMessage;
    uint32 nColor = 0;
    std::string text;

    bool Read(RakNet::BitStream& bs);
};

struct SSetWorldTime
{
    static constexpr uint8 ID = RPC_ScrSetWorldTime;
    uint8 nHour = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SCreatePickup
{
    static constexpr uint8 ID = RPC_ScrCreatePickup;
    int32 nPickup = 0;
    PICKUP pickup = {};

    bool Read(RakNet::BitStream& bs);
};

// a vehicle's paintjob, component or colours, or its driver at a mod shop's door
struct SScmEvent
{
    static constexpr uint8 ID = RPC_ScmEvent;
    uint16 nPlayer = 0;
    uint32 nEvent = 0, nVehicle = 0, nParam1 = 0, nParam2 = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SSetVehicleTires
{
    static constexpr uint8 ID = RPC_ScrSetVehicleTires;
    uint16 nVehicle = 0;
    uint8 nTires = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SMoveObject
{
    static constexpr uint8 ID = RPC_ScrMoveObject;
    uint16 nObject = 0;
    CVector vecOrigin = CVector(0.0f, 0.0f, 0.0f), vecTarget = CVector(0.0f, 0.0f, 0.0f);
    float fSpeed = 0.0f;
    CVector vecRot = CVector(0.0f, 0.0f, 0.0f);

    bool Read(RakNet::BitStream& bs);
};

struct SChat
{
    static constexpr uint8 ID = RPC_Chat;
    uint16 nPlayer = 0;
    std::string text;

    bool Read(RakNet::BitStream& bs);
};

struct SServerStatistics
{
    static constexpr uint8 ID = RPC_SrvNetStats;
    RakNetStatisticsStruct statistics = {};

    bool Read(RakNet::BitStream& bs);
};

struct SClientCheck
{
    static constexpr uint8 ID = RPC_ClientCheck;
    uint8 nType = 0;
    uint32 nArg = 0;
    uint16 nOffset = 0, nLength = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SEnableStuntBonus
{
    static constexpr uint8 ID = RPC_ScrEnableStuntBonusForPlayer;
    bool bEnable = false;

    bool Read(RakNet::BitStream& bs);
};

struct STextDrawSetString
{
    static constexpr uint8 ID = RPC_ScrTextDrawSetString;
    uint16 nTextDraw = 0;
    std::string text;

    bool Read(RakNet::BitStream& bs);
};

struct SDamageVehicle
{
    static constexpr uint8 ID = RPC_DamageVehicle;
    uint16 nVehicle = 0;
    uint32 nPanels = 0, nDoors = 0;
    uint8 nLights = 0, nTires = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SSetCheckpoint
{
    static constexpr uint8 ID = RPC_ScrSetCheckpoint;
    CVector vecPos = CVector(0.0f, 0.0f, 0.0f);
    float fSize = 0.0f;

    bool Read(RakNet::BitStream& bs);
};

struct SGangZoneCreate
{
    static constexpr uint8 ID = RPC_ScrGangZoneCreate;
    uint16 nZone = 0;
    float fMinX = 0.0f, fMinY = 0.0f, fMaxX = 0.0f, fMaxY = 0.0f;
    uint32 nColor = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SSetPlayerWidescreen
{
    static constexpr uint8 ID = RPC_ScrSetPlayerWidescreen;
    uint8 bOn = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SPlayCrimeReport
{
    static constexpr uint8 ID = RPC_ScrPlayCrimeReport;
    uint16 nSuspect = 0;
    uint32 bInVehicle = 0;            // read as 4 bytes
    int32 nVehicleModel = 0;
    uint32 nVehicleColor = 0, nCrime = 0;
    CVector vecPos = CVector(0.0f, 0.0f, 0.0f);

    bool Read(RakNet::BitStream& bs);
};

struct SSetPlayerAttachedObject
{
    static constexpr uint8 ID = RPC_ScrSetPlayerAttachedObject;
    uint16 nPlayer = 0;
    int32 nIndex = 0;
    bool bCreate = false;            // else it's taken off
    NET_ATTACHED_OBJECT object = {};

    bool Read(RakNet::BitStream& bs);
};

struct SEditAttachedObject
{
    static constexpr uint8 ID = RPC_EditAttachedObject;
    int32 nIndex = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SEditObject
{
    static constexpr uint8 ID = RPC_EditObject;
    bool bPlayerObject = false;
    uint16 nObject = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SGangZoneDestroy
{
    static constexpr uint8 ID = RPC_ScrGangZoneDestroy;
    uint16 nZone = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SGangZoneFlash
{
    static constexpr uint8 ID = RPC_ScrGangZoneFlash;
    uint16 nZone = 0;
    uint32 nColor = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SStopObject
{
    static constexpr uint8 ID = RPC_ScrStopObject;
    uint16 nObject = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SSetNumberPlate
{
    static constexpr uint8 ID = RPC_ScrSetNumberPlate;
    uint16 nVehicle = 0;
    std::string plate;

    bool Read(RakNet::BitStream& bs);
};

struct STogglePlayerSpectating
{
    static constexpr uint8 ID = RPC_ScrTogglePlayerSpectating;
    uint32 bToggle = 0;            // read as 4 bytes

    bool Read(RakNet::BitStream& bs);
};

struct SNop125 : SEmptyCall
{
    static constexpr uint8 ID = RPC_Nop125;
};

struct SSpectatePlayer
{
    static constexpr uint8 ID = RPC_ScrPlayerSpectatePlayer;
    uint16 nPlayer = 0;
    uint8 nMode = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SSpectateVehicle
{
    static constexpr uint8 ID = RPC_ScrPlayerSpectateVehicle;
    uint16 nVehicle = 0;
    uint8 nMode = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SRequestClassReply
{
    static constexpr uint8 ID = RPC_RequestClass;
    uint8 nOutcome = 0;
    PLAYER_SPAWN_INFO spawn = {};
    int32 nCustomSkin = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SRequestSpawnReply
{
    static constexpr uint8 ID = RPC_RequestSpawn;
    uint8 nOutcome = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SConnectionRejected
{
    static constexpr uint8 ID = RPC_ConnectionRejected;
    uint8 nReason = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SSetPlayerWantedLevel
{
    static constexpr uint8 ID = RPC_ScrSetPlayerWantedLevel;
    uint8 nLevel = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SShowTextDraw
{
    static constexpr uint8 ID = RPC_ScrShowTextDraw;
    uint16 nTextDraw = 0;
    TEXT_DRAW_TRANSMIT format = {};
    uint16 nLength = 0;            // one too long comes without its text
    std::string text;

    bool Read(RakNet::BitStream& bs);
};

struct SHideTextDraw
{
    static constexpr uint8 ID = RPC_ScrHideTextDrawForPlayer;
    uint16 nTextDraw = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SServerJoin
{
    static constexpr uint8 ID = RPC_ScrServerJoin;
    uint16 nPlayer = 0;
    uint32 nColor = 0;
    uint8 bNPC = 0;
    std::string name;

    bool Read(RakNet::BitStream& bs);
};

struct SServerQuit
{
    static constexpr uint8 ID = RPC_ScrServerQuit;
    uint16 nPlayer = 0;
    uint8 nReason = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SInitGame
{
    static constexpr uint8 ID = RPC_ScrInitGame;
    bool bZoneNames = false, bUseCJWalk = false;
    bool bAllowWeapons = false, bLimitGlobalChatRadius = false;            // sent, but the client has no use for these
    float fGlobalChatRadius = 0.0f;
    bool bStuntBonus = false;
    float fNameTagDrawDistance = 0.0f;
    bool bDisableEnterExits = false, bNameTagLOS = false, bManualVehicleEngineAndLight = false;
    int32 nSpawnsAvailable = 0;
    uint16 nPlayer = 0;
    bool bShowNameTags = false;
    int32 nShowPlayerMarkers = 0;
    uint8 nHour = 0, nWeather = 0;
    float fGravity = 0.0f;
    bool bLanMode = false;
    int32 nDeathDropMoney = 0;
    bool bInstagib = false;
    int32 nOnfootSendRate = 0, nIncarSendRate = 0, nFiringSendRate = 0, nSendMultiplier = 0, nLagCompensation = 0;
    std::string hostName;
    uint8 aVehicleModels[212] = {};
    uint32 bVehicleFriendlyFire = 0;            // read as 4 bytes

    bool Read(RakNet::BitStream& bs);
};

struct SRemovePlayerMapIcon
{
    static constexpr uint8 ID = RPC_ScrRemovePlayerMapIcon;
    uint8 nIndex = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SSetPlayerAmmo
{
    static constexpr uint8 ID = RPC_ScrSetPlayerAmmo;
    uint8 nWeapon = 0;
    uint16 nAmmo = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SSetGravity
{
    static constexpr uint8 ID = RPC_ScrSetGravity;
    float fGravity = 0.0f;

    bool Read(RakNet::BitStream& bs);
};

struct SSetVehicleHealth
{
    static constexpr uint8 ID = RPC_ScrSetVehicleHealth;
    uint16 nVehicle = 0;
    float fHealth = 0.0f;

    bool Read(RakNet::BitStream& bs);
};

struct SAttachTrailer
{
    static constexpr uint8 ID = RPC_ScrAttachTrailerToVehicle;
    uint16 nTrailer = 0, nVehicle = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SDetachTrailer
{
    static constexpr uint8 ID = RPC_ScrDetachTrailerFromVehicle;
    uint16 nVehicle = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SSetPlayerDrunkHandling
{
    static constexpr uint8 ID = RPC_ScrSetPlayerDrunkHandling;
    uint32 nHandling = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SDestroyWeaponPickup
{
    static constexpr uint8 ID = RPC_ScrDestroyWeaponPickup;
    uint8 nOwner = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SSetWeather
{
    static constexpr uint8 ID = RPC_ScrSetWeather;
    uint8 nWeather = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SSetPlayerSkin
{
    static constexpr uint8 ID = RPC_ScrSetPlayerSkin;
    uint32 nPlayer = 0;            // sa-mp compares the whole dword with the local id
    int32 nModel = 0;
    int32 nCustomSkin = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SExitVehicle
{
    static constexpr uint8 ID = RPC_ExitVehicle;
    uint16 nPlayer = 0, nVehicle = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SScoresPings
{
    static constexpr uint8 ID = RPC_UpdateScoresPingsIPs;
    std::vector<SPlayerScore> players;

    bool Read(RakNet::BitStream& bs);
};

struct SSetPlayerInterior
{
    static constexpr uint8 ID = RPC_ScrSetPlayerInterior;
    uint8 nInterior = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SSetPlayerCameraPosition
{
    static constexpr uint8 ID = RPC_ScrSetPlayerCameraPosition;
    CVector vecPos = CVector(0.0f, 0.0f, 0.0f);

    bool Read(RakNet::BitStream& bs);
};

struct SSetPlayerCameraLookAt
{
    static constexpr uint8 ID = RPC_ScrSetPlayerCameraLookAt;
    CVector vecPos = CVector(0.0f, 0.0f, 0.0f);
    uint8 nStyle = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SSetVehiclePosition
{
    static constexpr uint8 ID = RPC_ScrSetVehiclePosition;
    uint16 nVehicle = 0;
    CVector vecPos = CVector(0.0f, 0.0f, 0.0f);

    bool Read(RakNet::BitStream& bs);
};

struct SSetVehicleZAngle
{
    static constexpr uint8 ID = RPC_ScrSetVehicleZAngle;
    uint16 nVehicle = 0;
    float fAngle = 0.0f;

    bool Read(RakNet::BitStream& bs);
};

struct SSetVehicleParams
{
    static constexpr uint8 ID = RPC_ScrSetVehicleParamsForPlayer;
    uint16 nVehicle = 0;
    uint8 bObjective = 0, bDoorsLocked = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SSetCameraBehindPlayer : SEmptyCall
{
    static constexpr uint8 ID = RPC_ScrSetCameraBehindPlayer;
};

struct SWorldPlayerRemove
{
    static constexpr uint8 ID = RPC_ScrWorldPlayerRemove;
    uint16 nPlayer = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SWorldVehicleAdd
{
    static constexpr uint8 ID = RPC_ScrWorldVehicleAdd;
    NEW_VEHICLE vehicle = {};

    bool Read(RakNet::BitStream& bs);
};

struct SWorldVehicleRemove
{
    static constexpr uint8 ID = RPC_ScrWorldVehicleRemove;
    uint16 nVehicle = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SWorldPlayerDeath
{
    static constexpr uint8 ID = RPC_ScrWorldPlayerDeath;
    uint16 nPlayer = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SDisableVehicleCollisions
{
    static constexpr uint8 ID = RPC_ScrDisableVehicleCollisions;
    bool bDisable = false;

    bool Read(RakNet::BitStream& bs);
};

struct SStopObjectCameraCollision
{
    static constexpr uint8 ID = RPC_ScrStopObjectCameraCollision;
    uint16 nObject = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SUpdateCameraTarget
{
    static constexpr uint8 ID = RPC_ScrUpdateCameraTarget;
    bool bEnabled = false;

    bool Read(RakNet::BitStream& bs);
};

struct SCreateActor
{
    static constexpr uint8 ID = RPC_ScrCreateActor;
    NEW_ACTOR actor = {};
    int32 nCustomSkin = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SDestroyActor
{
    static constexpr uint8 ID = RPC_ScrDestroyActor;
    uint16 nActor = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SSetActorAnimation
{
    static constexpr uint8 ID = RPC_ScrSetActorAnimation;
    uint16 nActor = 0;
    SAnimation animation = {};

    bool Read(RakNet::BitStream& bs);
};

struct SClearActorAnimations
{
    static constexpr uint8 ID = RPC_ScrClearActorAnimations;
    uint16 nActor = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SSetActorRotation
{
    static constexpr uint8 ID = RPC_ScrSetActorRotation;
    uint16 nActor = 0;
    float fAngle = 0.0f;

    bool Read(RakNet::BitStream& bs);
};

struct SSetActorPosition
{
    static constexpr uint8 ID = RPC_ScrSetActorPosition;
    uint16 nActor = 0;
    CVector vecPos = CVector(0.0f, 0.0f, 0.0f);

    bool Read(RakNet::BitStream& bs);
};

struct SSetActorHealth
{
    static constexpr uint8 ID = RPC_ScrSetActorHealth;
    uint16 nActor = 0;
    float fHealth = 0.0f;

    bool Read(RakNet::BitStream& bs);
};

// nothing in 0.3.7's client needs it
struct SSetPlayerVirtualWorld
{
    static constexpr uint8 ID = RPC_ScrSetPlayerVirtualWorld;
    int32 nWorld = 0;

    bool Read(RakNet::BitStream& bs);
};

// 0.3.DL: the server's own models, from here to SModelsFinished
struct SModelInfo
{
    static constexpr uint8 ID = RPC_ScrModelInfo;
    uint32 nIndex = 0, nCount = 0;
    uint8 nType = 0;             // MODEL_SKIN or MODEL_OBJECT
    int32 nWorld = 0;            // an object's virtual world, -1 for all
    int32 nBaseModel = 0, nModel = 0;
    uint32 nDffCrc = 0, nTxdCrc = 0;
    uint32 nDffSize = 0, nTxdSize = 0;
    uint8 nHourOn = 0, nHourOff = 0;

    enum
    {
        MODEL_SKIN = 1,
        MODEL_OBJECT = 2,
    };

    bool Read(RakNet::BitStream& bs);
};

struct SRemoveModel
{
    static constexpr uint8 ID = RPC_ScrCustomModelsReset;
    uint32 nIndex = 0;            // the rest is what its SModelInfo had

    bool Read(RakNet::BitStream& bs);
};

// the answers to CNetSend::RequestModelFile
struct SModelFile
{
    static constexpr uint8 ID = RPC_ScrModelFile;
    static constexpr int32 MAX_CHUNK = 4096;

    enum
    {
        TRANSFER_ERROR = 0,
        TRANSFER_CHUNK = 1,
        TRANSFER_END = 2,
        TRANSFER_BEGIN = 5,            // chunks come next
        TRANSFER_URL = 6,              // or it's to be taken from there
    };
    enum
    {
        FILE_DFF = 1,
        FILE_TXD = 2,
    };

    uint8 nStatus = 0;
    // TRANSFER_BEGIN and TRANSFER_URL
    uint8 nType = 0;            // FILE_DFF or FILE_TXD
    uint32 nCrc = 0;
    std::string url;
    // TRANSFER_CHUNK: a piece of a block packed with lzma, bLastPiece says it's all there
    bool bLastPiece = false;
    uint32 nUnpackedSize = 0;            // the block's
    std::vector<uint8> aChunk;

    bool Read(RakNet::BitStream& bs);
};

// the server got CNetSend::ModelsFinished
struct SModelsFinished : SEmptyCall
{
    static constexpr uint8 ID = RPC_ScrFinishedDownloading;
};

struct SAuthKey
{
    static constexpr uint8 ID = ID_NET_AUTH_KEY;
    std::string challenge;

    bool Read(RakNet::BitStream& bs);
};

struct SConnectionAccepted
{
    static constexpr uint8 ID = ID_CONNECTION_REQUEST_ACCEPTED;
    uint32 nAddress = 0;
    uint16 nPort = 0, nPlayer = 0;
    uint32 nChallenge = 0;

    bool Read(RakNet::BitStream& bs);
};

struct SVehicleSync
{
    static constexpr uint8 ID = ID_NET_VEHICLE_SYNC;
    uint16 nPlayer = 0;
    INCAR_SYNC_DATA sync = {};

    bool Read(RakNet::BitStream& bs);
};

struct SAimSync
{
    static constexpr uint8 ID = ID_NET_AIM_SYNC;
    uint16 nPlayer = 0;
    AIM_SYNC_DATA sync = {};

    bool Read(RakNet::BitStream& bs);
};

struct SBulletSync
{
    static constexpr uint8 ID = ID_NET_BULLET_SYNC;
    uint16 nPlayer = 0;
    BULLET_SYNC_DATA sync = {};

    bool Read(RakNet::BitStream& bs);
};

struct SPlayerSync
{
    static constexpr uint8 ID = ID_NET_PLAYER_SYNC;
    uint16 nPlayer = 0;
    ONFOOT_SYNC_DATA sync = {};

    bool Read(RakNet::BitStream& bs);
};

struct SMarkersSync
{
    static constexpr uint8 ID = ID_NET_MARKERS_SYNC;
    std::vector<SPlayerMarker> markers;

    bool Read(RakNet::BitStream& bs);
};

struct SUnoccupiedSync
{
    static constexpr uint8 ID = ID_NET_UNOCCUPIED_SYNC;
    uint16 nPlayer = 0;
    UNOCCUPIED_SYNC_DATA sync = {};

    bool Read(RakNet::BitStream& bs);
};

struct STrailerSync
{
    static constexpr uint8 ID = ID_NET_TRAILER_SYNC;
    uint16 nPlayer = 0;
    TRAILER_SYNC_DATA sync = {};

    bool Read(RakNet::BitStream& bs);
};

struct SPassengerSync
{
    static constexpr uint8 ID = ID_NET_PASSENGER_SYNC;
    uint16 nPlayer = 0;
    PASSENGER_SYNC_DATA sync = {};

    bool Read(RakNet::BitStream& bs);
};
