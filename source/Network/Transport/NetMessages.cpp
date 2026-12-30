#include "NetMessages.h"

#include "../../Core/Charset.h"
#include "../../Core/Timer.h"

#include <BitStream.h>
#include <StringCompressor.h>
#include <atomic>

#include <math.h>
#include <stddef.h>
#include <string.h>

// the network's thread reads by it
static std::atomic<bool> s_bDL;

// one after another, a CVector as its three floats
template <class T>
static void ReadOne(RakNet::BitStream& bs, T& value)
{
    bs.Read(value);
}

static void ReadOne(RakNet::BitStream& bs, CVector& value)
{
    bs.Read(value.x);
    bs.Read(value.y);
    bs.Read(value.z);
}

template <class... T>
static void ReadAll(RakNet::BitStream& bs, T&... values)
{
    (ReadOne(bs, values), ...);
}

// nLength bytes, up to the first zero
static void ReadChars(RakNet::BitStream& bs, std::string& text, int nLength)
{
    std::vector<char> aText(nLength + 1);
    if (nLength > 0)
        bs.Read(aText.data(), nLength);
    aText[nLength] = 0;
    text = aText.data();
}

// with its length in a byte before it; false for a longer one than nMost
static bool ReadText(RakNet::BitStream& bs, std::string& text, int nMost = 255)
{
    uint8 nLength = 0;
    bs.Read(nLength);
    if (nLength > nMost)
        return false;
    ReadChars(bs, text, nLength);
    return true;
}

// a compressed one, nSize with its zero
static std::string ReadPackedText(RakNet::BitStream& bs, int nSize)
{
    std::vector<char> aText(nSize + 1);
    StringCompressor::Instance()->DecodeString(aText.data(), nSize, &bs);
    return aText.data();
}

// the client's text is utf-8, the server's in its charset
static std::string ToUtf8(const std::string& text)
{
    std::vector<char> aText(text.size() * UTF8_MAX_CHAR + 1);
    ServerToUtf8(text.c_str(), aText.data(), aText.size());
    return aText.data();
}

// sa-mp 0.3.7's packed quaternion, w is what's left to a length of 1
static void ReadNormQuat(RakNet::BitStream& bs, CGameQuaternion& quat)
{
    bool bW = false, bX = false, bY = false, bZ = false;
    uint16 x = 0, y = 0, z = 0;
    ReadAll(bs, bW, bX, bY, bZ, x, y, z);
    quat.x = (float)(x * (1.0 / 65535.0));
    quat.y = (float)(y * (1.0 / 65535.0));
    quat.z = (float)(z * (1.0 / 65535.0));
    if (bX)
        quat.x = -quat.x;
    if (bY)
        quat.y = -quat.y;
    if (bZ)
        quat.z = -quat.z;
    double fRest = 1.0 - (double)quat.x * quat.x - (double)quat.y * quat.y - (double)quat.z * quat.z;
    if (fRest < 0.0)
        fRest = 0.0;
    quat.w = (float)sqrt(fRest);
    if (bW)
        quat.w = -quat.w;
}

static void ReadPackedVector(RakNet::BitStream& bs, CVector& vec)
{
    float fMagnitude = 0.0f;
    bs.Read(fMagnitude);
    // negated compare so a nan magnitude also reads as zero
    if (!(fMagnitude > 0.00001f))
    {
        vec.x = vec.y = vec.z = 0.0f;
        return;
    }
    uint16 x = 0, y = 0, z = 0;
    ReadAll(bs, x, y, z);
    vec.x = ((float)x * (1.0f / 32767.5f) - 1.0f) * fMagnitude;
    vec.y = ((float)y * (1.0f / 32767.5f) - 1.0f) * fMagnitude;
    vec.z = ((float)z * (1.0f / 32767.5f) - 1.0f) * fMagnitude;
}

static void ReadHealthArmour(RakNet::BitStream& bs, uint8& nHealth, uint8& nArmour)
{
    uint8 nBoth = 0;
    bs.Read(nBoth);
    const uint8 a = nBoth & 15, h = nBoth >> 4;
    nArmour = a == 15 ? 100 : a * 7;
    nHealth = h == 15 ? 100 : h * 7;
}

// added if it can be used
static void ReadMaterial(RakNet::BitStream& bs, std::vector<SObjectMaterial>& materials)
{
    SObjectMaterial material;
    uint8 nType = 0;
    bs.Read(nType);
    if (nType == 1)
    {
        ReadAll(bs, material.nIndex, material.nModel);
        ReadText(bs, material.txd);
        ReadText(bs, material.texture);
        bs.Read(material.nColor);
        if (material.txd.size() < 32 && material.texture.size() < 32)
            materials.push_back(std::move(material));
    }
    else if (nType == 2)
    {
        material.bText = true;
        ReadAll(bs, material.nIndex, material.nSize);
        ReadText(bs, material.font);
        ReadAll(bs, material.nFontSize, material.bBold, material.nColor, material.nBackColor, material.nAlign);
        material.text = ToUtf8(ReadPackedText(bs, 2048));
        // sa-mp drops an empty text
        if (material.font.size() < 32 && !material.text.empty())
            materials.push_back(std::move(material));
    }
}

bool SAnimation::Read(RakNet::BitStream& bs)
{
    ReadText(bs, library);
    ReadText(bs, name);
    ReadAll(bs, fDelta, bLoop, bLockX, bLockY, bFreeze, nTime);
    // sa-mp's GameIsAnimationNameValid
    return IsFinite(fDelta) && !library.empty() && library.size() <= 15 && !name.empty() && name.size() <= 23;
}

// from pFirst up to pEnd as they are
static bool ReadRange(RakNet::BitStream& bs, void* pFirst, void* pEnd)
{
    return bs.Read((char*)pFirst, (int)((char*)pEnd - (char*)pFirst));
}

// the server's struct comes packed, as samp.dll has it, ours is aligned: read in the parts between the gaps
static bool ReadStatistics(RakNet::BitStream& bs, RakNetStatisticsStruct& stats)
{
    return ReadRange(bs, &stats.messageSendBuffer, &stats.acknowlegementsPending + 1) && ReadRange(bs, &stats.acknowlegementBitsSent, &stats.packetsSent + 1) &&
           ReadRange(bs, &stats.encryptionBitsSent, &stats.internalOutputQueueSize + 1) && ReadRange(bs, &stats.bitsPerSecond, &stats.acksPerSecond + 1);
}
static_assert(offsetof(RakNetStatisticsStruct, acknowlegementsPending) + 4 == 0x7C &&
                  offsetof(RakNetStatisticsStruct, packetsSent) + 4 - offsetof(RakNetStatisticsStruct, acknowlegementBitsSent) == 0x34 &&
                  offsetof(RakNetStatisticsStruct, internalOutputQueueSize) + 4 - offsetof(RakNetStatisticsStruct, encryptionBitsSent) == 0x54 &&
                  offsetof(RakNetStatisticsStruct, acksPerSecond) + 4 - offsetof(RakNetStatisticsStruct, bitsPerSecond) == 0x24,
              "the parts of the server's statistics have to be 0x128 bytes together");

bool SSetPlayerName::Read(RakNet::BitStream& bs)
{
    bs.Read(nPlayer);
    if (!ReadText(bs, name, MAX_PLAYER_NAME))
        return false;
    name = ToUtf8(name);
    bs.Read(nStatus);
    return true;
}

bool SSetPlayerPosition::Read(RakNet::BitStream& bs)
{
    ReadAll(bs, vecPos);
    return IsFinite(vecPos);
}

bool SSetPlayerPositionFindZ::Read(RakNet::BitStream& bs)
{
    ReadAll(bs, vecPos);
    return IsFinite(vecPos);
}

bool SSetPlayerHealth::Read(RakNet::BitStream& bs)
{
    bs.Read(fHealth);
    return IsFinite(fHealth);
}

bool STogglePlayerControllable::Read(RakNet::BitStream& bs)
{
    bs.Read(bControllable);
    return true;
}

bool SPlaySound::Read(RakNet::BitStream& bs)
{
    ReadAll(bs, nSound, vecPos);
    return IsFinite(vecPos);
}

bool SSetPlayerWorldBounds::Read(RakNet::BitStream& bs)
{
    for (float& fBound : aBounds)
        bs.Read(fBound);
    return IsFinite(aBounds[0], aBounds[1], aBounds[2], aBounds[3]);
}

bool SGivePlayerMoney::Read(RakNet::BitStream& bs)
{
    bs.Read(nAmount);
    return true;
}

bool SSetPlayerFacingAngle::Read(RakNet::BitStream& bs)
{
    bs.Read(fAngle);
    return IsFinite(fAngle);
}

bool SGivePlayerWeapon::Read(RakNet::BitStream& bs)
{
    ReadAll(bs, nWeapon, nAmmo);
    return true;
}

bool SSetVehicleParamsEx::Read(RakNet::BitStream& bs)
{
    bs.Read(nVehicle);
    bs.Read((char*)aParams, sizeof(aParams));
    return true;
}

bool SEnterVehicle::Read(RakNet::BitStream& bs)
{
    ReadAll(bs, nPlayer, nVehicle, bPassenger);
    return true;
}

bool SSetPlayerTime::Read(RakNet::BitStream& bs)
{
    ReadAll(bs, nHour, nMinute);
    return true;
}

bool SToggleClock::Read(RakNet::BitStream& bs)
{
    bs.Read(bEnabled);
    return true;
}

bool SWorldPlayerAdd::Read(RakNet::BitStream& bs)
{
    ReadAll(bs, nPlayer, nTeam, nSkin);
    if (s_bDL)
        bs.Read(nCustomSkin);
    ReadAll(bs, vecPos, fRotation, nColor, nFightingStyle);
    bs.Read((char*)aSkills, sizeof(aSkills));
    return IsFinite(vecPos, fRotation);
}

bool SSetPlayerShopName::Read(RakNet::BitStream& bs)
{
    bs.Read(aName, 32);
    return true;
}

bool SSetPlayerSkillLevel::Read(RakNet::BitStream& bs)
{
    ReadAll(bs, nPlayer, nSkill, nLevel);
    return true;
}

bool SSetPlayerDrunkLevel::Read(RakNet::BitStream& bs)
{
    bs.Read(nLevel);
    return true;
}

bool SCreate3DTextLabel::Read(RakNet::BitStream& bs)
{
    ReadAll(bs, nLabel, nColor, vecPos, fDistance, bLineOfSight, nPlayer, nVehicle);
    if (!IsFinite(vecPos, fDistance))
        return false;
    text = ToUtf8(ReadPackedText(bs, 2048));
    return nLabel < MAX_LABELS;
}

bool SSetRaceCheckpoint::Read(RakNet::BitStream& bs)
{
    ReadAll(bs, nType, vecPos, vecNext, fSize);
    return IsFinite(vecPos, vecNext, fSize);
}

bool SPlayAudioStream::Read(RakNet::BitStream& bs)
{
    ReadText(bs, url);
    ReadAll(bs, vecPos, fRadius, bUsePos);
    return IsFinite(vecPos, fRadius);
}

bool SRemoveBuildingForPlayer::Read(RakNet::BitStream& bs)
{
    ReadAll(bs, nModel, vecPos, fRadius);
    return IsFinite(vecPos, fRadius);
}

bool SCreateObject::Read(RakNet::BitStream& bs)
{
    uint8 nMaterials = 0;
    ReadAll(bs, nObject, nModel, vecPos, vecRot, fDrawDistance, bNoCameraCol, nAttachVehicle, nAttachObject);
    if (nAttachVehicle != INVALID_VEHICLE_ID || nAttachObject != INVALID_OBJECT_ID)
        ReadAll(bs, vecAttachOffset, vecAttachRot, bSyncRotation);
    bs.Read(nMaterials);
    if (!IsFinite(vecPos, vecRot, fDrawDistance, vecAttachOffset, vecAttachRot))
        return false;
    for (int i = 0; i < nMaterials; i++)
        ReadMaterial(bs, materials);
    return true;
}

bool SSetObjectPosition::Read(RakNet::BitStream& bs)
{
    ReadAll(bs, nObject, vecPos);
    return IsFinite(vecPos);
}

bool SSetObjectRotation::Read(RakNet::BitStream& bs)
{
    ReadAll(bs, nObject, vecRot);
    return IsFinite(vecRot);
}

bool SDestroyObject::Read(RakNet::BitStream& bs)
{
    bs.Read(nObject);
    return true;
}

bool SDeathMessage::Read(RakNet::BitStream& bs)
{
    ReadAll(bs, nKiller, nVictim, nWeapon);
    return true;
}

bool SSetPlayerMapIcon::Read(RakNet::BitStream& bs)
{
    ReadAll(bs, nIndex, vecPos, nIcon, nColor, nStyle);
    return IsFinite(vecPos);
}

bool SMoveVehicleComponent::Read(RakNet::BitStream& bs)
{
    ReadAll(bs, nVehicle, nComponent);
    return true;
}

bool SDestroy3DTextLabel::Read(RakNet::BitStream& bs)
{
    bs.Read(nLabel);
    return nLabel < MAX_LABELS;
}

bool SChatBubble::Read(RakNet::BitStream& bs)
{
    ReadAll(bs, nPlayer, nColor, fDistance, nDuration);
    if (!IsFinite(fDistance) || !ReadText(bs, text, 144))
        return false;
    text = ToUtf8(text);
    return true;
}

bool SSetIngameTimer::Read(RakNet::BitStream& bs)
{
    bs.Read(nTime);
    return true;
}

bool SShowDialog::Read(RakNet::BitStream& bs)
{
    ReadAll(bs, nDialog, nStyle);
    for (std::string* pText : {&caption, &button1, &button2})
    {
        ReadText(bs, *pText);
        *pText = ToUtf8(*pText);
    }
    info = ToUtf8(ReadPackedText(bs, 4096));
    return true;
}

bool SDestroyPickup::Read(RakNet::BitStream& bs)
{
    bs.Read(nPickup);
    return true;
}

bool SLinkVehicleToInterior::Read(RakNet::BitStream& bs)
{
    ReadAll(bs, nVehicle, nInterior);
    return true;
}

bool SSetPlayerArmor::Read(RakNet::BitStream& bs)
{
    bs.Read(fArmour);
    return IsFinite(fArmour);
}

bool SSetPlayerArmedWeapon::Read(RakNet::BitStream& bs)
{
    bs.Read(nWeapon);
    return true;
}

static void ReadSpawnInfo(RakNet::BitStream& bs, PLAYER_SPAWN_INFO& spawn, int32& nCustomSkin)
{
    bs.Read(spawn.byteTeam);
    bs.Read(spawn.iSkin);
    if (s_bDL)
        bs.Read(nCustomSkin);
    bs.Read((char*)&spawn.unk, sizeof(spawn) - offsetof(PLAYER_SPAWN_INFO, unk));
}

bool SSetSpawnInfo::Read(RakNet::BitStream& bs)
{
    ReadSpawnInfo(bs, spawn, nCustomSkin);
    return IsFinite(spawn.vecPos, spawn.fRotation);
}

bool SSetPlayerTeam::Read(RakNet::BitStream& bs)
{
    ReadAll(bs, nPlayer, nTeam);
    return true;
}

bool SPutPlayerInVehicle::Read(RakNet::BitStream& bs)
{
    ReadAll(bs, nVehicle, nSeat);
    return true;
}

bool SSetPlayerColor::Read(RakNet::BitStream& bs)
{
    ReadAll(bs, nPlayer, nColor);
    return true;
}

bool SDisplayGametext::Read(RakNet::BitStream& bs)
{
    int32 nLength = 0;
    ReadAll(bs, nStyle, nTime, nLength);
    if (nLength <= 0 || nLength > 200 || nStyle < 0 || nStyle > 6)
        return false;
    ReadChars(bs, text, nLength);
    return true;
}

bool SAttachObjectToPlayer::Read(RakNet::BitStream& bs)
{
    ReadAll(bs, nObject, nPlayer, vecOffset, vecRot);
    return IsFinite(vecOffset, vecRot);
}

bool SInitMenu::Read(RakNet::BitStream& bs)
{
    uint32 bColumns = 0;            // read as 4 bytes
    ReadAll(bs, nMenu, bColumns);
    ReadChars(bs, title, 32);
    ReadAll(bs, fX, fY, fColumn1Width);
    if (bColumns)
        bs.Read(fColumn2Width);
    bs.Read(interaction.bMenu);
    for (int32_t& bRow : interaction.bRow)
        bs.Read(bRow);
    if (nMenu >= MAX_MENUS || !IsFinite(fX, fY, fColumn1Width, fColumn2Width))
        return false;
    // as sa-mp, a column over 12 rows drops the packet
    columns.resize(bColumns ? 2 : 1);
    for (SMenuColumn& column : columns)
    {
        uint8 nItems = 0;
        ReadChars(bs, column.header, 32);
        bs.Read(nItems);
        if (nItems > MAX_MENU_ITEMS)
            return false;
        column.items.resize(nItems);
        for (std::string& item : column.items)
            ReadChars(bs, item, 32);
    }
    return true;
}

bool SShowMenu::Read(RakNet::BitStream& bs)
{
    bs.Read(nMenu);
    return true;
}

bool SHideMenu::Read(RakNet::BitStream& bs)
{
    bs.Read(nMenu);
    return true;
}

bool SCreateExplosion::Read(RakNet::BitStream& bs)
{
    ReadAll(bs, vecPos, nType, fRadius);
    return IsFinite(vecPos, fRadius);
}

bool SShowPlayerNametag::Read(RakNet::BitStream& bs)
{
    ReadAll(bs, nPlayer, bShow);
    return true;
}

bool SAttachCameraToObject::Read(RakNet::BitStream& bs)
{
    bs.Read(nObject);
    return true;
}

bool SInterpolateCamera::Read(RakNet::BitStream& bs)
{
    ReadAll(bs, bMove, vecFrom, vecTo, nTime, nMode);
    return IsFinite(vecFrom, vecTo);
}

bool SClickTextDraw::Read(RakNet::BitStream& bs)
{
    ReadAll(bs, bEnable, nColor);
    return true;
}

bool SSetObjectMaterial::Read(RakNet::BitStream& bs)
{
    bs.Read(nObject);
    ReadMaterial(bs, materials);
    return true;
}

bool SGangZoneStopFlash::Read(RakNet::BitStream& bs)
{
    bs.Read(nZone);
    return true;
}

bool SApplyAnimation::Read(RakNet::BitStream& bs)
{
    bs.Read(nPlayer);
    return animation.Read(bs);
}

bool SClearAnimations::Read(RakNet::BitStream& bs)
{
    bs.Read(nPlayer);
    return true;
}

bool SSetPlayerSpecialAction::Read(RakNet::BitStream& bs)
{
    bs.Read(nAction);
    return true;
}

bool SSetPlayerFightingStyle::Read(RakNet::BitStream& bs)
{
    ReadAll(bs, nPlayer, nStyle);
    return true;
}

bool SSetPlayerVelocity::Read(RakNet::BitStream& bs)
{
    ReadAll(bs, vecSpeed);
    return IsFinite(vecSpeed);
}

bool SSetVehicleVelocity::Read(RakNet::BitStream& bs)
{
    ReadAll(bs, bTurn, vecSpeed);
    return IsFinite(vecSpeed);
}

bool SSetPlayerDrunkVisuals::Read(RakNet::BitStream& bs)
{
    bs.Read(nVisuals);
    return true;
}

bool SClientMessage::Read(RakNet::BitStream& bs)
{
    uint32 nLength = 0;
    ReadAll(bs, nColor, nLength);
    if (nLength >= 256)
        return false;
    ReadChars(bs, text, nLength);
    text = ToUtf8(text);
    return true;
}

bool SSetWorldTime::Read(RakNet::BitStream& bs)
{
    bs.Read(nHour);
    return true;
}

bool SCreatePickup::Read(RakNet::BitStream& bs)
{
    bs.Read(nPickup);
    bs.Read((char*)&pickup, sizeof(pickup));
    return IsFinite(pickup.fX, pickup.fY, pickup.fZ);
}

bool SScmEvent::Read(RakNet::BitStream& bs)
{
    ReadAll(bs, nPlayer, nEvent, nVehicle, nParam1, nParam2);
    return true;
}

bool SSetVehicleTires::Read(RakNet::BitStream& bs)
{
    ReadAll(bs, nVehicle, nTires);
    return true;
}

bool SMoveObject::Read(RakNet::BitStream& bs)
{
    ReadAll(bs, nObject, vecOrigin, vecTarget, fSpeed, vecRot);
    return IsFinite(vecTarget, fSpeed, vecRot);
}

bool SChat::Read(RakNet::BitStream& bs)
{
    bs.Read(nPlayer);
    ReadText(bs, text);
    text = ToUtf8(text);
    return true;
}

bool SServerStatistics::Read(RakNet::BitStream& bs)
{
    return ReadStatistics(bs, statistics);
}

bool SClientCheck::Read(RakNet::BitStream& bs)
{
    ReadAll(bs, nType, nArg, nOffset, nLength);
    return nOffset <= 256 && nLength <= 256 && nLength >= 2;
}

bool SEnableStuntBonus::Read(RakNet::BitStream& bs)
{
    bs.Read(bEnable);
    return true;
}

bool STextDrawSetString::Read(RakNet::BitStream& bs)
{
    uint16 nLength = 0;
    ReadAll(bs, nTextDraw, nLength);
    if (nLength > MAX_TEXT_DRAW_LINE)
        return false;
    ReadChars(bs, text, nLength);
    return true;
}

bool SDamageVehicle::Read(RakNet::BitStream& bs)
{
    ReadAll(bs, nVehicle, nPanels, nDoors, nLights, nTires);
    return true;
}

bool SSetCheckpoint::Read(RakNet::BitStream& bs)
{
    ReadAll(bs, vecPos, fSize);
    return IsFinite(vecPos, fSize);
}

bool SGangZoneCreate::Read(RakNet::BitStream& bs)
{
    ReadAll(bs, nZone, fMinX, fMinY, fMaxX, fMaxY, nColor);
    return IsFinite(fMinX, fMinY, fMaxX, fMaxY);
}

bool SSetPlayerWidescreen::Read(RakNet::BitStream& bs)
{
    bs.Read(bOn);
    return true;
}

bool SPlayCrimeReport::Read(RakNet::BitStream& bs)
{
    ReadAll(bs, nSuspect, bInVehicle, nVehicleModel, nVehicleColor, nCrime, vecPos);
    return IsFinite(vecPos);
}

bool SSetPlayerAttachedObject::Read(RakNet::BitStream& bs)
{
    ReadAll(bs, nPlayer, nIndex, bCreate);
    return !bCreate || (bs.Read((char*)&object, sizeof(object)) && IsFinite(object.vecOffset, object.vecRot, object.vecScale));
}

bool SEditAttachedObject::Read(RakNet::BitStream& bs)
{
    bs.Read(nIndex);
    return true;
}

bool SEditObject::Read(RakNet::BitStream& bs)
{
    nObject = INVALID_OBJECT_ID;
    ReadAll(bs, bPlayerObject, nObject);
    return true;
}

bool SGangZoneDestroy::Read(RakNet::BitStream& bs)
{
    bs.Read(nZone);
    return true;
}

bool SGangZoneFlash::Read(RakNet::BitStream& bs)
{
    ReadAll(bs, nZone, nColor);
    return true;
}

bool SStopObject::Read(RakNet::BitStream& bs)
{
    bs.Read(nObject);
    return true;
}

bool SSetNumberPlate::Read(RakNet::BitStream& bs)
{
    bs.Read(nVehicle);
    if (!ReadText(bs, plate, 32))
        return false;
    plate = ToUtf8(plate);
    return true;
}

bool STogglePlayerSpectating::Read(RakNet::BitStream& bs)
{
    bs.Read(bToggle);
    return true;
}

bool SSpectatePlayer::Read(RakNet::BitStream& bs)
{
    ReadAll(bs, nPlayer, nMode);
    return true;
}

bool SSpectateVehicle::Read(RakNet::BitStream& bs)
{
    ReadAll(bs, nVehicle, nMode);
    return true;
}

bool SRequestClassReply::Read(RakNet::BitStream& bs)
{
    bs.Read(nOutcome);
    ReadSpawnInfo(bs, spawn, nCustomSkin);
    return true;
}

bool SRequestSpawnReply::Read(RakNet::BitStream& bs)
{
    bs.Read(nOutcome);
    return true;
}

bool SConnectionRejected::Read(RakNet::BitStream& bs)
{
    bs.Read(nReason);
    return true;
}

bool SSetPlayerWantedLevel::Read(RakNet::BitStream& bs)
{
    bs.Read(nLevel);
    return true;
}

bool SShowTextDraw::Read(RakNet::BitStream& bs)
{
    bs.Read(nTextDraw);
    bs.Read((char*)&format, sizeof(format));
    if (!IsFinite(format.fLetterWidth, format.fLetterHeight, format.fLineWidth, format.fLineHeight, format.fX, format.fY, format.vecRot, format.fZoom))
        return false;
    bs.Read(nLength);
    if (nLength < MAX_TEXT_DRAW_LINE)
        ReadChars(bs, text, nLength);
    return true;
}

bool SHideTextDraw::Read(RakNet::BitStream& bs)
{
    bs.Read(nTextDraw);
    return true;
}

bool SServerJoin::Read(RakNet::BitStream& bs)
{
    ReadAll(bs, nPlayer, nColor, bNPC);
    ReadText(bs, name);
    if (name.size() > MAX_PLAYER_NAME)
        return false;
    name = ToUtf8(name);
    return true;
}

bool SServerQuit::Read(RakNet::BitStream& bs)
{
    ReadAll(bs, nPlayer, nReason);
    return true;
}

bool SInitGame::Read(RakNet::BitStream& bs)
{
    ReadAll(bs, bZoneNames, bUseCJWalk, bAllowWeapons, bLimitGlobalChatRadius, fGlobalChatRadius, bStuntBonus, fNameTagDrawDistance, bDisableEnterExits, bNameTagLOS);
    ReadAll(bs, bManualVehicleEngineAndLight, nSpawnsAvailable, nPlayer, bShowNameTags, nShowPlayerMarkers, nHour, nWeather, fGravity, bLanMode, nDeathDropMoney, bInstagib);
    ReadAll(bs, nOnfootSendRate, nIncarSendRate, nFiringSendRate, nSendMultiplier, nLagCompensation);
    ReadText(bs, hostName);
    hostName = ToUtf8(hostName);
    bs.Read((char*)aVehicleModels, sizeof(aVehicleModels));
    bs.Read(bVehicleFriendlyFire);
    return true;
}

bool SRemovePlayerMapIcon::Read(RakNet::BitStream& bs)
{
    bs.Read(nIndex);
    return true;
}

bool SSetPlayerAmmo::Read(RakNet::BitStream& bs)
{
    ReadAll(bs, nWeapon, nAmmo);
    return true;
}

bool SSetGravity::Read(RakNet::BitStream& bs)
{
    bs.Read(fGravity);
    return IsFinite(fGravity);
}

bool SSetVehicleHealth::Read(RakNet::BitStream& bs)
{
    ReadAll(bs, nVehicle, fHealth);
    return IsFinite(fHealth);
}

bool SAttachTrailer::Read(RakNet::BitStream& bs)
{
    ReadAll(bs, nTrailer, nVehicle);
    return true;
}

bool SDetachTrailer::Read(RakNet::BitStream& bs)
{
    bs.Read(nVehicle);
    return true;
}

bool SSetPlayerDrunkHandling::Read(RakNet::BitStream& bs)
{
    bs.Read(nHandling);
    return true;
}

bool SDestroyWeaponPickup::Read(RakNet::BitStream& bs)
{
    bs.Read(nOwner);
    return true;
}

bool SSetWeather::Read(RakNet::BitStream& bs)
{
    bs.Read(nWeather);
    return true;
}

bool SSetPlayerSkin::Read(RakNet::BitStream& bs)
{
    if (s_bDL)
    {
        uint16 nId = 0;
        ReadAll(bs, nId, nModel, nCustomSkin);
        nPlayer = nId;
    }
    else
        ReadAll(bs, nPlayer, nModel);
    return true;
}

bool SExitVehicle::Read(RakNet::BitStream& bs)
{
    ReadAll(bs, nPlayer, nVehicle);
    return true;
}

bool SScoresPings::Read(RakNet::BitStream& bs)
{
    for (int nPlayers = (bs.GetNumberOfUnreadBits() / 8 - 1) / 10; nPlayers > 0; nPlayers--)
    {
        SPlayerScore player = {};
        ReadAll(bs, player.nPlayer, player.nScore, player.nPing);
        players.push_back(player);
    }
    return !players.empty();
}

bool SSetPlayerInterior::Read(RakNet::BitStream& bs)
{
    bs.Read(nInterior);
    return true;
}

bool SSetPlayerCameraPosition::Read(RakNet::BitStream& bs)
{
    ReadAll(bs, vecPos);
    return IsFinite(vecPos);
}

bool SSetPlayerCameraLookAt::Read(RakNet::BitStream& bs)
{
    ReadAll(bs, vecPos, nStyle);
    return IsFinite(vecPos);
}

bool SSetVehiclePosition::Read(RakNet::BitStream& bs)
{
    ReadAll(bs, nVehicle, vecPos);
    return IsFinite(vecPos);
}

bool SSetVehicleZAngle::Read(RakNet::BitStream& bs)
{
    ReadAll(bs, nVehicle, fAngle);
    return IsFinite(fAngle);
}

bool SSetVehicleParams::Read(RakNet::BitStream& bs)
{
    ReadAll(bs, nVehicle, bObjective, bDoorsLocked);
    return true;
}

bool SWorldPlayerRemove::Read(RakNet::BitStream& bs)
{
    bs.Read(nPlayer);
    return true;
}

bool SWorldVehicleAdd::Read(RakNet::BitStream& bs)
{
    // the record, then the tuning
    bs.Read((char*)&vehicle, offsetof(NEW_VEHICLE, byteModSlots));
    bs.Read((char*)&vehicle.byteModSlots, sizeof(vehicle) - offsetof(NEW_VEHICLE, byteModSlots));
    return IsFinite(vehicle.vecPos, vehicle.fRotation, vehicle.fHealth);
}

bool SWorldVehicleRemove::Read(RakNet::BitStream& bs)
{
    bs.Read(nVehicle);
    return true;
}

bool SWorldPlayerDeath::Read(RakNet::BitStream& bs)
{
    bs.Read(nPlayer);
    return true;
}

bool SDisableVehicleCollisions::Read(RakNet::BitStream& bs)
{
    bs.Read(bDisable);
    return true;
}

bool SStopObjectCameraCollision::Read(RakNet::BitStream& bs)
{
    bs.Read(nObject);
    return true;
}

bool SUpdateCameraTarget::Read(RakNet::BitStream& bs)
{
    bs.Read(bEnabled);
    return true;
}

bool SCreateActor::Read(RakNet::BitStream& bs)
{
    bs.Read(actor.wActorID);
    bs.Read(actor.iSkinID);
    if (s_bDL)
        bs.Read(nCustomSkin);
    bs.Read((char*)&actor.vecPos, sizeof(actor) - offsetof(NEW_ACTOR, vecPos));
    return IsFinite(actor.vecPos, actor.fRotation, actor.fHealth);
}

bool SDestroyActor::Read(RakNet::BitStream& bs)
{
    bs.Read(nActor);
    return true;
}

bool SSetActorAnimation::Read(RakNet::BitStream& bs)
{
    bs.Read(nActor);
    return animation.Read(bs);
}

bool SClearActorAnimations::Read(RakNet::BitStream& bs)
{
    bs.Read(nActor);
    return true;
}

bool SSetActorRotation::Read(RakNet::BitStream& bs)
{
    ReadAll(bs, nActor, fAngle);
    return IsFinite(fAngle);
}

bool SSetActorPosition::Read(RakNet::BitStream& bs)
{
    ReadAll(bs, nActor, vecPos);
    return IsFinite(vecPos);
}

bool SSetActorHealth::Read(RakNet::BitStream& bs)
{
    ReadAll(bs, nActor, fHealth);
    return IsFinite(fHealth);
}

bool SSetPlayerVirtualWorld::Read(RakNet::BitStream& bs)
{
    bs.Read(nWorld);
    return true;
}

bool SModelInfo::Read(RakNet::BitStream& bs)
{
    ReadAll(bs, nIndex, nCount, nType, nWorld, nBaseModel, nModel, nDffCrc, nTxdCrc, nDffSize, nTxdSize, nHourOn, nHourOff);
    return true;
}

bool SRemoveModel::Read(RakNet::BitStream& bs)
{
    bs.Read(nIndex);
    return true;
}

bool SModelFile::Read(RakNet::BitStream& bs)
{
    bs.Read(nStatus);
    switch (nStatus)
    {
        case TRANSFER_ERROR:
        case TRANSFER_END:
            return true;
        case TRANSFER_BEGIN:
            ReadAll(bs, nType, nCrc);
            return true;
        case TRANSFER_URL:
            ReadAll(bs, nType, nCrc);
            return ReadText(bs, url);
        case TRANSFER_CHUNK:
        {
            uint8 nStage = 0;
            int32 nLength = 0;
            ReadAll(bs, nStage, nUnpackedSize, nLength);
            if ((nStage != 1 && nStage != 2) || nLength < 0 || nLength > MAX_CHUNK || nUnpackedSize > MAX_CHUNK)
                return false;
            bLastPiece = nStage == 2;
            aChunk.resize(nLength);
            return !nLength || bs.Read((char*)aChunk.data(), nLength);
        }
    }
    return false;
}

bool SAuthKey::Read(RakNet::BitStream& bs)
{
    return ReadText(bs, challenge);
}

bool SConnectionAccepted::Read(RakNet::BitStream& bs)
{
    ReadAll(bs, nAddress, nPort, nPlayer, nChallenge);
    return true;
}

bool SVehicleSync::Read(RakNet::BitStream& bs)
{
    uint16 nHealth = 0;
    uint8 nWeapon = 0;
    bool bPresent = false;
    bs.Read(nPlayer);
    bs.Read(sync.VehicleID);
    bs.Read(sync.lrAnalog);
    bs.Read(sync.udAnalog);
    bs.Read(sync.wKeys);
    ReadNormQuat(bs, sync.quat);
    bs.Read((char*)&sync.vecPos, sizeof(sync.vecPos));
    ReadPackedVector(bs, sync.vecMoveSpeed);
    bs.Read(nHealth);
    sync.fCarHealth = (float)nHealth;
    ReadHealthArmour(bs, sync.bytePlayerHealth, sync.bytePlayerArmour);
    bs.Read(nWeapon);
    sync.byteCurrentWeapon = nWeapon & 0x3f;
    bs.Read(bPresent);
    if (bPresent)
        sync.byteSirenOn = 1;
    bs.Read(bPresent);
    if (bPresent)
        sync.byteLandingGearState = 1;
    bs.Read(bPresent);
    if (bPresent)
        bs.Read(sync.fTrainSpeed);
    bs.Read(bPresent);
    if (bPresent)
        bs.Read(sync.TrailerID);
    // the train speed is checked where it's used, other vehicles send it as ints
    return IsFinite(sync.vecPos, sync.vecMoveSpeed);
}

bool SAimSync::Read(RakNet::BitStream& bs)
{
    bs.Read(nPlayer);
    bs.Read((char*)&sync, sizeof(sync));
    return IsFinite(sync.vecAimf1, sync.vecAimPos, sync.fAimZ);
}

bool SBulletSync::Read(RakNet::BitStream& bs)
{
    bs.Read(nPlayer);
    bs.Read((char*)&sync, sizeof(sync));
    return IsFinite(sync.vecOrigin, sync.vecHitPos, sync.vecOffsets);
}

bool SPlayerSync::Read(RakNet::BitStream& bs)
{
    uint8 nWeapon = 0;
    bool bPresent = false;
    ReadAll(bs, nPlayer, bPresent);
    if (bPresent)
        bs.Read(sync.lrAnalog);
    bs.Read(bPresent);
    if (bPresent)
        bs.Read(sync.udAnalog);
    bs.Read(sync.wKeys);
    bs.Read((char*)&sync.vecPos, sizeof(sync.vecPos));
    ReadNormQuat(bs, sync.quat);
    ReadHealthArmour(bs, sync.byteHealth, sync.byteArmour);
    bs.Read(nWeapon);
    sync.byteCurrentWeapon = nWeapon & 0x3f;
    bs.Read(sync.byteSpecialAction);
    ReadPackedVector(bs, sync.vecMoveSpeed);
    sync.wSurfInfo = INVALID_VEHICLE_ID;
    bs.Read(bPresent);
    if (bPresent)
    {
        bs.Read(sync.wSurfInfo);
        bs.Read((char*)&sync.vecSurfOffsets, sizeof(sync.vecSurfOffsets));
    }
    bs.Read(bPresent);
    if (bPresent)
        bs.Read(sync.iCurrentAnimationID);
    return IsFinite(sync.vecPos, sync.vecMoveSpeed, sync.vecSurfOffsets);
}

bool SMarkersSync::Read(RakNet::BitStream& bs)
{
    uint32 nMarkers = 0;
    bs.Read(nMarkers);
    for (uint32 i = 0; i < nMarkers && bs.GetNumberOfUnreadBits() > 0; i++)
    {
        SPlayerMarker marker = {};
        ReadAll(bs, marker.nPlayer, marker.bActive);
        if (marker.bActive)
            ReadAll(bs, marker.x, marker.y, marker.z);
        markers.push_back(marker);
    }
    return true;
}

bool SUnoccupiedSync::Read(RakNet::BitStream& bs)
{
    bs.Read(nPlayer);
    bs.Read((char*)&sync, sizeof(sync));
    return IsFinite(sync.vecRoll, sync.vecDirection, sync.vecPos, sync.vecMoveSpeed, sync.vecTurnSpeed, sync.fHealth);
}

bool STrailerSync::Read(RakNet::BitStream& bs)
{
    bs.Read(nPlayer);
    bs.Read((char*)&sync, sizeof(sync));
    return IsFinite(sync.vecPos, sync.quat, sync.vecMoveSpeed, sync.vecTurnSpeed);
}

bool SPassengerSync::Read(RakNet::BitStream& bs)
{
    bs.Read(nPlayer);
    bs.Read((char*)&sync, sizeof(sync));
    return IsFinite(sync.vecPos);
}

typedef std::unique_ptr<CNetMessage> (*MessageReader)(RakNet::BitStream& bs);

template <class T>
static std::unique_ptr<CNetMessage> Make(RakNet::BitStream& bs)
{
    auto pMessage = std::make_unique<TNetMessage<T>>();
    pMessage->bValid = pMessage->data.Read(bs);
    return pMessage;
}

struct SMessageReader
{
    uint8 nId;
    MessageReader pRead;
};

static const SMessageReader s_aCallReaders[] = {
    {SSetPlayerName::ID, Make<SSetPlayerName>},
    {SSetPlayerPosition::ID, Make<SSetPlayerPosition>},
    {SSetPlayerPositionFindZ::ID, Make<SSetPlayerPositionFindZ>},
    {SSetPlayerHealth::ID, Make<SSetPlayerHealth>},
    {STogglePlayerControllable::ID, Make<STogglePlayerControllable>},
    {SPlaySound::ID, Make<SPlaySound>},
    {SSetPlayerWorldBounds::ID, Make<SSetPlayerWorldBounds>},
    {SGivePlayerMoney::ID, Make<SGivePlayerMoney>},
    {SSetPlayerFacingAngle::ID, Make<SSetPlayerFacingAngle>},
    {SResetPlayerMoney::ID, Make<SResetPlayerMoney>},
    {SResetPlayerWeapons::ID, Make<SResetPlayerWeapons>},
    {SGivePlayerWeapon::ID, Make<SGivePlayerWeapon>},
    {SSetVehicleParamsEx::ID, Make<SSetVehicleParamsEx>},
    {SEnterVehicle::ID, Make<SEnterVehicle>},
    {SEnterEditObject::ID, Make<SEnterEditObject>},
    {SCancelEdit::ID, Make<SCancelEdit>},
    {SSetPlayerTime::ID, Make<SSetPlayerTime>},
    {SToggleClock::ID, Make<SToggleClock>},
    {SWorldPlayerAdd::ID, Make<SWorldPlayerAdd>},
    {SSetPlayerShopName::ID, Make<SSetPlayerShopName>},
    {SSetPlayerSkillLevel::ID, Make<SSetPlayerSkillLevel>},
    {SSetPlayerDrunkLevel::ID, Make<SSetPlayerDrunkLevel>},
    {SCreate3DTextLabel::ID, Make<SCreate3DTextLabel>},
    {SDisableCheckpoint::ID, Make<SDisableCheckpoint>},
    {SSetRaceCheckpoint::ID, Make<SSetRaceCheckpoint>},
    {SDisableRaceCheckpoint::ID, Make<SDisableRaceCheckpoint>},
    {SGamemodeRestart::ID, Make<SGamemodeRestart>},
    {SPlayAudioStream::ID, Make<SPlayAudioStream>},
    {SStopAudioStream::ID, Make<SStopAudioStream>},
    {SRemoveBuildingForPlayer::ID, Make<SRemoveBuildingForPlayer>},
    {SCreateObject::ID, Make<SCreateObject>},
    {SSetObjectPosition::ID, Make<SSetObjectPosition>},
    {SSetObjectRotation::ID, Make<SSetObjectRotation>},
    {SDestroyObject::ID, Make<SDestroyObject>},
    {SDeathMessage::ID, Make<SDeathMessage>},
    {SSetPlayerMapIcon::ID, Make<SSetPlayerMapIcon>},
    {SMoveVehicleComponent::ID, Make<SMoveVehicleComponent>},
    {SDestroy3DTextLabel::ID, Make<SDestroy3DTextLabel>},
    {SChatBubble::ID, Make<SChatBubble>},
    {SSetIngameTimer::ID, Make<SSetIngameTimer>},
    {SShowDialog::ID, Make<SShowDialog>},
    {SDestroyPickup::ID, Make<SDestroyPickup>},
    {SDestroyWeaponPickupEx::ID, Make<SDestroyWeaponPickupEx>},
    {SLinkVehicleToInterior::ID, Make<SLinkVehicleToInterior>},
    {SSetPlayerArmor::ID, Make<SSetPlayerArmor>},
    {SSetPlayerArmedWeapon::ID, Make<SSetPlayerArmedWeapon>},
    {SSetSpawnInfo::ID, Make<SSetSpawnInfo>},
    {SSetPlayerTeam::ID, Make<SSetPlayerTeam>},
    {SPutPlayerInVehicle::ID, Make<SPutPlayerInVehicle>},
    {SRemovePlayerFromVehicle::ID, Make<SRemovePlayerFromVehicle>},
    {SSetPlayerColor::ID, Make<SSetPlayerColor>},
    {SDisplayGametext::ID, Make<SDisplayGametext>},
    {SForceClassSelection::ID, Make<SForceClassSelection>},
    {SAttachObjectToPlayer::ID, Make<SAttachObjectToPlayer>},
    {SInitMenu::ID, Make<SInitMenu>},
    {SShowMenu::ID, Make<SShowMenu>},
    {SHideMenu::ID, Make<SHideMenu>},
    {SCreateExplosion::ID, Make<SCreateExplosion>},
    {SShowPlayerNametag::ID, Make<SShowPlayerNametag>},
    {SAttachCameraToObject::ID, Make<SAttachCameraToObject>},
    {SInterpolateCamera::ID, Make<SInterpolateCamera>},
    {SClickTextDraw::ID, Make<SClickTextDraw>},
    {SSetObjectMaterial::ID, Make<SSetObjectMaterial>},
    {SGangZoneStopFlash::ID, Make<SGangZoneStopFlash>},
    {SApplyAnimation::ID, Make<SApplyAnimation>},
    {SClearAnimations::ID, Make<SClearAnimations>},
    {SSetPlayerSpecialAction::ID, Make<SSetPlayerSpecialAction>},
    {SSetPlayerFightingStyle::ID, Make<SSetPlayerFightingStyle>},
    {SSetPlayerVelocity::ID, Make<SSetPlayerVelocity>},
    {SSetVehicleVelocity::ID, Make<SSetVehicleVelocity>},
    {SSetPlayerDrunkVisuals::ID, Make<SSetPlayerDrunkVisuals>},
    {SClientMessage::ID, Make<SClientMessage>},
    {SSetWorldTime::ID, Make<SSetWorldTime>},
    {SCreatePickup::ID, Make<SCreatePickup>},
    {SScmEvent::ID, Make<SScmEvent>},
    {SSetVehicleTires::ID, Make<SSetVehicleTires>},
    {SMoveObject::ID, Make<SMoveObject>},
    {SChat::ID, Make<SChat>},
    {SServerStatistics::ID, Make<SServerStatistics>},
    {SClientCheck::ID, Make<SClientCheck>},
    {SEnableStuntBonus::ID, Make<SEnableStuntBonus>},
    {STextDrawSetString::ID, Make<STextDrawSetString>},
    {SDamageVehicle::ID, Make<SDamageVehicle>},
    {SSetCheckpoint::ID, Make<SSetCheckpoint>},
    {SGangZoneCreate::ID, Make<SGangZoneCreate>},
    {SSetPlayerWidescreen::ID, Make<SSetPlayerWidescreen>},
    {SPlayCrimeReport::ID, Make<SPlayCrimeReport>},
    {SSetPlayerAttachedObject::ID, Make<SSetPlayerAttachedObject>},
    {SEditAttachedObject::ID, Make<SEditAttachedObject>},
    {SEditObject::ID, Make<SEditObject>},
    {SGangZoneDestroy::ID, Make<SGangZoneDestroy>},
    {SGangZoneFlash::ID, Make<SGangZoneFlash>},
    {SStopObject::ID, Make<SStopObject>},
    {SSetNumberPlate::ID, Make<SSetNumberPlate>},
    {STogglePlayerSpectating::ID, Make<STogglePlayerSpectating>},
    {SNop125::ID, Make<SNop125>},
    {SSpectatePlayer::ID, Make<SSpectatePlayer>},
    {SSpectateVehicle::ID, Make<SSpectateVehicle>},
    {SRequestClassReply::ID, Make<SRequestClassReply>},
    {SRequestSpawnReply::ID, Make<SRequestSpawnReply>},
    {SConnectionRejected::ID, Make<SConnectionRejected>},
    {SSetPlayerWantedLevel::ID, Make<SSetPlayerWantedLevel>},
    {SShowTextDraw::ID, Make<SShowTextDraw>},
    {SHideTextDraw::ID, Make<SHideTextDraw>},
    {SServerJoin::ID, Make<SServerJoin>},
    {SServerQuit::ID, Make<SServerQuit>},
    {SInitGame::ID, Make<SInitGame>},
    {SRemovePlayerMapIcon::ID, Make<SRemovePlayerMapIcon>},
    {SSetPlayerAmmo::ID, Make<SSetPlayerAmmo>},
    {SSetGravity::ID, Make<SSetGravity>},
    {SSetVehicleHealth::ID, Make<SSetVehicleHealth>},
    {SAttachTrailer::ID, Make<SAttachTrailer>},
    {SDetachTrailer::ID, Make<SDetachTrailer>},
    {SSetPlayerDrunkHandling::ID, Make<SSetPlayerDrunkHandling>},
    {SDestroyWeaponPickup::ID, Make<SDestroyWeaponPickup>},
    {SSetWeather::ID, Make<SSetWeather>},
    {SSetPlayerSkin::ID, Make<SSetPlayerSkin>},
    {SExitVehicle::ID, Make<SExitVehicle>},
    {SScoresPings::ID, Make<SScoresPings>},
    {SSetPlayerInterior::ID, Make<SSetPlayerInterior>},
    {SSetPlayerCameraPosition::ID, Make<SSetPlayerCameraPosition>},
    {SSetPlayerCameraLookAt::ID, Make<SSetPlayerCameraLookAt>},
    {SSetVehiclePosition::ID, Make<SSetVehiclePosition>},
    {SSetVehicleZAngle::ID, Make<SSetVehicleZAngle>},
    {SSetVehicleParams::ID, Make<SSetVehicleParams>},
    {SSetCameraBehindPlayer::ID, Make<SSetCameraBehindPlayer>},
    {SWorldPlayerRemove::ID, Make<SWorldPlayerRemove>},
    {SWorldVehicleAdd::ID, Make<SWorldVehicleAdd>},
    {SWorldVehicleRemove::ID, Make<SWorldVehicleRemove>},
    {SWorldPlayerDeath::ID, Make<SWorldPlayerDeath>},
    {SDisableVehicleCollisions::ID, Make<SDisableVehicleCollisions>},
    {SStopObjectCameraCollision::ID, Make<SStopObjectCameraCollision>},
    {SUpdateCameraTarget::ID, Make<SUpdateCameraTarget>},
    {SCreateActor::ID, Make<SCreateActor>},
    {SDestroyActor::ID, Make<SDestroyActor>},
    {SSetActorAnimation::ID, Make<SSetActorAnimation>},
    {SClearActorAnimations::ID, Make<SClearActorAnimations>},
    {SSetActorRotation::ID, Make<SSetActorRotation>},
    {SSetActorPosition::ID, Make<SSetActorPosition>},
    {SSetActorHealth::ID, Make<SSetActorHealth>},
    {SSetPlayerVirtualWorld::ID, Make<SSetPlayerVirtualWorld>},
    {SModelInfo::ID, Make<SModelInfo>},
    {SRemoveModel::ID, Make<SRemoveModel>},
    {SModelFile::ID, Make<SModelFile>},
    {SModelsFinished::ID, Make<SModelsFinished>},
};

static const SMessageReader s_aPacketReaders[] = {
    {SAuthKey::ID, Make<SAuthKey>},         {SConnectionAccepted::ID, Make<SConnectionAccepted>},
    {SVehicleSync::ID, Make<SVehicleSync>}, {SAimSync::ID, Make<SAimSync>},
    {SBulletSync::ID, Make<SBulletSync>},   {SPlayerSync::ID, Make<SPlayerSync>},
    {SMarkersSync::ID, Make<SMarkersSync>}, {SUnoccupiedSync::ID, Make<SUnoccupiedSync>},
    {STrailerSync::ID, Make<STrailerSync>}, {SPassengerSync::ID, Make<SPassengerSync>},
};

struct SReaderTables
{
    MessageReader aCalls[256] = {}, aPackets[256] = {};

    SReaderTables()
    {
        for (const SMessageReader& reader : s_aCallReaders)
            aCalls[reader.nId] = reader.pRead;
        for (const SMessageReader& reader : s_aPacketReaders)
            aPackets[reader.nId] = reader.pRead;
    }
};
static const SReaderTables s_readers;

bool CNetMessage::IsKnownCall(uint8 nId)
{
    return s_readers.aCalls[nId] != nullptr;
}

void CNetMessage::SetDL(bool bDL)
{
    s_bDL = bDL;
}

std::unique_ptr<CNetMessage> CNetMessage::Read(uint8 nId, bool bCall, const uint8* pData, uint32 nBits)
{
    if (bCall && !IsKnownCall(nId))
        return nullptr;
    const size_t nBytes = BITS_TO_BYTES(nBits);
    std::vector<uint8> aData(nBytes + 1);
    if (nBytes)
        memcpy(aData.data(), pData, nBytes);
    uint32 nTime = 0;
    std::unique_ptr<CNetMessage> pMessage;
    if (bCall)
    {
        // as sa-mp's handlers have it, a byte past the whole ones
        RakNet::BitStream bs(aData.data(), nBits / 8 + 1, false);
        pMessage = s_readers.aCalls[nId](bs);
    }
    else
    {
        RakNet::BitStream bs(aData.data(), (unsigned int)nBytes, false);
        bs.Read(nId);
        if (nId == ID_NET_TIMESTAMP && nBytes > 5)
        {
            bs.Read(nTime);
            bs.Read(nId);
        }
        if (s_readers.aPackets[nId])
            pMessage = s_readers.aPackets[nId](bs);
        else
        {
            // its id is all there is to it
            pMessage = std::make_unique<CNetMessage>();
            pMessage->bValid = true;
        }
    }
    pMessage->nId = nId;
    pMessage->bCall = bCall;
    pMessage->nCame = TickCount();
    pMessage->nTime = nTime;
    pMessage->aData = std::move(aData);
    pMessage->nBits = nBits;
    return pMessage;
}
