// samp itself: players, chat commands, what the client sends and the server
#include "SampFuncs.h"

#include <Core/_stl_extensions.h>

#include <algorithm>
#include <map>
#include <string.h>
#include <vector>

#define SAMP_MAX_PLAYERS 1004

enum
{
    RPC_ClickPlayer = 23,
    RPC_Spawn = 52,
    RPC_Death = 53,
    RPC_DialogResponse = 62,
    RPC_ClickTextDraw = 83,
    RPC_ScmEvent = 96,
    RPC_DamageVehicle = 106,
    RPC_EditAttachedObject = 116,
    RPC_EditObject = 117,
    RPC_PickedUpPickup = 131,
    RPC_MenuSelect = 132,
    RPC_VehicleDestroyed = 136,
    RPC_MenuQuit = 140,
};

enum
{
    PACKET_VEHICLE_SYNC = 200,
    PACKET_RCON_COMMAND = 201,
    PACKET_AIM_SYNC = 203,
    PACKET_BULLET_SYNC = 206,
    PACKET_PLAYER_SYNC = 207,
    PACKET_UNOCCUPIED_SYNC = 209,
    PACKET_TRAILER_SYNC = 210,
    PACKET_PASSENGER_SYNC = 211,
    PACKET_SPECTATOR_SYNC = 212,
};

// samp's structs
#define ONFOOT_SYNC_SIZE 68
#define INCAR_SYNC_SIZE 63
#define AIM_SYNC_SIZE 31
#define TRAILER_SYNC_SIZE 54
#define PASSENGER_SYNC_SIZE 24
#define UNOCCUPIED_SYNC_SIZE 67
#define BULLET_SYNC_SIZE 40
#define SPECTATOR_SYNC_SIZE 18

// one of our own to send
class CBitStream
{
public:
    CBitStream()
    {
        m_handle = g_samp->CreateBitStream();
    }
    ~CBitStream()
    {
        g_samp->ReleaseBitStream(m_handle);
    }
    CBitStream(const CBitStream&) = delete;
    CBitStream& operator=(const CBitStream&) = delete;

    template <typename T>
    void Write(T value)
    {
        g_samp->WriteBitStream(m_handle, &value, sizeof(value));
    }
    void Write(bool bValue)
    {
        g_samp->WriteBit(m_handle, bValue);
    }
    void Write(const char* pData, size_t size)
    {
        g_samp->WriteBitStream(m_handle, pData, (uint32)size);
    }

    uint32 m_handle;
};

static void SendRpc(int32 id, const CBitStream& bs, eReSAMPReliability reliability = RESAMP_RELIABLE_ORDERED)
{
    g_samp->SendRpc(id, bs.m_handle, RESAMP_PRIORITY_HIGH, reliability, 0, false);
}

static void SendPacket(const CBitStream& bs, eReSAMPReliability reliability, int32 channel)
{
    g_samp->SendPacket(bs.m_handle, RESAMP_PRIORITY_HIGH, reliability, channel);
}

// samp

// 0AF6=0,samp spawn_player
static int8 CmdForceSpawn(CScript* pScript)
{
    g_samp->Spawn();
    return 0;
}

// 0AF8=-1,samp add_message_to_chat %1s% color %2d%
static int8 CmdAddMessageToChat(CScript* pScript)
{
    char format[MAX_TEXT];
    char text[MAX_TEXT];
    ReadStringArg(pScript, format, sizeof(format));
    uint32 color = (uint32)ReadInt(pScript);
    FormatArgs(pScript, text, sizeof(text), format);
    SkipUnusedArgs(pScript);
    g_screen->AddChatMessage(text, color);
    return 0;
}

// 0AF9=-1,samp say_msg %1s%
static int8 CmdSendChat(CScript* pScript)
{
    std::string text = ReadFormatted(pScript);
    g_samp->Say(text.c_str());
    return 0;
}

// 0AFA=0,  is_samp_available
static int8 CmdIsSampAvailable(CScript* pScript)
{
    SetCondition(pScript, g_samp->IsAvailable());
    return 0;
}

// 0AFB=1,samp request_class %1d%
static int8 CmdRequestClass(CScript* pScript)
{
    int32 classId = ReadInt(pScript);
    g_samp->RequestClass(classId);
    return 0;
}

// 0AFC=4,samp send_scm_event %3d% car %1d% param1 %2d% param2 %4d%
static int8 CmdSendScmEvent(CScript* pScript)
{
    CollectParams(pScript, 4);
    CBitStream bs;
    bs.Write((uint32)ScriptParams[0]);
    bs.Write((uint32)ScriptParams[2]);
    bs.Write((uint32)ScriptParams[3]);
    bs.Write((uint32)ScriptParams[1]);
    SendRpc(RPC_ScmEvent, bs, RESAMP_RELIABLE_SEQUENCED);
    return 0;
}

// 0AFD=1,samp set_special_action %1d%
static int8 CmdSetSpecialAction(CScript* pScript)
{
    int32 action = ReadInt(pScript);
    g_samp->SetSpecialAction(action);
    return 0;
}

// 0AFE=2,samp send_death_by_player %1d% reason %2d%
static int8 CmdSendDeathByPlayer(CScript* pScript)
{
    CollectParams(pScript, 2);
    CBitStream bs;
    bs.Write((uint8)ScriptParams[1]);
    bs.Write((uint16)ScriptParams[0]);
    SendRpc(RPC_Death, bs);
    return 0;
}

// 0AFF=2,  %2d% = samp get_car_handle_by_id %1d%
static int8 CmdGetCarById(CScript* pScript)
{
    int32 handle = g_samp->GetHandle(RESAMP_ENTITY_VEHICLE, ReadInt(pScript));
    WriteInt(pScript, handle);
    SetCondition(pScript, handle != -1);
    return 0;
}

// 0B20=2,  %2d% = samp get_actor_handle_by_samp_player_id %1d%
static int8 CmdGetPlayerCharById(CScript* pScript)
{
    int32 handle = g_samp->GetHandle(RESAMP_ENTITY_PED, ReadInt(pScript));
    WriteInt(pScript, handle);
    SetCondition(pScript, handle != -1);
    return 0;
}

// 0B21=0,  samp is_chat_opened
static int8 CmdIsChatInputVisible(CScript* pScript)
{
    SetCondition(pScript, g_screen->IsChatInputOpen());
    return 0;
}

// 0B22=2,samp set_send_rate %1d% to %2d%
static int8 CmdSetSendRate(CScript* pScript)
{
    // samp's on foot, in car and firing rates
    CollectParams(pScript, 2);
    g_samp->SetSendRate((eReSAMPSendRate)ScriptParams[0], ScriptParams[1]);
    return 0;
}

// 0B23=1,  samp is_player_connected %1d%
static int8 CmdIsPlayerConnected(CScript* pScript)
{
    int32 id = ReadInt(pScript);
    SetCondition(pScript, id != g_samp->GetLocalPlayer() && g_samp->IsPlayerConnected(id));
    return 0;
}

// 0B25=2,%2d% = samp get_player_health %1d%
static int8 CmdGetPlayerHealth(CScript* pScript)
{
    WriteInt(pScript, (int32)g_samp->GetPlayerHealth(ReadInt(pScript)));
    return 0;
}

// 0B26=2,%2d% = samp get_player_armour %1d%
static int8 CmdGetPlayerArmour(CScript* pScript)
{
    WriteInt(pScript, (int32)g_samp->GetPlayerArmour(ReadInt(pScript)));
    return 0;
}

// 0B27=1,samp set_gamestate %1d%
static int8 CmdSetGameState(CScript* pScript)
{
    int32 state = ReadInt(pScript);
    // connecting: sampfuncs drops the connection instead, samp connects again
    if (state == RESAMP_GAME_CONNECTING)
        g_samp->Disconnect(50, false);
    else
        g_samp->SetGameState((eReSAMPGameState)state);
    return 0;
}

// 0B28=1,samp disconnect_with_reason %1d%
static int8 CmdDisconnect(CScript* pScript)
{
    g_samp->Disconnect(ReadInt(pScript) ? 0 : 500, true);
    return 0;
}

// 0B29=1,samp set_player_name %1d%
static int8 CmdSetMyNickname(CScript* pScript)
{
    g_samp->SetName(ReadString(pScript).c_str());
    return 0;
}

// 0B2A=2,%2d% = samp get_player_ping %1d%
static int8 CmdGetPlayerPing(CScript* pScript)
{
    int32 id = ReadInt(pScript);
    WriteInt(pScript, g_samp->GetPlayerPing(id));
    SetCondition(pScript, g_samp->IsPlayerConnected(id));
    return 0;
}

// 0B2B=2,%2d% = samp get_player_id_by_actor_handle %1d%
static int8 CmdGetPlayerId(CScript* pScript)
{
    int32 id = g_samp->GetId(RESAMP_ENTITY_PED, ReadInt(pScript));
    SetCondition(pScript, id != -1);
    WriteInt(pScript, id);
    return 0;
}

// 0B2C=2,%2d% = samp get_vehicle_id_by_car_handle %1d%
static int8 CmdGetCarId(CScript* pScript)
{
    int32 id = g_samp->GetId(RESAMP_ENTITY_VEHICLE, ReadInt(pScript));
    SetCondition(pScript, id != -1);
    WriteInt(pScript, id);
    return 0;
}

// 0B2F=4,samp get_streamed_out_player_pos %1d% store_to %2d% %3d% %4d%
static int8 CmdGetStreamedOutPlayerCoords(CScript* pScript)
{
    int32 id = ReadInt(pScript);
    // the markers sync's position, while the player isn't streamed in
    float pos[3];
    bool bResult = g_samp->GetPlayerMarker(id, pos) && pos[0] != 0.0f && pos[1] != 0.0f && !g_samp->IsPlayerStreamed(id);
    for (float value : pos)
        WriteFloat(pScript, value);
    SetCondition(pScript, bResult);
    return 0;
}

// 0B30=2,samp send_enter_vehicle %1d% passenger %2d%
static int8 CmdSendEnterCar(CScript* pScript)
{
    CollectParams(pScript, 2);
    g_samp->SendEnterVehicle(ScriptParams[0], ScriptParams[1] != 0);
    return 0;
}

// 0B31=1,samp send_exit_vehicle %1d%
static int8 CmdSendExitCar(CScript* pScript)
{
    int32 id = ReadInt(pScript);
    g_samp->SendExitVehicle(id);
    return 0;
}

// 0B32=0,samp send_spawn
static int8 CmdSendSpawn(CScript* pScript)
{
    CBitStream bs;
    SendRpc(RPC_Spawn, bs);
    return 0;
}

// 0B33=5,samp send_vehicle_damage %1d% panel %2d% doors %3d% lights %4d% tires %5d%
static int8 CmdSendDamageCar(CScript* pScript)
{
    CollectParams(pScript, 5);
    CBitStream bs;
    bs.Write((uint16)ScriptParams[0]);
    bs.Write((uint32)ScriptParams[1]);
    bs.Write((uint32)ScriptParams[2]);
    bs.Write((uint8)ScriptParams[3]);
    bs.Write((uint8)ScriptParams[4]);
    SendRpc(RPC_DamageVehicle, bs, RESAMP_RELIABLE);
    return 0;
}

// chat commands

struct tChatCommand
{
    CScript* pScript;
    int32 label;
    std::string description;
};

static std::map<std::string, tChatCommand> s_ChatCommands;
static void OnChatCommand(void*, const char* pName, const char* pParams)
{
    auto it = s_ChatCommands.find(pName);
    if (it == s_ChatCommands.end())
        return;
    tChatCommand command = it->second;
    SetCommandParams(pParams);
    RunCallback(command.pScript, command.label);
}

static void RemoveChatCommand(const std::string& name)
{
    s_ChatCommands.erase(name);
    g_samp->RemoveChatCommand(name.c_str(), &s_ChatCommands);
}

// 0B34=2,samp register_client_command %1s% to_label %2p%
static int8 CmdRegisterChatCommand(CScript* pScript)
{
    std::string name = ToLower(ReadString(pScript));
    int32 label = ReadInt(pScript);
    bool bResult = g_samp->AddChatCommand(name.c_str(), &s_ChatCommands, OnChatCommand);
    if (bResult)
        s_ChatCommands[name] = {pScript, label, ""};
    SetCondition(pScript, bResult);
    return 0;
}

// 0B35=1,samp %1d% = get_last_command_params
static int8 CmdGetCommandParams(CScript* pScript)
{
    uint32 address = GetCommandParamsAddress();
    WriteInt(pScript, (int32)address);
    SetCondition(pScript, g_memory->Read(address, 1) != 0);
    return 0;
}

// 0B43=0,samp cmd_ret
static int8 CmdCommandReturn(CScript* pScript)
{
    EndCallback(pScript, CALLBACK_COMMAND_RETURN);
    return 0;
}

// 0B63=1,samp unregister_client_command %1d%
static int8 CmdUnregisterChatCommand(CScript* pScript)
{
    std::string name = ToLower(ReadString(pScript));
    bool bResult = s_ChatCommands.count(name) != 0;
    if (bResult)
        RemoveChatCommand(name);
    SetCondition(pScript, bResult);
    return 0;
}

// 0C7F=2,samp set_client_command_description %1d% text %2d%
static int8 CmdSetChatCommandDescription(CScript* pScript)
{
    std::string name = ToLower(ReadString(pScript));
    std::string description = ReadString(pScript);
    auto it = s_ChatCommands.find(name);
    if (it != s_ChatCommands.end())
        it->second.description = description;
    return 0;
}

// 0C8F=1,samp process_chat_input %1d%
static int8 CmdProcessChatInput(CScript* pScript)
{
    g_screen->ProcessChatInput(ReadString(pScript).c_str());
    return 0;
}

// 0C90=1,  samp is_client_command_defined %1d%
static int8 CmdIsChatCommandHooked(CScript* pScript)
{
    SetCondition(pScript, g_samp->HasChatCommand(ReadString(pScript).c_str()));
    return 0;
}

// players

// 0B36=2,%2d% = samp get_player_nickname %1d%
static int8 CmdGetPlayerNickname(CScript* pScript)
{
    const char* pName = g_samp->GetPlayerName(ReadInt(pScript));
    WriteInt(pScript, pName ? (int32)StringPointer(pName) : 0);
    return 0;
}

// 0B37=2,%2d% = samp get_player_color %1d%
static int8 CmdGetPlayerColor(CScript* pScript)
{
    // samp's GetPlayerColor: argb, the local player's too
    WriteInt(pScript, (int32)g_samp->GetPlayerColor(ReadInt(pScript)));
    return 0;
}

// 0B57=2,%2d% = samp get_player_anim_id %1d%
static int8 CmdGetPlayerAnimation(CScript* pScript)
{
    int32 anim = g_samp->GetPlayerAnimation(ReadInt(pScript));
    WriteInt(pScript, anim);
    SetCondition(pScript, anim != 0);
    return 0;
}

// 0B58=3,  samp get_animation_name_and_file_from_id %1d% file %2d% name %3d%
static int8 CmdGetAnimationName(CScript* pScript)
{
    const char* pCombined = g_samp->GetAnimationName(ReadInt(pScript));
    const char* pSeparator = pCombined ? strchr(pCombined, ':') : NULL;
    if (!pSeparator)
    {
        SkipArgs(pScript, 2);
        SetCondition(pScript, false);
        return 0;
    }
    std::string library(pCombined, pSeparator - pCombined);
    WriteStringArg(pScript, library.c_str());
    WriteStringArg(pScript, pSeparator + 1);
    SetCondition(pScript, true);
    return 0;
}

// 0B59=3,  %3d% = samp get_animation_id_by_name %2d% file %1d%
static int8 CmdGetAnimationId(CScript* pScript)
{
    std::string library = ReadString(pScript);
    std::string name = ReadString(pScript);
    int32 id = g_samp->FindAnimation(library.c_str(), name.c_str());
    WriteInt(pScript, id);
    SetCondition(pScript, id != -1);
    return 0;
}

// 0B5C=1,  samp is_player_paused %1d%
static int8 CmdIsPlayerPaused(CScript* pScript)
{
    SetCondition(pScript, g_samp->IsPlayerPaused(ReadInt(pScript)));
    return 0;
}

// 0B61=0,  samp is_local_player_spawned
static int8 CmdIsMyPlayerSpawned(CScript* pScript)
{
    SetCondition(pScript, g_samp->IsSpawned());
    return 0;
}

// 0B62=2,  %2d% = samp get_player_special_action %1d%
static int8 CmdGetPlayerSpecialAction(CScript* pScript)
{
    int32 id = ReadInt(pScript);
    WriteInt(pScript, g_samp->GetPlayerSpecialAction(id));
    SetCondition(pScript, g_samp->IsPlayerStreamed(id));
    return 0;
}

// 0B64=1,  samp is_player_npc %1d%
static int8 CmdIsPlayerNpc(CScript* pScript)
{
    SetCondition(pScript, g_samp->IsPlayerNpc(ReadInt(pScript)));
    return 0;
}

// 0B65=2,  %2d% = samp get_player_score %1d%
static int8 CmdGetPlayerScore(CScript* pScript)
{
    int32 id = ReadInt(pScript);
    WriteInt(pScript, g_samp->GetPlayerScore(id));
    SetCondition(pScript, g_samp->IsPlayerConnected(id));
    return 0;
}

// a remote player's id
static bool IsRemotePlayer(int32 id, bool bStreamed)
{
    return id != g_samp->GetLocalPlayer() && (bStreamed ? g_samp->IsPlayerStreamed(id) : g_samp->IsPlayerConnected(id));
}

// 0C8A=2,  %2d% = samp get_max_player_id streamed_only %1d%
static int8 CmdGetMaxPlayerId(CScript* pScript)
{
    bool bStreamed = ReadInt(pScript) != 0;
    int32 maxId = SAMP_MAX_PLAYERS - 1;
    while (maxId >= 0 && !IsRemotePlayer(maxId, bStreamed))
        maxId--;
    WriteInt(pScript, maxId);
    SetCondition(pScript, maxId != -1);
    return 0;
}

// 0C8B=2,%2d% = samp get_player_count streamed_only %1d%
static int8 CmdGetPlayerCount(CScript* pScript)
{
    bool bStreamed = ReadInt(pScript) != 0;
    int32 count = 0;
    for (int32 id = 0; id < SAMP_MAX_PLAYERS; id++)
        count += IsRemotePlayer(id, bStreamed);
    WriteInt(pScript, count);
    return 0;
}

// sync data (0BBA-0BBE): a copy of the remote player's last sync into the script's memory

static int8 StorePlayerData(CScript* pScript, eReSAMPSync type)
{
    int32 id = ReadInt(pScript);
    uint32 address = (uint32)ReadInt(pScript);
    uint32 size = 0;
    const void* pData = g_samp->GetPlayerSync(id, type, &size);
    uint8* pDest = pData && address ? GetMemory(address, size, NULL, true) : NULL;
    if (pDest)
        memcpy(pDest, pData, size);
    SetCondition(pScript, pDest != NULL);
    return 0;
}

// 0BBA=2,  samp store_player_onfoot_data %1d% to %2d%
static int8 CmdStoreOnFootData(CScript* pScript)
{
    return StorePlayerData(pScript, RESAMP_SYNC_ONFOOT);
}

// 0BBB=2,  samp store_player_incar_data %1d% to %2d%
static int8 CmdStoreInCarData(CScript* pScript)
{
    return StorePlayerData(pScript, RESAMP_SYNC_INCAR);
}

// 0BBC=2,  samp store_player_passenger_data %1d% to %2d%
static int8 CmdStorePassengerData(CScript* pScript)
{
    return StorePlayerData(pScript, RESAMP_SYNC_PASSENGER);
}

// 0BBD=2,  samp store_player_trailer_data %1d% to %2d%
static int8 CmdStoreTrailerData(CScript* pScript)
{
    return StorePlayerData(pScript, RESAMP_SYNC_TRAILER);
}

// 0BBE=2,  samp store_player_aim_data %1d% to %2d%
static int8 CmdStoreAimData(CScript* pScript)
{
    return StorePlayerData(pScript, RESAMP_SYNC_AIM);
}

// sends: a packet id and the script's struct as it lies in its memory

static int8 SendSyncData(CScript* pScript, uint8 packetId, size_t size, eReSAMPReliability reliability, int32 channel)
{
    uint32 address = (uint32)ReadInt(pScript);
    const uint8* pData = address ? GetMemory(address, size) : NULL;
    if (!pData)
        return 0;
    CBitStream bs;
    bs.Write(packetId);
    bs.Write((const char*)pData, size);
    SendPacket(bs, reliability, channel);
    return 0;
}

// 0BC0=1,samp send_onfoot_data %1d%
static int8 CmdSendOnFootData(CScript* pScript)
{
    return SendSyncData(pScript, PACKET_PLAYER_SYNC, ONFOOT_SYNC_SIZE, RESAMP_UNRELIABLE_SEQUENCED, 1);
}

// 0BC1=1,samp send_incar_data %1d%
static int8 CmdSendInCarData(CScript* pScript)
{
    return SendSyncData(pScript, PACKET_VEHICLE_SYNC, INCAR_SYNC_SIZE, RESAMP_UNRELIABLE_SEQUENCED, 1);
}

// 0BC2=1,samp send_passenger_data %1d%
static int8 CmdSendPassengerData(CScript* pScript)
{
    return SendSyncData(pScript, PACKET_PASSENGER_SYNC, PASSENGER_SYNC_SIZE, RESAMP_UNRELIABLE_SEQUENCED, 1);
}

// 0BC3=1,samp send_aim_data %1d%
static int8 CmdSendAimData(CScript* pScript)
{
    return SendSyncData(pScript, PACKET_AIM_SYNC, AIM_SYNC_SIZE, RESAMP_UNRELIABLE_SEQUENCED, 1);
}

// 0BC4=1,samp send_bullet_data %1d%
static int8 CmdSendBulletData(CScript* pScript)
{
    return SendSyncData(pScript, PACKET_BULLET_SYNC, BULLET_SYNC_SIZE, RESAMP_UNRELIABLE_SEQUENCED, 0);
}

// 0BC5=1,samp send_trailer_data %1d%
static int8 CmdSendTrailerData(CScript* pScript)
{
    return SendSyncData(pScript, PACKET_TRAILER_SYNC, TRAILER_SYNC_SIZE, RESAMP_UNRELIABLE_SEQUENCED, 1);
}

// 0BC6=1,samp send_unoccupied_data %1d%
static int8 CmdSendUnoccupiedData(CScript* pScript)
{
    return SendSyncData(pScript, PACKET_UNOCCUPIED_SYNC, UNOCCUPIED_SYNC_SIZE, RESAMP_UNRELIABLE_SEQUENCED, 1);
}

// 0BC7=1,samp send_spectator_data %1d%
static int8 CmdSendSpectatorData(CScript* pScript)
{
    return SendSyncData(pScript, PACKET_SPECTATOR_SYNC, SPECTATOR_SYNC_SIZE, RESAMP_UNRELIABLE, 1);
}

// 0BBF=1,samp send_rcon_command %1d%
static int8 CmdSendRconCommand(CScript* pScript)
{
    std::string command = ReadString(pScript);
    CBitStream bs;
    bs.Write((uint8)PACKET_RCON_COMMAND);
    bs.Write((uint32)command.size());
    bs.Write(command.c_str(), command.size());
    SendPacket(bs, RESAMP_RELIABLE, 0);
    return 0;
}

// 0BC8=2,samp send_click_player %1d% source %2d%
static int8 CmdSendClickPlayer(CScript* pScript)
{
    CollectParams(pScript, 2);
    CBitStream bs;
    bs.Write((uint16)ScriptParams[0]);
    bs.Write((uint8)ScriptParams[1]);
    SendRpc(RPC_ClickPlayer, bs);
    return 0;
}

// 0BC9=4,samp send_dialog_response id %1d% button %2d% listitem %3d% input %4d%
static int8 CmdSendDialogResponse(CScript* pScript)
{
    CollectParams(pScript, 3);
    int32 dialogId = ScriptParams[0];
    int32 button = ScriptParams[1];
    int32 listItem = ScriptParams[2];
    std::string input = ReadString(pScript);
    uint8 length = (uint8)std::min(input.size(), (size_t)255);
    CBitStream bs;
    bs.Write((uint16)dialogId);
    bs.Write((uint8)button);
    bs.Write((uint16)listItem);
    bs.Write(length);
    bs.Write(input.c_str(), length);
    SendRpc(RPC_DialogResponse, bs);
    return 0;
}

// 0BCA=1,samp send_click_textdraw %1d%
static int8 CmdSendClickTextDraw(CScript* pScript)
{
    int32 id = ReadInt(pScript);
    CBitStream bs;
    bs.Write((uint16)id);
    SendRpc(RPC_ClickTextDraw, bs);
    return 0;
}

// 0BCB=4,samp send_give_damage_to_player %1d% damage %2d% weapon %3d% bodypart %4d%
static int8 CmdSendGiveDamage(CScript* pScript)
{
    CollectParams(pScript, 4);
    g_samp->SendDamage(ScriptParams[0], *(float*)&ScriptParams[1], ScriptParams[2], ScriptParams[3], false);
    return 0;
}

// 0BCC=4,samp send_take_damage_from_player %1d% damage %2d% weapon %3d% bodypart %4d%
static int8 CmdSendTakeDamage(CScript* pScript)
{
    CollectParams(pScript, 4);
    g_samp->SendDamage(ScriptParams[0], *(float*)&ScriptParams[1], ScriptParams[2], ScriptParams[3], true);
    return 0;
}

// 0BCD=9,samp send_edit_object playerobject %1d% objectid %2d% response %3d% pos %4d% %5d% %6d% rot %7d% %8d% %9d%
static int8 CmdSendEditObject(CScript* pScript)
{
    CollectParams(pScript, 9);
    CBitStream bs;
    bs.Write(ScriptParams[0] != 0);
    bs.Write((uint16)ScriptParams[1]);
    bs.Write((uint32)ScriptParams[2]);
    for (int32 i = 3; i < 9; i++)
        bs.Write(*(float*)&ScriptParams[i]);
    SendRpc(RPC_EditObject, bs);
    return 0;
}

// 0BCE=13,samp send_edit_attached_object response %1d% index %2d% model %3d% bone %4d% offset %5d% %6d% %7d% rot %8d% %9d% %10d% scale %11d% %12d% %13d%
static int8 CmdSendEditAttachedObject(CScript* pScript)
{
    CollectParams(pScript, 13);
    CBitStream bs;
    bs.Write((uint32)ScriptParams[0]);
    bs.Write((uint32)ScriptParams[1]);
    // samp's attached object: model, bone, offset, rotation, scale, two colours sampfuncs leaves at 0
    bs.Write((uint32)ScriptParams[2]);
    bs.Write((uint32)ScriptParams[3]);
    for (int32 i = 4; i < 13; i++)
        bs.Write(*(float*)&ScriptParams[i]);
    bs.Write((uint32)0);
    bs.Write((uint32)0);
    SendRpc(RPC_EditAttachedObject, bs);
    return 0;
}

// 0BCF=1,samp send_interior_change %1d%
static int8 CmdSendInteriorChange(CScript* pScript)
{
    int32 interior = ReadInt(pScript);
    g_samp->SendInterior(interior);
    return 0;
}

// 0BD0=0,samp send_request_spawn
static int8 CmdSendRequestSpawn(CScript* pScript)
{
    g_samp->RequestSpawn();
    return 0;
}

// 0BD1=1,samp send_pickedup_pickup %1d%
static int8 CmdSendPickedUpPickup(CScript* pScript)
{
    int32 id = ReadInt(pScript);
    CBitStream bs;
    bs.Write(id);
    SendRpc(RPC_PickedUpPickup, bs);
    return 0;
}

// 0BD2=1,samp send_menu_select_row %1d%
static int8 CmdSendMenuSelectRow(CScript* pScript)
{
    int32 row = ReadInt(pScript);
    CBitStream bs;
    bs.Write((uint8)row);
    SendRpc(RPC_MenuSelect, bs, RESAMP_RELIABLE);
    return 0;
}

// 0BD3=0,samp send_menu_quit
static int8 CmdSendQuitMenu(CScript* pScript)
{
    CBitStream bs;
    SendRpc(RPC_MenuQuit, bs, RESAMP_RELIABLE);
    return 0;
}

// 0BD4=1,samp send_vehicle_destroyed %1d%
static int8 CmdSendCarDestroyed(CScript* pScript)
{
    int32 id = ReadInt(pScript);
    CBitStream bs;
    bs.Write((uint16)id);
    SendRpc(RPC_VehicleDestroyed, bs, RESAMP_RELIABLE_SEQUENCED);
    return 0;
}

// forced syncs (0C81-0C88): the local player's sends, now

// 0C81=1,samp force_vehicle_sync %1d%
static int8 CmdForceDrivingSync(CScript* pScript)
{
    ReadInt(pScript);
    g_samp->SendSync(RESAMP_SYNC_INCAR, 0, 0);
    return 0;
}

// 0C82=2,samp force_unoccupied_sync_id %1d% seat %2d%
static int8 CmdForceUnoccupiedSync(CScript* pScript)
{
    CollectParams(pScript, 2);
    g_samp->SendSync(RESAMP_SYNC_UNOCCUPIED, ScriptParams[0], ScriptParams[1]);
    return 0;
}

// 0C83=0,samp force_onfoot_sync
static int8 CmdForceOnFootSync(CScript* pScript)
{
    g_samp->SendSync(RESAMP_SYNC_ONFOOT, 0, 0);
    return 0;
}

// 0C84=0,samp force_aim_sync
static int8 CmdForceAimSync(CScript* pScript)
{
    g_samp->SendSync(RESAMP_SYNC_AIM, 0, 0);
    return 0;
}

// 0C85=1,samp force_trailer_sync %1d%
static int8 CmdForceTrailerSync(CScript* pScript)
{
    int32 id = ReadInt(pScript);
    g_samp->SendSync(RESAMP_SYNC_TRAILER, id, 0);
    return 0;
}

// 0C86=2,samp force_passenger_sync_id %1d% seat %2d%
static int8 CmdForcePassengerSync(CScript* pScript)
{
    CollectParams(pScript, 2);
    g_samp->SendSync(RESAMP_SYNC_PASSENGER, 0, 0);
    return 0;
}

// 0C87=0,samp force_stats_sync
static int8 CmdForceStatsSync(CScript* pScript)
{
    g_samp->SendSync(RESAMP_SYNC_STATS, 0, 0);
    return 0;
}

// 0C88=0,samp force_weapons_sync
static int8 CmdForceWeaponsSync(CScript* pScript)
{
    g_samp->SendSync(RESAMP_SYNC_WEAPONS, 0, 0);
    return 0;
}

// server

// 0B38=2,samp connect_to_server %1d% port %2d%
static int8 CmdConnect(CScript* pScript)
{
    std::string host = ReadString(pScript);
    g_samp->Connect(host.c_str(), ReadInt(pScript));
    return 0;
}

// 0B39=2,samp get_current_server_address %1d% port %2d%
static int8 CmdGetServerAddress(CScript* pScript)
{
    int32 port = 0;
    WriteStringArg(pScript, g_samp->GetServerAddress(&port));
    WriteInt(pScript, port);
    return 0;
}

// 0B3A=1,samp get_current_server_name %1d%
static int8 CmdGetServerName(CScript* pScript)
{
    WriteStringArg(pScript, g_samp->GetServerName());
    return 0;
}

// 0B4F=1,%1d% = samp get_gamestate
static int8 CmdGetGameState(CScript* pScript)
{
    WriteInt(pScript, g_samp->GetGameState());
    return 0;
}

void RegisterSampCommands()
{
    static const tCommand s_aCommands[] = {
        {0x0AF6, CmdForceSpawn},
        {0x0AF8, CmdAddMessageToChat},
        {0x0AF9, CmdSendChat},
        {0x0AFA, CmdIsSampAvailable},
        {0x0AFB, CmdRequestClass},
        {0x0AFC, CmdSendScmEvent},
        {0x0AFD, CmdSetSpecialAction},
        {0x0AFE, CmdSendDeathByPlayer},
        {0x0AFF, CmdGetCarById},
        {0x0B20, CmdGetPlayerCharById},
        {0x0B21, CmdIsChatInputVisible},
        {0x0B22, CmdSetSendRate},
        {0x0B23, CmdIsPlayerConnected},
        {0x0B25, CmdGetPlayerHealth},
        {0x0B26, CmdGetPlayerArmour},
        {0x0B27, CmdSetGameState},
        {0x0B28, CmdDisconnect},
        {0x0B29, CmdSetMyNickname},
        {0x0B2A, CmdGetPlayerPing},
        {0x0B2B, CmdGetPlayerId},
        {0x0B2C, CmdGetCarId},
        {0x0B2F, CmdGetStreamedOutPlayerCoords},
        {0x0B30, CmdSendEnterCar},
        {0x0B31, CmdSendExitCar},
        {0x0B32, CmdSendSpawn},
        {0x0B33, CmdSendDamageCar},
        {0x0B34, CmdRegisterChatCommand},
        {0x0B35, CmdGetCommandParams},
        {0x0B36, CmdGetPlayerNickname},
        {0x0B37, CmdGetPlayerColor},
        {0x0B38, CmdConnect},
        {0x0B39, CmdGetServerAddress},
        {0x0B3A, CmdGetServerName},
        {0x0B43, CmdCommandReturn},
        {0x0B4F, CmdGetGameState},
        {0x0B57, CmdGetPlayerAnimation},
        {0x0B58, CmdGetAnimationName},
        {0x0B59, CmdGetAnimationId},
        {0x0B5C, CmdIsPlayerPaused},
        {0x0B61, CmdIsMyPlayerSpawned},
        {0x0B62, CmdGetPlayerSpecialAction},
        {0x0B63, CmdUnregisterChatCommand},
        {0x0B64, CmdIsPlayerNpc},
        {0x0B65, CmdGetPlayerScore},
        {0x0BBA, CmdStoreOnFootData},
        {0x0BBB, CmdStoreInCarData},
        {0x0BBC, CmdStorePassengerData},
        {0x0BBD, CmdStoreTrailerData},
        {0x0BBE, CmdStoreAimData},
        {0x0BBF, CmdSendRconCommand},
        {0x0BC0, CmdSendOnFootData},
        {0x0BC1, CmdSendInCarData},
        {0x0BC2, CmdSendPassengerData},
        {0x0BC3, CmdSendAimData},
        {0x0BC4, CmdSendBulletData},
        {0x0BC5, CmdSendTrailerData},
        {0x0BC6, CmdSendUnoccupiedData},
        {0x0BC7, CmdSendSpectatorData},
        {0x0BC8, CmdSendClickPlayer},
        {0x0BC9, CmdSendDialogResponse},
        {0x0BCA, CmdSendClickTextDraw},
        {0x0BCB, CmdSendGiveDamage},
        {0x0BCC, CmdSendTakeDamage},
        {0x0BCD, CmdSendEditObject},
        {0x0BCE, CmdSendEditAttachedObject},
        {0x0BCF, CmdSendInteriorChange},
        {0x0BD0, CmdSendRequestSpawn},
        {0x0BD1, CmdSendPickedUpPickup},
        {0x0BD2, CmdSendMenuSelectRow},
        {0x0BD3, CmdSendQuitMenu},
        {0x0BD4, CmdSendCarDestroyed},
        {0x0C7F, CmdSetChatCommandDescription},
        {0x0C81, CmdForceDrivingSync},
        {0x0C82, CmdForceUnoccupiedSync},
        {0x0C83, CmdForceOnFootSync},
        {0x0C84, CmdForceAimSync},
        {0x0C85, CmdForceTrailerSync},
        {0x0C86, CmdForcePassengerSync},
        {0x0C87, CmdForceStatsSync},
        {0x0C88, CmdForceWeaponsSync},
        {0x0C8A, CmdGetMaxPlayerId},
        {0x0C8B, CmdGetPlayerCount},
        {0x0C8F, CmdProcessChatInput},
        {0x0C90, CmdIsChatCommandHooked},
    };
    RegisterCommands(s_aCommands);
}

void SampScriptEnded(CScript* pScript)
{
    std::vector<std::string> commands;
    for (auto& it : s_ChatCommands)
    {
        if (it.second.pScript == pScript)
            commands.push_back(it.first);
    }
    for (const std::string& name : commands)
        RemoveChatCommand(name);
}

void SampStop()
{
    s_ChatCommands.clear();
    g_samp->RemoveChatCommands(&s_ChatCommands);
}
