// mod loader: std.bank and std.tracks, natively
#include "ModAudio.h"

#include "../Audio/AESoundManager.h"
#include "../Audio/Hardware/AEAudioHardware.h"
#include "../Core/CdStream.h"
#include "../Core/Platform/platform.h"
#include "../Core/_stl_extensions.h"
#include "ModFiles.h"
#include "ModLoader.h"

#include <atomic>
#include <condition_variable>
#include <mutex>
#include <thread>
#include <tuple>
#include <unordered_map>

#include <algorithm>
#include <map>
#include <set>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

struct tModAudioFile
{
    std::string path;
    int32 priority;
    std::string stamp; // its path, size and last write, to tell a change
};

struct tModWave
{
    std::string path;
    uint32 dataOffset;
    uint32 dataSize;
    uint16 frequency;
    int32 priority;
    std::string stamp;
};

// a run of a bank as the game reads it: from the pack (wavePath empty) or a wave, from source. The wave's path is a
// copy, a rescan makes gModWaves again
struct tBankPiece
{
    uint32 start;
    uint32 size;
    std::string wavePath;
    uint32 source;
};

// a bank with the mods' waves in: its header has their offsets, sizes and rates
struct tModBank
{
    tBankHeader header;
    std::vector<tBankPiece> pieces;
};

struct tBankSlotMemory
{
    char* pMemory;
    uint32 size;
};

// by lower case name
static std::map<std::string, tModAudioFile> gModSfxPaks;
static std::map<std::string, tModAudioFile> gModStreamPaks;
static std::map<std::string, tModAudioFile> gModConfigFiles;
// by lower case pack, bank in the pack (1 based) and sound (0 based)
static std::map<std::tuple<std::string, uint32, uint32>, tModWave> gModWaves;

static std::vector<std::string> gSfxPakNames; // lower case, PakFiles.dat's order
static std::vector<std::string> gSfxPakPaths;
static std::map<int32, tModBank> gModBanks; // by bank
// the banks' waves as they were built, by bank, to tell which a rescan changes
static std::map<int32, std::string> gBankStamps;
// BankLkup.dat's lookups before the mods' waves changed their sizes
static std::vector<tBankLookup> gStockBankLookup;
static const tBankLookup* gpBankLookup;
static int16 gNumBanks;
static std::vector<tBankSlotMemory> gBankSlotMemory;
static std::vector<char*> gOldBankSlotMemory;

// the bank reader, the cd stream channel's stand-in
static std::thread gBankReader;
static std::mutex gBankReaderMutex;
static std::condition_variable gBankReaderCondition;
static std::atomic<bool> gbBankReading;
static bool gbBankReadQueued;
static bool gbBankReaderQuit;
static int16 gBankReadBank;
static uint32 gBankReadOffset;
static uint32 gBankReadSize;
static char* gpBankReadDest;
static std::vector<FILE*> gSfxPakFiles; // the reader's

// GetStreamPackPath's, by lower case name: the stream thread asks while a rescan changes them, the paths are kept
// for good
static std::mutex gStreamPakMutex;
static std::unordered_map<std::string, const char*> gStreamPakPaths;

const char* const gDefaultSfxPaks[] = {"feet", "genrl", "pain_a", "script", "spc_ea", "spc_fa", "spc_ga", "spc_na", "spc_pa"};
const char* const gDefaultStreamPaks[] = {"aa", "adverts", "ambience", "beats", "ch", "co", "cr", "cutscene", "ds", "hc", "mh", "mr", "nj", "re", "rg", "tk"};

// the last part of a path, lower case
static std::string GetLowerFilename(const char* pPath)
{
    const char* pName = pPath;
    for (const char* p = pPath; *p; p++)
    {
        if (*p == '\\' || *p == '/')
            pName = p + 1;
    }
    return ToLower(pName);
}

static bool IsInList(const std::string& name, const char* const* pList, size_t count)
{
    for (size_t i = 0; i < count; i++)
    {
        if (name == pList[i])
            return true;
    }
    return false;
}

static std::string GetFileStamp(const char* pAbsPath)
{
    uint64_t size = 0, time = 0;
    GetFileInfo(pAbsPath, &size, &time);
    return std::string(pAbsPath) + "|" + std::to_string(size) + "|" + std::to_string(time);
}

static void SetModFile(std::map<std::string, tModAudioFile>& files, const std::string& name, const CMod& mod, const char* pAbsPath)
{
    auto it = files.find(name);
    // later mods (higher priority) win
    if (it == files.end() || mod.priority >= it->second.priority)
        files[name] = {pAbsPath, mod.priority, GetFileStamp(pAbsPath)};
}

static uint32 ReadLE32(const unsigned char* p)
{
    return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32)p[3] << 24);
}

static uint16 ReadLE16(const unsigned char* p)
{
    return (uint16)(p[0] | (p[1] << 8));
}

// a riff wave's sound data, which must be mono pcm16 as the banks' are
static bool ReadWaveInfo(const char* pPath, tModWave& wave)
{
    FILE* file = GameFOpen(pPath, "rb");
    if (!file)
        return false;

    unsigned char header[12];
    bool bFormat = false, bValid = false;
    if (fread(header, 1, 12, file) == 12 && !memcmp(header, "RIFF", 4) && !memcmp(header + 8, "WAVE", 4))
    {
        uint32 position = 12;
        unsigned char chunk[8];
        while (fseek(file, (long)position, SEEK_SET) == 0 && fread(chunk, 1, 8, file) == 8)
        {
            uint32 size = ReadLE32(chunk + 4);
            if (!memcmp(chunk, "fmt ", 4))
            {
                unsigned char format[16];
                if (size < 16 || fread(format, 1, 16, file) != 16)
                    break;
                uint16 tag = ReadLE16(format);
                uint32 rate = ReadLE32(format + 4);
                // pcm, or extensible's (whose subformat isn't checked)
                if ((tag != 1 && tag != 0xfffe) || ReadLE16(format + 2) != 1 || ReadLE16(format + 14) != 16 || rate == 0 || rate > 0xffff)
                    break;
                wave.frequency = (uint16)rate;
                bFormat = true;
            }
            else if (!memcmp(chunk, "data", 4))
            {
                if (!bFormat)
                    break;
                long dataStart = (long)position + 8;
                fseek(file, 0, SEEK_END);
                long end = ftell(file);
                uint32 available = end > dataStart ? (uint32)(end - dataStart) : 0;
                wave.dataOffset = (uint32)dataStart;
                // whole samples, and no more than the file has
                wave.dataSize = std::min(size, available) & ~1u;
                bValid = true;
                break;
            }
            // chunks are word aligned
            uint32 next = position + 8 + size + (size & 1);
            if (next <= position)
                break;
            position = next;
        }
    }

    fclose(file);
    return bValid;
}

// <pack>/Bank_<n>/sound_<n>.wav, or Bank_<n>/sound_<n>.wav for GENRL's
static void AddModWave(const CMod& mod, const std::vector<std::string>& parts, const char* pAbsPath)
{
    unsigned int bank, sound;
    char end;
    size_t count = parts.size();
    if (count < 2 || sscanf(parts[count - 2].c_str(), "bank_%u%c", &bank, &end) != 1 || sscanf(parts[count - 1].c_str(), "sound_%u.wa%c", &sound, &end) != 2 || end != 'v')
        return;
    // both are counted from 1: bank_000 and sound_000 name nothing
    if (bank == 0 || sound == 0 || sound > SFX_BANK_MAX_SOUNDS)
    {
        CModLoader::Log("audio: \"%s\" names no sound, ignored", pAbsPath);
        return;
    }

    tModWave wave;
    if (!ReadWaveInfo(pAbsPath, wave))
    {
        CModLoader::Log("audio: \"%s\" isn't a mono pcm16 wave, ignored", pAbsPath);
        return;
    }
    wave.path = pAbsPath;
    wave.priority = mod.priority;
    wave.stamp = GetFileStamp(pAbsPath);

    std::string pack = count >= 3 ? parts[count - 3] : "genrl";
    auto key = std::make_tuple(pack, (uint32)bank, (uint32)(sound - 1));
    auto it = gModWaves.find(key);
    if (it == gModWaves.end() || mod.priority >= it->second.priority)
        gModWaves[key] = wave;
}

static void CollectModFile(const CMod& mod, const char* pRelPath, const char* pAbsPath, void*)
{
    // the path's parts, lower case
    std::vector<std::string> parts;
    const char* pStart = pRelPath;
    for (const char* p = pRelPath;; p++)
    {
        if (*p == '\\' || *p == '/' || *p == '\0')
        {
            if (p > pStart)
                parts.push_back(ToLower(std::string(pStart, p - pStart)));
            if (*p == '\0')
                break;
            pStart = p + 1;
        }
    }
    if (parts.empty())
        return;

    const std::string& name = parts.back();
    size_t dot = name.rfind('.');

    if (dot == std::string::npos)
    {
        // packs: any file without an extension under an SFX or STREAMS folder, or one with a default pack's name
        bool bInSfx = false, bInStreams = false;
        for (size_t i = 0; i + 1 < parts.size(); i++)
        {
            bInSfx |= parts[i] == "sfx";
            bInStreams |= parts[i] == "streams";
        }
        if (bInSfx || (!bInStreams && IsInList(name, gDefaultSfxPaks, sizeof(gDefaultSfxPaks) / sizeof(gDefaultSfxPaks[0]))))
            SetModFile(gModSfxPaks, name, mod, pAbsPath);
        else if (bInStreams || IsInList(name, gDefaultStreamPaks, sizeof(gDefaultStreamPaks) / sizeof(gDefaultStreamPaks[0])))
            SetModFile(gModStreamPaks, name, mod, pAbsPath);
    }
    else if (name == "banklkup.dat" || name == "bankslot.dat" || name == "pakfiles.dat" || name == "eventvol.dat" || name == "strmpaks.dat" || name == "traklkup.dat")
        SetModFile(gModConfigFiles, name, mod, pAbsPath);
    else if (name.compare(dot, std::string::npos, ".wav") == 0)
        AddModWave(mod, parts, pAbsPath);
}

static FILE* GetSfxPakFile(uint32 pack)
{
    if (pack >= gSfxPakPaths.size())
        return NULL;
    if (gSfxPakFiles.size() < gSfxPakPaths.size())
        gSfxPakFiles.resize(gSfxPakPaths.size(), NULL);
    if (!gSfxPakFiles[pack])
        gSfxPakFiles[pack] = GameFOpen(gSfxPakPaths[pack].c_str(), "rb");
    return gSfxPakFiles[pack];
}

static bool ReadFromFile(FILE* file, uint32 offset, char* pDest, uint32 size)
{
    return file && fseek(file, (long)offset, SEEK_SET) == 0 && fread(pDest, 1, size, file) == size;
}

// on the reader: what was read past the file's end or from a missing one is left zero
static void ReadBankData(int16 BankID, uint32 offset, char* pDest, uint32 size)
{
    memset(pDest, 0, size);
    if (BankID < 0 || BankID >= gNumBanks)
        return;

    const tBankLookup& lookup = gpBankLookup[BankID];
    auto it = gModBanks.find(BankID);
    if (it == gModBanks.end())
    {
        ReadFromFile(GetSfxPakFile(lookup.PackFile), lookup.FileOffset + offset, pDest, size);
        return;
    }

    const tModBank& bank = it->second;
    uint32 end = offset + size;
    if (offset < sizeof(tBankHeader))
        memcpy(pDest, (const char*)&bank.header + offset, std::min(end, (uint32)sizeof(tBankHeader)) - offset);

    for (const tBankPiece& piece : bank.pieces)
    {
        uint32 from = std::max(offset, piece.start);
        uint32 to = std::min(end, piece.start + piece.size);
        if (from >= to)
            continue;

        uint32 source = piece.source + (from - piece.start);
        if (!piece.wavePath.empty())
        {
            FILE* file = GameFOpen(piece.wavePath.c_str(), "rb");
            if (file)
            {
                ReadFromFile(file, source, pDest + (from - offset), to - from);
                fclose(file);
            }
        }
        else
            ReadFromFile(GetSfxPakFile(lookup.PackFile), source, pDest + (from - offset), to - from);
    }
}

static void BankReaderThread()
{
    std::unique_lock<std::mutex> lock(gBankReaderMutex);
    for (;;)
    {
        gBankReaderCondition.wait(lock, [] { return gbBankReadQueued || gbBankReaderQuit; });
        if (gbBankReaderQuit)
            break;

        gbBankReadQueued = false;
        lock.unlock();
        ReadBankData(gBankReadBank, gBankReadOffset, gpBankReadDest, gBankReadSize);
        lock.lock();
        gbBankReading = false;
    }
}

// a bank's sizes from its header: the sound's to the next's offset, the last's to the bank's end
static uint32 GetSoundSize(const tBankHeader& header, int sound, int numSounds, uint32 bankSize)
{
    uint32 offset = (uint32)header.Sounds[sound].BankOffset;
    uint32 next = sound < numSounds - 1 ? (uint32)header.Sounds[sound + 1].BankOffset : bankSize;
    return next > offset ? next - offset : 0;
}

static void BuildModBank(int32 BankID, tBankLookup& lookup, const std::map<uint32, const tModWave*>& waves)
{
    FILE* file = GameFOpen(gSfxPakPaths[lookup.PackFile].c_str(), "rb");
    tBankHeader original;
    bool bRead = file && fseek(file, (long)lookup.FileOffset, SEEK_SET) == 0 && fread(&original, sizeof(original), 1, file) == 1;
    if (file)
        fclose(file);
    if (!bRead)
    {
        CModLoader::Log("audio: can't read bank %d's header from \"%s\", its waves are ignored", BankID, gSfxPakPaths[lookup.PackFile].c_str());
        return;
    }

    int numSounds = std::max(0, std::min((int)original.NumSounds, SFX_BANK_MAX_SOUNDS));
    tModBank& bank = gModBanks[BankID];
    bank.header = original;

    uint32 size = 0;
    for (int i = 0; i < numSounds; i++)
    {
        tSound& sound = bank.header.Sounds[i];
        auto it = waves.find((uint32)i);
        const tModWave* pWave = it != waves.end() ? it->second : NULL;

        tBankPiece piece;
        piece.start = sizeof(tBankHeader) + size;
        if (pWave)
        {
            piece.wavePath = pWave->path;
            piece.size = pWave->dataSize;
            piece.source = pWave->dataOffset;
            sound.Frequency = pWave->frequency;
            // mod loader: a loop start past a shorter wave's end loops it whole
            if (sound.LoopStartOffset != -1 && (uint32)sound.LoopStartOffset * 2 >= piece.size)
                sound.LoopStartOffset = 0;
        }
        else
        {
            piece.size = GetSoundSize(original, i, numSounds, lookup.NumBytes);
            piece.source = lookup.FileOffset + sizeof(tBankHeader) + (uint32)original.Sounds[i].BankOffset;
        }
        sound.BankOffset = (int)size;
        size += piece.size;
        bank.pieces.push_back(piece);
    }

    for (auto& wave : waves)
    {
        if ((int)wave.first >= numSounds)
            CModLoader::Log("audio: \"%s\": the bank has %d sounds, ignored", wave.second->path.c_str(), numSounds);
    }

    lookup.NumBytes = size;
}

// the mods' waves by bank: those of a pack PakFiles.dat doesn't have go to GENRL's, where GENRL's own win
static std::map<int32, std::map<uint32, const tModWave*>> GetBankWaves(const tBankLookup* pLookup, int16 NumBanks)
{
    std::map<int32, std::map<uint32, const tModWave*>> waves;
    if (gModWaves.empty())
        return waves;

    std::map<std::pair<uint32, uint32>, std::map<uint32, const tModWave*>> packWaves;
    auto genrl = std::find(gSfxPakNames.begin(), gSfxPakNames.end(), "genrl");
    std::set<std::string> unknownPacks;
    for (int pass = 0; pass < 2; pass++)
    {
        for (auto& wave : gModWaves)
        {
            auto pack = std::find(gSfxPakNames.begin(), gSfxPakNames.end(), std::get<0>(wave.first));
            bool bKnown = pack != gSfxPakNames.end();
            if (bKnown != (pass == 0))
                continue;
            if (!bKnown)
            {
                if (unknownPacks.insert(std::get<0>(wave.first)).second)
                    CModLoader::Log("audio: no sfx pack \"%s\", its waves go to GENRL", std::get<0>(wave.first).c_str());
                if (genrl == gSfxPakNames.end())
                    continue;
                pack = genrl;
            }
            auto& sounds = packWaves[{(uint32)(pack - gSfxPakNames.begin()), std::get<1>(wave.first)}];
            sounds.emplace(std::get<2>(wave.first), &wave.second);
        }
    }

    // a bank's number in its pack counts from 1, in BankLkup.dat's order
    std::vector<uint32> packBanks(gSfxPakNames.size(), 0);
    for (int i = 0; i < NumBanks; i++)
    {
        uint32 pack = pLookup[i].PackFile;
        if (pack >= packBanks.size())
            continue;
        auto it = packWaves.find({pack, ++packBanks[pack]});
        if (it != packWaves.end())
            waves[i] = it->second;
    }
    return waves;
}

static std::string GetBankStamp(const std::map<uint32, const tModWave*>& waves)
{
    std::string stamp;
    for (const auto& wave : waves)
        stamp += std::to_string(wave.first) + ":" + wave.second->stamp + "\n";
    return stamp;
}

static void CollectModFiles()
{
    gModSfxPaks.clear();
    gModStreamPaks.clear();
    gModConfigFiles.clear();
    gModWaves.clear();
    if (CModLoader::IsActive())
        CModFiles::ForEachFile(CollectModFile, NULL);

    std::lock_guard<std::mutex> lock(gStreamPakMutex);
    gStreamPakPaths.clear();
    for (const auto& pak : gModStreamPaks)
        gStreamPakPaths[pak.first] = CModFiles::KeepString(pak.second.path);
}

// the files of a kind a rescan changed (added, gone, another mod's or written again)
static void LogChangedFiles(const std::map<std::string, tModAudioFile>& before, const std::map<std::string, tModAudioFile>& after, const char* pWhen)
{
    for (const auto& file : before)
    {
        auto it = after.find(file.first);
        if (it == after.end() || it->second.stamp != file.second.stamp)
            CModLoader::Log("audio: \"%s\" changed, it takes %s", file.second.path.c_str(), pWhen);
    }
    for (const auto& file : after)
    {
        if (!before.count(file.first))
            CModLoader::Log("audio: \"%s\" added, it takes %s", file.second.path.c_str(), pWhen);
    }
}

CModAudio ModAudio;

void CModAudio::Init()
{
    if (!CModLoader::IsPresent())
        return;

    CollectModFiles();
    g_pAEModFiles = this;

    // mod loader: the reader stands in with the folder there at all, so the waves a refresh adds are read as well
    m_bBankFiles = true;
}

void CModAudio::Rescan()
{
    if (!CModLoader::IsPresent())
        return;

    std::map<std::string, tModAudioFile> sfxPaks = gModSfxPaks;
    std::map<std::string, tModAudioFile> configFiles = gModConfigFiles;
    std::map<std::string, tModAudioFile> streamPaks = gModStreamPaks;
    CollectModFiles();

    // std.bank's: the packs are taken before the audio starts, the bank and stream tables too; a stream pack is
    // opened at each track, so the next one takes it
    LogChangedFiles(sfxPaks, gModSfxPaks, "a restart");
    LogChangedFiles(configFiles, gModConfigFiles, "a restart");
    LogChangedFiles(streamPaks, gModStreamPaks, "the next track");

    // the banks are built once the audio starts; before that it takes the waves as they are
    if (gpBankLookup)
        AEAudioHardware.ReloadModBanks([](int16 BankSlotID) { AESoundManager.CancelSoundsInBankSlot(BankSlotID, true); });
}

const char* CModAudio::GetConfigPath(const char* pGamePath)
{
    if (gModConfigFiles.empty())
        return pGamePath;
    auto it = gModConfigFiles.find(GetLowerFilename(pGamePath));
    return it != gModConfigFiles.end() ? it->second.path.c_str() : pGamePath;
}

const char* CModAudio::GetStreamPackPath(const char* pBaseFilename)
{
    std::lock_guard<std::mutex> lock(gStreamPakMutex);
    if (gStreamPakPaths.empty())
        return NULL;
    auto it = gStreamPakPaths.find(ToLower(pBaseFilename));
    return it != gStreamPakPaths.end() ? it->second : NULL;
}

void CModAudio::SetSfxPaks(const tSfxPackFile* pPaks, int16 NumPaks)
{
    gSfxPakNames.clear();
    gSfxPakPaths.clear();
    for (int i = 0; i < NumPaks; i++)
    {
        std::string name = ToLower(std::string(pPaks[i].BaseFilename, strnlen(pPaks[i].BaseFilename, sizeof(pPaks[i].BaseFilename))));
        auto it = gModSfxPaks.find(name);
        gSfxPakPaths.push_back(it != gModSfxPaks.end() ? it->second.path : "AUDIO\\SFX\\" + std::string(pPaks[i].BaseFilename, name.size()));
        gSfxPakNames.push_back(std::move(name));
    }
}

void CModAudio::BuildBanks(tBankLookup* pLookup, int16 NumBanks, int16 NumBankSlots)
{
    gpBankLookup = pLookup;
    gNumBanks = NumBanks;
    gBankSlotMemory.assign(NumBankSlots > 0 ? NumBankSlots : 0, tBankSlotMemory{NULL, 0});
    gStockBankLookup.assign(pLookup, pLookup + std::max<int16>(NumBanks, 0));

    gBankStamps.clear();
    for (const auto& bank : GetBankWaves(pLookup, NumBanks))
    {
        BuildModBank(bank.first, pLookup[bank.first], bank.second);
        gBankStamps[bank.first] = GetBankStamp(bank.second);
    }

    gbBankReaderQuit = false;
    gbBankReadQueued = false;
    gbBankReading = false;
    gBankReader = std::thread(BankReaderThread);
}

void CModAudio::RebuildBanks(tBankLookup* pLookup, int16 NumBanks, std::vector<bool>& changed)
{
    changed.assign(std::max<int16>(NumBanks, 0), false);
    if (pLookup != gpBankLookup || NumBanks != gNumBanks)
        return;

    std::map<int32, std::string> stamps;
    std::map<int32, std::map<uint32, const tModWave*>> bankWaves = GetBankWaves(gStockBankLookup.data(), NumBanks);
    for (const auto& bank : bankWaves)
        stamps[bank.first] = GetBankStamp(bank.second);

    for (int32 i = 0; i < NumBanks; i++)
    {
        auto before = gBankStamps.find(i);
        auto after = stamps.find(i);
        bool bBefore = before != gBankStamps.end(), bAfter = after != stamps.end();
        if (bBefore == bAfter && (!bBefore || before->second == after->second))
            continue;

        // the bank as BankLkup.dat has it, with the waves it has now
        changed[i] = true;
        pLookup[i] = gStockBankLookup[i];
        gModBanks.erase(i);
        if (bAfter)
            BuildModBank(i, pLookup[i], bankWaves[i]);
        CModLoader::Log("audio: bank %d's waves changed, it's loaded again", i);
    }
    gBankStamps.swap(stamps);
}

void CModAudio::ShutdownBanks()
{
    if (gBankReader.joinable())
    {
        {
            std::lock_guard<std::mutex> lock(gBankReaderMutex);
            gbBankReaderQuit = true;
        }
        gBankReaderCondition.notify_one();
        gBankReader.join();
    }

    for (FILE* file : gSfxPakFiles)
    {
        if (file)
            fclose(file);
    }
    gSfxPakFiles.clear();

    for (tBankSlotMemory& memory : gBankSlotMemory)
        delete[] memory.pMemory;
    gBankSlotMemory.clear();
    for (char* pMemory : gOldBankSlotMemory)
        delete[] pMemory;
    gOldBankSlotMemory.clear();

    gModBanks.clear();
    gBankStamps.clear();
    gStockBankLookup.clear();
    gpBankLookup = NULL;
    gNumBanks = 0;
}

void CModAudio::ReadBank(int16 BankID, uint32 Offset, void* pDest, uint32 NumBytes)
{
    {
        std::lock_guard<std::mutex> lock(gBankReaderMutex);
        gBankReadBank = BankID;
        gBankReadOffset = Offset;
        gpBankReadDest = (char*)pDest;
        gBankReadSize = NumBytes;
        gbBankReadQueued = true;
        gbBankReading = true;
    }
    gBankReaderCondition.notify_one();
}

int CModAudio::GetBankReadStatus()
{
    return gbBankReading ? CDSTREAM_STATUS_READING : 0;
}

char* CModAudio::GetBankSlotMemory(int16 BankSlotID, uint32 NumBytes, char* pSlot, uint32 SlotBytes)
{
    if (BankSlotID < 0 || (size_t)BankSlotID >= gBankSlotMemory.size())
        return pSlot;

    tBankSlotMemory& memory = gBankSlotMemory[BankSlotID];
    if (!memory.pMemory)
    {
        if (NumBytes <= SlotBytes)
            return pSlot;
    }
    else if (NumBytes <= memory.size)
        return memory.pMemory;

    // mod loader: a bank or sound larger than BankSlot.dat's slot gets a larger block, as Mod Loader allocated
    // them; half as much again, so a slot grows a few times at most
    uint32 size = std::max(NumBytes, std::max(SlotBytes, memory.size) / 2 * 3);
    if (memory.pMemory)
        gOldBankSlotMemory.push_back(memory.pMemory);
    memory.pMemory = new char[size];
    memory.size = size;
    return memory.pMemory;
}
