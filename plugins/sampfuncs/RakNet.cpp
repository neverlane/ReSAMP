// raknet: bit streams, sends and the hooks on what goes and comes
#include "SampFuncs.h"

#include <unordered_map>

#include <iterator>
#include <vector>

// sampfuncs' names of samp's rpcs and packets (0BF8, 0BF9)

struct tNetName
{
    uint8 id;
    const char* pName;
};

static const tNetName s_aRpcNames[] = {
    {23, "ClickPlayer"},
    {25, "ClientJoin"},
    {26, "EnterVehicle"},
    {27, "EnterEditObject"},
    {31, "ScriptCash"},
    {50, "ServerCommand"},
    {52, "Spawn"},
    {53, "Death"},
    {54, "NPCJoin"},
    {62, "DialogResponse"},
    {83, "ClickTextDraw"},
    {96, "ScmEvent"},
    {97, "WeaponPickupDestroy"},
    {101, "Chat"},
    {102, "SrvNetStats"},
    {103, "ClientCheck"},
    {106, "DamageVehicle"},
    {115, "GiveTakeDamage"},
    {116, "EditAttachedObject"},
    {117, "EditObject"},
    {118, "SetInteriorId"},
    {119, "MapMarker"},
    {128, "RequestClass"},
    {129, "RequestSpawn"},
    {131, "PickedUpPickup"},
    {132, "MenuSelect"},
    {136, "VehicleDestroyed"},
    {140, "MenuQuit"},
    {154, "ExitVehicle"},
    {155, "UpdateScoresPingsIPs"},
    {11, "SetPlayerName"},
    {12, "SetPlayerPos"},
    {13, "SetPlayerPosFindZ"},
    {14, "SetPlayerHealth"},
    {15, "TogglePlayerControllable"},
    {16, "PlaySound"},
    {17, "SetPlayerWorldBounds"},
    {18, "GivePlayerMoney"},
    {19, "SetPlayerFacingAngle"},
    {20, "ResetPlayerMoney"},
    {21, "ResetPlayerWeapons"},
    {22, "GivePlayerWeapon"},
    {24, "SetVehicleParamsEx"},
    {28, "CancelEdit"},
    {29, "SetPlayerTime"},
    {30, "ToggleClock"},
    {32, "WorldPlayerAdd"},
    {33, "SetPlayerShopName"},
    {34, "SetPlayerSkillLevel"},
    {35, "SetPlayerDrunkLevel"},
    {36, "Create3DTextLabel"},
    {37, "DisableCheckpoint"},
    {38, "SetRaceCheckpoint"},
    {39, "DisableRaceCheckpoint"},
    {40, "GameModeRestart"},
    {41, "PlayAudioStream"},
    {42, "StopAudioStream"},
    {43, "RemoveBuildingForPlayer"},
    {44, "CreateObject"},
    {45, "SetObjectPos"},
    {46, "SetObjectRot"},
    {47, "DestroyObject"},
    {55, "DeathMessage"},
    {56, "SetPlayerMapIcon"},
    {57, "RemoveVehicleComponent"},
    {58, "Update3DTextLabel"},
    {59, "ChatBubble"},
    {60, "UpdateGameTimer"},
    {61, "ShowDialog"},
    {63, "DestroyPickup"},
    {65, "LinkVehicleToInterior"},
    {66, "SetPlayerArmour"},
    {67, "SetPlayerArmedWeapon"},
    {68, "SetSpawnInfo"},
    {69, "SetPlayerTeam"},
    {70, "PutPlayerInVehicle"},
    {71, "RemovePlayerFromVehicle"},
    {72, "SetPlayerColor"},
    {73, "DisplayGameText"},
    {74, "ForceClassSelection"},
    {75, "AttachObjectToPlayer"},
    {76, "InitMenu"},
    {77, "ShowMenu"},
    {78, "HideMenu"},
    {79, "CreateExplosion"},
    {80, "ShowPlayerNameTagForPlayer"},
    {81, "AttachCameraToObject"},
    {82, "InterpolateCamera"},
    {84, "SetObjectMaterial"},
    {85, "GangZoneStopFlash"},
    {86, "ApplyAnimation"},
    {87, "ClearAnimations"},
    {88, "SetPlayerSpecialAction"},
    {89, "SetPlayerFightingStyle"},
    {90, "SetPlayerVelocity"},
    {91, "SetVehicleVelocity"},
    {93, "ClientMessage"},
    {94, "SetWorldTime"},
    {95, "CreatePickup"},
    {99, "MoveObject"},
    {104, "EnableStuntBonusForPlayer"},
    {105, "TextDrawSetString"},
    {107, "SetCheckpoint"},
    {108, "GangZoneCreate"},
    {112, "PlayCrimeReport"},
    {113, "SetPlayerAttachedObject"},
    {120, "GangZoneDestroy"},
    {121, "GangZoneFlash"},
    {122, "StopObject"},
    {123, "SetNumberPlate"},
    {124, "TogglePlayerSpectating"},
    {126, "PlayerSpectatePlayer"},
    {127, "PlayerSpectateVehicle"},
    {133, "SetPlayerWantedLevel"},
    {134, "ShowTextDraw"},
    {135, "TextDrawHideForPlayer"},
    {137, "ServerJoin"},
    {138, "ServerQuit"},
    {139, "InitGame"},
    {144, "RemovePlayerMapIcon"},
    {145, "SetPlayerAmmo"},
    {146, "SetGravity"},
    {147, "SetVehicleHealth"},
    {148, "AttachTrailerToVehicle"},
    {149, "DetachTrailerFromVehicle"},
    {152, "SetWeather"},
    {153, "SetPlayerSkin"},
    {156, "SetPlayerInterior"},
    {157, "SetPlayerCameraPos"},
    {158, "SetPlayerCameraLookAt"},
    {159, "SetVehiclePos"},
    {160, "SetVehicleZAngle"},
    {161, "SetVehicleParamsForPlayer"},
    {162, "SetCameraBehindPlayer"},
    {163, "WorldPlayerRemove"},
    {164, "WorldVehicleAdd"},
    {165, "WorldVehicleRemove"},
    {166, "WorldPlayerDeath"},
};

static const tNetName s_aPacketNames[] = {
    {6, "INTERNAL_PING"},
    {7, "PING"},
    {8, "PING_OPEN_CONNECTIONS"},
    {9, "CONNECTED_PONG"},
    {10, "REQUEST_STATIC_DATA"},
    {11, "CONNECTION_REQUEST"},
    {12, "AUTH_KEY"},
    {14, "BROADCAST_PINGS"},
    {15, "SECURED_CONNECTION_RESPONSE"},
    {16, "SECURED_CONNECTION_CONFIRMATION"},
    {17, "RPC_MAPPING"},
    {19, "SET_RANDOM_NUMBER_SEED"},
    {20, "RPC"},
    {21, "RPC_REPLY"},
    {23, "DETECT_LOST_CONNECTIONS"},
    {24, "OPEN_CONNECTION_REQUEST"},
    {25, "OPEN_CONNECTION_REPLY"},
    {28, "RSA_PUBLIC_KEY_MISMATCH"},
    {29, "CONNECTION_ATTEMPT_FAILED"},
    {30, "NEW_INCOMING_CONNECTION"},
    {31, "NO_FREE_INCOMING_CONNECTIONS"},
    {32, "DISCONNECTION_NOTIFICATION"},
    {33, "CONNECTION_LOST"},
    {34, "CONNECTION_REQUEST_ACCEPTED"},
    {36, "CONNECTION_BANNED"},
    {37, "INVALPASSWORD"},
    {38, "MODIFIED_PACKET"},
    {39, "PONG"},
    {40, "TIMESTAMP"},
    {41, "RECEIVED_STATIC_DATA"},
    {42, "REMOTE_DISCONNECTION_NOTIFICATION"},
    {43, "REMOTE_CONNECTION_LOST"},
    {44, "REMOTE_NEW_INCOMING_CONNECTION"},
    {45, "REMOTE_EXISTING_CONNECTION"},
    {46, "REMOTE_STATIC_DATA"},
    {56, "ADVERTISE_SYSTEM"},
    {207, "PLAYER_SYNC"},
    {208, "MARKERS_SYNC"},
    {209, "UNOCCUPIED_SYNC"},
    {210, "TRAILER_SYNC"},
    {211, "PASSENGER_SYNC"},
    {212, "SPECTATOR_SYNC"},
    {203, "AIM_SYNC"},
    {200, "VEHICLE_SYNC"},
    {201, "RCON_COMMAND"},
    {202, "RCON_RESPONCE"},
    {204, "WEAPONS_UPDATE"},
    {205, "STATS_UPDATE"},
    {206, "BULLET_SYNC"},
};

// a hook per kind of message, eReSAMPNet's
#define NUM_HOOKS 4

struct tHooks
{
    int32 aLabels[NUM_HOOKS];
    bool abSet[NUM_HOOKS];
};

static std::unordered_map<CScript*, tHooks> s_Hooks;

// what the hook running now is about
struct tHookFrame
{
    ReSAMPNetMessage* pMessage;
    uint32 handle;
};

static std::vector<tHookFrame> s_HookFrames;

// 0BF3's mappings of the bit streams' data
static std::unordered_map<uint32, uint32> s_DataAddresses;

static void UnmapData(uint32 handle)
{
    auto it = s_DataAddresses.find(handle);
    if (it == s_DataAddresses.end())
        return;
    g_memory->Unmap(it->second);
    s_DataAddresses.erase(it);
}

static bool IsBitStream(uint32 handle)
{
    return g_samp->GetBitStreamSize(handle) != -1;
}

bool RakNetMessage(ReSAMPNetMessage& message)
{
    std::vector<CScript*> scripts;
    for (auto& it : s_Hooks)
    {
        if (it.second.abSet[message.type])
            scripts.push_back(it.first);
    }
    if (scripts.empty())
        return true;
    uint32 handle = message.bitStream;
    s_HookFrames.push_back({&message, handle});
    bool bResult = true;
    for (CScript* pScript : scripts)
    {
        // a hook before it may have ended the script
        auto it = s_Hooks.find(pScript);
        if (it == s_Hooks.end())
            continue;
        g_samp->ResetBitStream(message.bitStream);
        if (RunCallback(pScript, it->second.aLabels[message.type]) == CALLBACK_HOOK_FALSE)
        {
            bResult = false;
            break;
        }
    }
    s_HookFrames.pop_back();
    UnmapData(handle);
    return bResult;
}

// 0B3D=1,samp %1d% = raknet_new_bitstream
static int8 CmdNewBitStream(CScript* pScript)
{
    WriteInt(pScript, (int32)g_samp->CreateBitStream());
    return 0;
}

// 0B3E=1,samp raknet_delete_bitstream %1d%
static int8 CmdDeleteBitStream(CScript* pScript)
{
    // a hook's isn't the script's to delete
    uint32 handle = (uint32)ReadInt(pScript);
    bool bResult = g_samp->ReleaseBitStream(handle);
    if (bResult)
        UnmapData(handle);
    SetCondition(pScript, bResult);
    return 0;
}

// 0B3F=1,samp raknet_reset_bitstream %1d%
static int8 CmdResetBitStream(CScript* pScript)
{
    SetCondition(pScript, g_samp->ClearBitStream((uint32)ReadInt(pScript)));
    return 0;
}

enum
{
    BS_TYPE_BYTE,
    BS_TYPE_BOOL,
    BS_TYPE_SHORT,
    BS_TYPE_INT,
    BS_TYPE_FLOAT,
    BS_TYPE_ARRAY,
    BS_TYPE_BITSTREAM
};

// 0B40=4,samp raknet_bitstream_write %1d% value %2d% type %3d% size %4d%
static int8 CmdWriteBitStream(CScript* pScript)
{
    uint32 handle = (uint32)ReadInt(pScript);
    uint32 value = (uint32)ReadInt(pScript);
    int32 type = ReadInt(pScript);
    int32 size = ReadInt(pScript);
    bool bResult = false;
    switch (type)
    {
        case BS_TYPE_BYTE:
            bResult = g_samp->WriteBitStream(handle, &value, 1);
            break;
        case BS_TYPE_BOOL:
            bResult = g_samp->WriteBit(handle, value != 0);
            break;
        case BS_TYPE_SHORT:
            bResult = g_samp->WriteBitStream(handle, &value, 2);
            break;
        case BS_TYPE_INT:
        case BS_TYPE_FLOAT:
            bResult = g_samp->WriteBitStream(handle, &value, 4);
            break;
        case BS_TYPE_ARRAY:
        {
            const uint8* pData = size > 0 ? GetMemory(value, size) : NULL;
            bResult = pData && g_samp->WriteBitStream(handle, pData, size);
            break;
        }
        case BS_TYPE_BITSTREAM:
            bResult = g_samp->AppendBitStream(handle, value);
            break;
    }
    SetCondition(pScript, bResult);
    return 0;
}

// 0BE7=3,samp %3d% = raknet_bitstream_read %1d% type %2d%
static int8 CmdReadBitStream(CScript* pScript)
{
    uint32 handle = (uint32)ReadInt(pScript);
    int32 type = ReadInt(pScript);
    uint32 value = 0;
    bool bValue = false;
    bool bResult = false;
    switch (type)
    {
        case BS_TYPE_BYTE:
            bResult = g_samp->ReadBitStream(handle, &value, 1);
            break;
        case BS_TYPE_BOOL:
            bResult = g_samp->ReadBit(handle, &bValue);
            value = bValue;
            break;
        case BS_TYPE_SHORT:
            bResult = g_samp->ReadBitStream(handle, &value, 2);
            break;
        case BS_TYPE_INT:
        case BS_TYPE_FLOAT:
            bResult = g_samp->ReadBitStream(handle, &value, 4);
            break;
    }
    WriteInt(pScript, (int32)value);
    SetCondition(pScript, bResult);
    return 0;
}

// 0BE8=3,samp raknet_bitstream_read_buf %1d% buf %2d% size %3d%
static int8 CmdReadBitStreamArray(CScript* pScript)
{
    uint32 handle = (uint32)ReadInt(pScript);
    uint32 dest = (uint32)ReadInt(pScript);
    int32 size = ReadInt(pScript);
    uint8* pDest = dest && size > 0 ? GetMemory(dest, size, NULL, true) : NULL;
    SetCondition(pScript, pDest && g_samp->ReadBitStream(handle, pDest, size));
    return 0;
}

// 0BE9-0BED: a bitstream and maybe a number, the condition whether it's one
static int8 CmdBitStreamOffset(CScript* pScript)
{
    uint32 handle = (uint32)ReadInt(pScript);
    int32 command = g_scripts->GetCommand();
    int32 value = command >= 0x0BEB ? ReadInt(pScript) : 0;
    bool bResult = IsBitStream(handle);
    if (bResult)
    {
        switch (command)
        {
            case 0x0BE9:
                g_samp->ResetBitStream(handle);
                break;
            case 0x0BEA:
                g_samp->SetWriteOffset(handle, 0);
                break;
            case 0x0BEB:
                g_samp->SetReadOffset(handle, g_samp->GetReadOffset(handle) + value);
                break;
            case 0x0BEC:
                g_samp->SetWriteOffset(handle, value);
                break;
            case 0x0BED:
                g_samp->SetReadOffset(handle, value);
                break;
        }
    }
    SetCondition(pScript, bResult);
    return 0;
}

// 0BEE-0BF2: a bitstream's number
static int8 CmdBitStreamInfo(CScript* pScript)
{
    uint32 handle = (uint32)ReadInt(pScript);
    int32 value = 0;
    bool bResult = IsBitStream(handle);
    if (bResult)
    {
        int32 size = g_samp->GetBitStreamSize(handle);
        switch (g_scripts->GetCommand())
        {
            case 0x0BEE:
            case 0x0BF1:
                value = size;
                break;
            case 0x0BEF:
                value = (size + 7) / 8;
                break;
            case 0x0BF0:
                value = size - g_samp->GetReadOffset(handle);
                break;
            case 0x0BF2:
                value = g_samp->GetReadOffset(handle);
                break;
        }
    }
    WriteInt(pScript, value);
    SetCondition(pScript, bResult);
    return 0;
}

// 0BF3=2,samp %2d% = raknet_bitstream_get_data_ptr %1d%
static int8 CmdGetBitStreamData(CScript* pScript)
{
    uint32 handle = (uint32)ReadInt(pScript);
    int32 size = (g_samp->GetBitStreamSize(handle) + 7) / 8;
    void* pData = g_samp->GetBitStreamData(handle);
    // mapped again: writes may have moved it
    UnmapData(handle);
    uint32 address = pData && size > 0 ? g_memory->Map(pData, size, true) : 0;
    if (address)
        s_DataAddresses[handle] = address;
    WriteInt(pScript, (int32)address);
    SetCondition(pScript, IsBitStream(handle));
    return 0;
}

// 0BF4=3,samp raknet_bitstream_decode_string %1d% buf %2d% size %3d%
static int8 CmdDecodeBitStreamString(CScript* pScript)
{
    uint32 handle = (uint32)ReadInt(pScript);
    uint32 dest = (uint32)ReadInt(pScript);
    int32 size = ReadInt(pScript);
    char* pDest = dest && size > 0 ? (char*)GetMemory(dest, size, NULL, true) : NULL;
    SetCondition(pScript, pDest && g_samp->ReadCompressed(handle, pDest, size));
    return 0;
}

// 0BF5=3,samp raknet_bitstream_encode_string %1d% str %2d% size %3d%
static int8 CmdEncodeBitStreamString(CScript* pScript)
{
    uint32 handle = (uint32)ReadInt(pScript);
    tStringArg str;
    ReadPointerArg(pScript, &str);
    SetCondition(pScript, g_samp->WriteCompressed(handle, str.p, ReadInt(pScript)));
    return 0;
}

// 0B41=6,samp raknet_send_rpc_ex %1d% bitstream %2d% priority %3d% reliability %4d% channel %5d% timestamp %6d%
static int8 CmdSendRpcWithParams(CScript* pScript)
{
    CollectParams(pScript, 6);
    SetCondition(pScript, g_samp->SendRpc(ScriptParams[0], (uint32)ScriptParams[1], (eReSAMPPriority)ScriptParams[2], (eReSAMPReliability)ScriptParams[3], ScriptParams[4],
                                          ScriptParams[5] != 0));
    return 0;
}

// 0B42=4,samp raknet_send_bitstream_ex %1d% priority %2d% reliability %3d% channel %4d%
static int8 CmdSendPacketWithParams(CScript* pScript)
{
    CollectParams(pScript, 4);
    SetCondition(pScript, g_samp->SendPacket((uint32)ScriptParams[0], (eReSAMPPriority)ScriptParams[1], (eReSAMPReliability)ScriptParams[2], ScriptParams[3]));
    return 0;
}

// 0B8A=2,samp raknet_send_rpc %1d% bitstream %2d%
static int8 CmdSendRpcBitStream(CScript* pScript)
{
    CollectParams(pScript, 2);
    SetCondition(pScript, g_samp->SendRpc(ScriptParams[0], (uint32)ScriptParams[1], RESAMP_PRIORITY_HIGH, RESAMP_RELIABLE, 0, false));
    return 0;
}

// 0B8B=1,samp raknet_send_bitstream %1d%
static int8 CmdSendPacketBitStream(CScript* pScript)
{
    SetCondition(pScript, g_samp->SendPacket((uint32)ReadInt(pScript), RESAMP_PRIORITY_HIGH, RESAMP_UNRELIABLE_SEQUENCED, 0));
    return 0;
}

// 0BE0=1,raknet_hook_ret %1d%
static int8 CmdHookReturn(CScript* pScript)
{
    EndCallback(pScript, ReadInt(pScript) ? CALLBACK_HOOK_TRUE : CALLBACK_HOOK_FALSE);
    return 0;
}

// 0BE1=1,raknet_setup_outgoing_rpc_hook %1p% (0BE2 outgoing packets, 0BE3 incoming rpcs, 0BE4 incoming packets)
static int8 CmdSetHook(CScript* pScript)
{
    int32 label = ReadInt(pScript);
    // zeroed when it's new
    tHooks& hooks = s_Hooks[pScript];
    int32 type = RESAMP_NET_SEND_RPC + g_scripts->GetCommand() - 0x0BE1;
    hooks.aLabels[type] = label;
    hooks.abSet[type] = true;
    SetCondition(pScript, true);
    return 0;
}

enum
{
    HOOK_PARAM_BITSTREAM,
    HOOK_PARAM_ID,
    HOOK_PARAM_PRIORITY,
    HOOK_PARAM_RELIABILITY,
    HOOK_PARAM_ORDERING_CHANNEL,
    HOOK_PARAM_SHIFT_TIMESTAMP,
    NUM_HOOK_PARAMS
};

// 0BE5=2,raknet %2d% = get_hook_param %1d%
static int8 CmdGetHookParam(CScript* pScript)
{
    int32 param = ReadInt(pScript);
    int32 value = 0;
    bool bResult = param >= 0 && param < NUM_HOOK_PARAMS && !s_HookFrames.empty();
    if (bResult)
    {
        const tHookFrame& frame = s_HookFrames.back();
        switch (param)
        {
            case HOOK_PARAM_BITSTREAM:
                value = (int32)frame.handle;
                break;
            case HOOK_PARAM_ID:
                value = frame.pMessage->id;
                break;
            case HOOK_PARAM_PRIORITY:
                value = frame.pMessage->priority;
                break;
            case HOOK_PARAM_RELIABILITY:
                value = frame.pMessage->reliability;
                break;
            case HOOK_PARAM_ORDERING_CHANNEL:
                value = frame.pMessage->orderingChannel;
                break;
            case HOOK_PARAM_SHIFT_TIMESTAMP:
                value = frame.pMessage->shiftTimestamp;
                break;
        }
    }
    WriteInt(pScript, value);
    SetCondition(pScript, bResult);
    return 0;
}

// 0BE6=2,raknet set_hook_param %1d% value %2d%
static int8 CmdSetHookParam(CScript* pScript)
{
    int32 param = ReadInt(pScript);
    int32 value = ReadInt(pScript);
    bool bResult = param >= 0 && param < NUM_HOOK_PARAMS && !s_HookFrames.empty();
    if (bResult)
    {
        tHookFrame& frame = s_HookFrames.back();
        switch (param)
        {
            case HOOK_PARAM_BITSTREAM:
                // another bitstream goes instead
                bResult = IsBitStream((uint32)value);
                if (bResult)
                    frame.pMessage->bitStream = (uint32)value;
                break;
            case HOOK_PARAM_ID:
                frame.pMessage->id = value;
                break;
            case HOOK_PARAM_PRIORITY:
                frame.pMessage->priority = value;
                break;
            case HOOK_PARAM_RELIABILITY:
                frame.pMessage->reliability = value;
                break;
            case HOOK_PARAM_ORDERING_CHANNEL:
                frame.pMessage->orderingChannel = value;
                break;
            case HOOK_PARAM_SHIFT_TIMESTAMP:
                frame.pMessage->shiftTimestamp = value != 0;
                break;
        }
    }
    SetCondition(pScript, bResult);
    return 0;
}

// 0BF6=2,samp raknet_emul_rpc_receiving %1d% bitstream %2d%
static int8 CmdEmulateIncomingRpc(CScript* pScript)
{
    int32 id = ReadInt(pScript);
    uint32 handle = (uint32)ReadInt(pScript);
    bool bResult = IsBitStream(handle);
    if (bResult)
        g_samp->ReceiveRpc(id, handle);
    SetCondition(pScript, bResult);
    return 0;
}

// 0BF7=2,samp raknet_emul_packet_receiving %1d% bitstream %2d%
static int8 CmdEmulateIncomingPacket(CScript* pScript)
{
    uint8 id = (uint8)ReadInt(pScript);
    uint32 handle = (uint32)ReadInt(pScript);
    bool bResult = IsBitStream(handle);
    if (bResult)
    {
        // the id, then the bitstream's bytes
        uint32 packet = g_samp->CreateBitStream();
        g_samp->WriteBitStream(packet, &id, sizeof(id));
        g_samp->WriteBitStream(packet, g_samp->GetBitStreamData(handle), (g_samp->GetBitStreamSize(handle) + 7) / 8);
        g_samp->ReceivePacket(packet);
        g_samp->ReleaseBitStream(packet);
    }
    SetCondition(pScript, bResult);
    return 0;
}

static const char* FindNetName(const tNetName* pNames, size_t count, int32 id)
{
    for (size_t i = 0; i < count; i++)
    {
        if (pNames[i].id == id)
            return pNames[i].pName;
    }
    return NULL;
}

// 0BF8=2,samp %2d% = raknet_get_rpc_name %1d% (0BF9 a packet's)
static int8 CmdGetNetName(CScript* pScript)
{
    int32 id = ReadInt(pScript);
    const char* pName = g_scripts->GetCommand() == 0x0BF8 ? FindNetName(s_aRpcNames, std::size(s_aRpcNames), id) : FindNetName(s_aPacketNames, std::size(s_aPacketNames), id);
    WriteAny(pScript, pName ? (int32)StringPointer(pName) : 0, pName ? pName : "");
    SetCondition(pScript, pName != NULL);
    return 0;
}

void RegisterRakNetCommands()
{
    static const tCommand s_aCommands[] = {
        {0x0B3D, CmdNewBitStream},
        {0x0B3E, CmdDeleteBitStream},
        {0x0B3F, CmdResetBitStream},
        {0x0B40, CmdWriteBitStream},
        {0x0B41, CmdSendRpcWithParams},
        {0x0B42, CmdSendPacketWithParams},
        {0x0B8A, CmdSendRpcBitStream},
        {0x0B8B, CmdSendPacketBitStream},
        {0x0BE0, CmdHookReturn},
        {0x0BE1, CmdSetHook},
        {0x0BE2, CmdSetHook},
        {0x0BE3, CmdSetHook},
        {0x0BE4, CmdSetHook},
        {0x0BE5, CmdGetHookParam},
        {0x0BE6, CmdSetHookParam},
        {0x0BE7, CmdReadBitStream},
        {0x0BE8, CmdReadBitStreamArray},
        {0x0BE9, CmdBitStreamOffset},
        {0x0BEA, CmdBitStreamOffset},
        {0x0BEB, CmdBitStreamOffset},
        {0x0BEC, CmdBitStreamOffset},
        {0x0BED, CmdBitStreamOffset},
        {0x0BEE, CmdBitStreamInfo},
        {0x0BEF, CmdBitStreamInfo},
        {0x0BF0, CmdBitStreamInfo},
        {0x0BF1, CmdBitStreamInfo},
        {0x0BF2, CmdBitStreamInfo},
        {0x0BF3, CmdGetBitStreamData},
        {0x0BF4, CmdDecodeBitStreamString},
        {0x0BF5, CmdEncodeBitStreamString},
        {0x0BF6, CmdEmulateIncomingRpc},
        {0x0BF7, CmdEmulateIncomingPacket},
        {0x0BF8, CmdGetNetName},
        {0x0BF9, CmdGetNetName},
    };
    RegisterCommands(s_aCommands);
}

void RakNetScriptEnded(CScript* pScript)
{
    s_Hooks.erase(pScript);
}

void RakNetStop()
{
    // the bit streams left are the game's to free
    while (!s_DataAddresses.empty())
        UnmapData(s_DataAddresses.begin()->first);
    s_Hooks.clear();
}
