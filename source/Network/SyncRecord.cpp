#include "SyncRecord.h"

#include "../Core/Console.h"
#include "../Core/Log.h"
#include "../Core/Platform/platform.h"
#include "../Core/Timer.h"
#include "../GUI/ClientConfig.h"
#include "../Vehicles/Vehicle.h"
#include "NetGame.h"
#include "Pools/PlayerPool.h"
#include "Pools/VehiclePool.h"

#include <map>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

#define REC_VERSION 1000

// a .rec is the version and the type, then the time in ms and the sync's structure as it is, over and over
enum eRecType
{
    REC_DRIVER = 1,
    REC_ONFOOT = 2,
};

static_assert(sizeof(ONFOOT_SYNC_DATA) == 68 && sizeof(INCAR_SYNC_DATA) == 63, "the server reads them as they are");

struct SRecTrack
{
    std::string name;            // the player's
    std::string file;
    eRecType type;
    uint16 nVehicle;
    int32 nModel;            // the vehicle's, a .rec doesn't have it
    uint32 nRecords;
    std::vector<uint8> data;            // not in the file yet
};

static bool s_bOn;
static uint32 s_nStart;
static int32 s_nNumber;            // the folder's name
static std::string s_directory;
static std::map<uint16, SRecTrack> s_tracks;
static std::string s_list;
static uint32 s_nFiles;

// many players' files would be too many open ones: each is written in parts
static void Flush(SRecTrack& track)
{
    if (track.data.empty())
        return;
    FILE* pFile = GameFOpen((s_directory + "\\" + track.file).c_str(), "ab");
    if (pFile)
    {
        fwrite(track.data.data(), 1, track.data.size(), pFile);
        fclose(pFile);
    }
    track.data.clear();
}

static void Close(SRecTrack& track)
{
    Flush(track);
    char szLine[256];
    if (track.type == REC_DRIVER)
        snprintf(szLine, sizeof(szLine), "%s driver, model %d, %u records\n", track.file.c_str(), track.nModel, track.nRecords);
    else
        snprintf(szLine, sizeof(szLine), "%s on foot, %u records\n", track.file.c_str(), track.nRecords);
    s_list += szLine;
}

static void Append(std::vector<uint8>& data, const void* pData, size_t size)
{
    data.insert(data.end(), (const uint8*)pData, (const uint8*)pData + size);
}

// the names are the server's word: only what sa-mp lets a name have gets to a path
static std::string GetFileName(const std::string& name)
{
    std::string file = name.substr(0, 32);
    for (char& c : file)
    {
        const bool bLetter = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
        if (!bLetter && !strchr("[]()$@._=", c))
            c = '_';
    }
    for (int32 i = 1;; i++)
    {
        const std::string result = (i == 1 ? file : file + "_" + std::to_string(i)) + ".rec";
        if (!PathExists((s_directory + "\\" + result).c_str()))
            return result;
    }
}

static void Add(uint16 nPlayer, eRecType type, uint16 nVehicle, const void* pSync, size_t size)
{
    // some 400 records
    const size_t FLUSH_SIZE = 32 * 1024;
    if (!s_bOn || !pNetGame)
        return;
    CPlayerPool* pPool = pNetGame->GetPlayerPool();
    const char* pName = nPlayer == INVALID_PLAYER_ID ? pPool->GetLocalPlayerName() : pPool->GetPlayerName(nPlayer);
    if (!pName || !*pName)
        return;

    auto it = s_tracks.find(nPlayer);
    if (it != s_tracks.end() && (it->second.type != type || it->second.nVehicle != nVehicle || it->second.name != pName))
    {
        Close(it->second);
        s_tracks.erase(it);
        it = s_tracks.end();
    }
    if (it == s_tracks.end())
    {
        SRecTrack track = {pName, GetFileName(pName), type, nVehicle, 0, 0, {}};
        const int32 aHead[] = {REC_VERSION, type};
        Append(track.data, aHead, sizeof(aHead));
        // it takes the name
        Flush(track);
        s_nFiles++;
        it = s_tracks.emplace(nPlayer, track).first;
    }

    SRecTrack& track = it->second;
    if (type == REC_DRIVER && track.nModel == 0)
    {
        if (CVehicle* pVehicle = pNetGame->GetVehiclePool()->GetAt(nVehicle))
            track.nModel = pVehicle->GetModelIndex();
    }
    const uint32 nTime = TickCount() - s_nStart;
    Append(track.data, &nTime, sizeof(nTime));
    Append(track.data, pSync, size);
    track.nRecords++;
    if (track.data.size() >= FLUSH_SIZE)
        Flush(track);
}

static void CmdSyncRecord(const char*)
{
    if (s_bOn)
        CSyncRecord::Stop();
    else
        CSyncRecord::Start();
}

void CSyncRecord::Init()
{
    CConsole::AddCommand("syncrecord", "record everyone's sync to .rec files in SAMP/syncrecord, once more to stop", CmdSyncRecord, true);
}

void CSyncRecord::Start()
{
    if (s_bOn)
        return;
    if (!pNetGame)
    {
        CLog::Print("! there's no server to record");
        return;
    }
    const std::string root = std::string(ClientGetDataDirectory()) + "\\syncrecord";
    if (!PathExists(root.c_str()))
        MakeDirectory(root.c_str());
    s_nNumber = 0;
    do
        s_directory = root + "\\" + std::to_string(++s_nNumber);
    while (PathExists(s_directory.c_str()));
    if (!MakeDirectory(s_directory.c_str()))
    {
        CLog::Print("! can't make the folder SAMP\\syncrecord\\%d", s_nNumber);
        return;
    }
    s_bOn = true;
    s_nStart = TickCount();
    s_nFiles = 0;
    s_list.clear();
    CLog::Print("recording the sync to SAMP\\syncrecord\\%d", s_nNumber);
}

void CSyncRecord::Stop()
{
    if (!s_bOn)
        return;
    for (auto& it : s_tracks)
        Close(it.second);
    s_tracks.clear();
    s_bOn = false;
    if (FILE* pFile = GameFOpen((s_directory + "\\list.txt").c_str(), "wb"))
    {
        fwrite(s_list.data(), 1, s_list.size(), pFile);
        fclose(pFile);
    }
    CLog::Print("the sync's recorded: %u s, %u files in SAMP\\syncrecord\\%d", (TickCount() - s_nStart) / 1000, s_nFiles, s_nNumber);
}

void CSyncRecord::Add(uint16 nPlayer, const ONFOOT_SYNC_DATA& sync)
{
    ONFOOT_SYNC_DATA data = sync;
    // on nothing: what comes has it as no vehicle, what's sent as 0
    if (data.wSurfInfo == INVALID_VEHICLE_ID)
        data.wSurfInfo = 0;
    ::Add(nPlayer, REC_ONFOOT, INVALID_VEHICLE_ID, &data, sizeof(data));
}

void CSyncRecord::Add(uint16 nPlayer, const INCAR_SYNC_DATA& sync)
{
    ::Add(nPlayer, REC_DRIVER, sync.VehicleID, &sync, sizeof(sync));
}
