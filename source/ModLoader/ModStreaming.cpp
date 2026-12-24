#include "ModStreaming.h"

#include "../Animation/AnimBlendClumpData.h"
#include "../Animation/AnimManager.h"
#include "../Animation/RpAnimBlend.h"
#include "../Collision/ColStore.h"
#include "../Core/CdStream.h"
#include "../Core/Directory.h"
#include "../Core/FileMgr.h"
#include "../Core/MemoryMgr.h"
#include "../Core/Platform/platform.h"
#include "../Core/_stl_extensions.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Peds/Clothes/ClothesBuilder.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/Tasks/Task.h"
#include "../Renderer/RwStuff/TxdStore.h"
#include "../Vehicles/Vehicle.h"
#include "../World/Buildings/Building.h"
#include "../World/Buildings/IplStore.h"
#include "../World/Objects/Object.h"
#include "../World/Pools.h"
#include "../World/Streaming/Streaming.h"
#include "ModFiles.h"
#include "ModLoader.h"

#include <SDL3/SDL.h>
#include <unordered_map>
#include <unordered_set>

#include <algorithm>
#include <map>
#include <set>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

// the image's name in the streaming's and cd stream's lists
#define MOD_IMAGE_NAME "MODLOADER"
// the longest name an image's directory holds, and the game's limit on the part before the extension
#define MOD_ENTRY_NAME_LENGTH 23
#define MOD_ENTRY_BASE_LENGTH 20

// a file's place in the image: its sectors follow the file before's, the last one padded with zeros
struct CModImageFile
{
    std::string absPath;
    uint64 offset; // in absPath, an archive entry's start
    uint32 sector;
    uint32 sectors;
    uint32 bytes;
};

// what an entry the mods replace had before, to give it back when the mod goes
struct CModStockEntry
{
    uint8 image;
    uint32 posn;
    uint32 size;
};

// append only: a file keeps its sectors for good, so entries made before a rescan still read the right file
static std::vector<CModImageFile> s_imageFiles;
static std::unordered_map<std::string, int32> s_imageFileByPath;
static uint32 s_imageSectors;
// the cd stream's thread reads while a rescan may add files
static SDL_Mutex* s_pImageMutex;
static SDL_IOStream* s_pImageStream;
static uint64 s_imagePosn;
static SDL_IOStream* s_pReadFile;
static int32 s_readFileIndex = -1;
// the packed archives, kept open: opening one reads its table of files
static std::unordered_map<std::string, SDL_IOStream*> s_packedFiles;
// the image's slot in CStreaming::ms_files, -1 without one
static int32 s_imageIndex = -1;

static std::unordered_map<int32, CModStockEntry> s_stock;
static std::unordered_set<int32> s_modEntries;
// the stock images' entry that leads into each one (the reverse of m_nextModelOnCd)
static std::vector<int16> s_prevOnCd;
static std::vector<CDirectory::DirectoryInfo> s_clothes;
// the streamed files taken as level files, by name
static std::unordered_map<std::string, const char*> s_levelFiles;
static bool s_bLoaded;
// the mods' file each entry reads (its path, size and last write), to tell which a refresh changed
static std::unordered_map<int32, std::string> s_entryStamps;

static uint32 SectorsFor(uint32 bytes)
{
    return (bytes + CDSTREAM_SECTOR_SIZE - 1) / CDSTREAM_SECTOR_SIZE;
}

static uint32 GetFileSize(const std::string& absPath)
{
    FILE* file = GameFOpen(absPath.c_str(), "rb");
    if (!file)
        return 0;
    long size = 0;
    if (fseek(file, 0, SEEK_END) == 0)
        size = ftell(file);
    fclose(file);
    return size > 0 ? (uint32)size : 0;
}

static std::string GetFileStamp(const CModFile& file)
{
    return file.absPath + "|" + std::to_string(file.offset) + "|" + std::to_string(file.size) + "|" + std::to_string(file.writeTime);
}

//------------------------------------
// the image, an sdl stream over the files

static void CloseReadFile()
{
    if (s_pReadFile)
        SDL_CloseIO(s_pReadFile);
    s_pReadFile = NULL;
    s_readFileIndex = -1;
}

static void CloseReadFiles()
{
    CloseReadFile();
    for (const auto& file : s_packedFiles)
        SDL_CloseIO(file.second);
    s_packedFiles.clear();
}

// NULL if it can't be opened
static SDL_IOStream* GetReadFile(int32 index)
{
    const std::string& absPath = s_imageFiles[index].absPath;
    if (CModFiles::IsPacked(absPath))
    {
        auto it = s_packedFiles.find(absPath);
        if (it != s_packedFiles.end())
            return it->second;
        SDL_IOStream* pStream = CModFiles::OpenStream(absPath);
        if (pStream)
            s_packedFiles[absPath] = pStream;
        return pStream;
    }

    // an archive's entries share its handle
    if (s_readFileIndex == -1 || s_imageFiles[s_readFileIndex].absPath != absPath)
    {
        CloseReadFile();
        s_pReadFile = CModFiles::OpenStream(absPath);
        s_readFileIndex = s_pReadFile ? index : -1;
    }
    return s_pReadFile;
}

static Sint64 SDLCALL ImageSize(void* userdata)
{
    return (Sint64)s_imageSectors * CDSTREAM_SECTOR_SIZE;
}

static Sint64 SDLCALL ImageSeek(void* userdata, Sint64 offset, SDL_IOWhence whence)
{
    Sint64 base = whence == SDL_IO_SEEK_CUR ? (Sint64)s_imagePosn : whence == SDL_IO_SEEK_END ? ImageSize(userdata) : 0;
    if (base + offset < 0)
    {
        SDL_SetError("seek before the start of the mods' image");
        return -1;
    }
    s_imagePosn = (uint64)(base + offset);
    return (Sint64)s_imagePosn;
}

static bool CompareFileSector(uint32 sector, const CModImageFile& file)
{
    return sector < file.sector;
}

static size_t SDLCALL ImageRead(void* userdata, void* ptr, size_t size, SDL_IOStatus* status)
{
    uint8* pOut = (uint8*)ptr;
    size_t done = 0;

    SDL_LockMutex(s_pImageMutex);
    while (done < size)
    {
        uint32 sector = (uint32)(s_imagePosn / CDSTREAM_SECTOR_SIZE);
        auto it = std::upper_bound(s_imageFiles.begin(), s_imageFiles.end(), sector, CompareFileSector);
        if (it == s_imageFiles.begin() || sector >= (it - 1)->sector + (it - 1)->sectors)
        {
            *status = SDL_IO_STATUS_EOF;
            break;
        }
        --it;

        uint64 start = (uint64)it->sector * CDSTREAM_SECTOR_SIZE;
        uint64 end = (uint64)(it->sector + it->sectors) * CDSTREAM_SECTOR_SIZE;
        uint64 offset = s_imagePosn - start;
        size_t chunk = (size_t)std::min<uint64>(size - done, end - s_imagePosn);
        size_t fromFile = offset < it->bytes ? (size_t)std::min<uint64>(chunk, it->bytes - offset) : 0;

        if (fromFile != 0)
        {
            SDL_IOStream* pFile = GetReadFile((int32)(it - s_imageFiles.begin()));
            // a file gone or cut short since the scan fails the read, the streaming retries it
            if (!pFile || SDL_SeekIO(pFile, (Sint64)(it->offset + offset), SDL_IO_SEEK_SET) < 0 || SDL_ReadIO(pFile, pOut + done, fromFile) != fromFile)
            {
                CModLoader::Log("Warning: Failed to read \"%s\" for the streaming", it->absPath.c_str());
                CloseReadFiles();
                *status = SDL_IO_STATUS_ERROR;
                break;
            }
        }
        memset(pOut + done + fromFile, 0, chunk - fromFile);

        done += chunk;
        s_imagePosn += chunk;
    }
    SDL_UnlockMutex(s_pImageMutex);
    return done;
}

static size_t SDLCALL ImageWrite(void* userdata, const void* ptr, size_t size, SDL_IOStatus* status)
{
    *status = SDL_IO_STATUS_READONLY;
    return 0;
}

// the cd stream closes its images when the game shuts down
static bool SDLCALL ImageClose(void* userdata)
{
    SDL_LockMutex(s_pImageMutex);
    CloseReadFiles();
    s_pImageStream = NULL;
    SDL_UnlockMutex(s_pImageMutex);
    return true;
}

// the file's index in the image, added at its end if it isn't there with this size. -1 if the image is full
static int32 AddImageFile(const std::string& absPath, uint64 offset, uint32 bytes)
{
    std::string key = absPath + "|" + std::to_string(offset);
    auto it = s_imageFileByPath.find(key);
    if (it != s_imageFileByPath.end() && s_imageFiles[it->second].bytes == bytes)
        return it->second;

    uint32 sectors = SectorsFor(bytes);
    if ((uint64)s_imageSectors + sectors > CDSTREAM_SECTOR_MASK)
    {
        CModLoader::Log("Warning: The mods' image is full (%u sectors), \"%s\" is left out", CDSTREAM_SECTOR_MASK, absPath.c_str());
        return -1;
    }

    CModImageFile file;
    file.absPath = absPath;
    file.offset = offset;
    file.sector = s_imageSectors;
    file.sectors = sectors;
    file.bytes = bytes;

    SDL_LockMutex(s_pImageMutex);
    s_imageFiles.push_back(file);
    s_imageSectors += sectors;
    SDL_UnlockMutex(s_pImageMutex);

    int32 index = (int32)s_imageFiles.size() - 1;
    s_imageFileByPath[key] = index;
    return index;
}

bool CModStreaming::OpenImage()
{
    if (!s_pImageMutex)
        s_pImageMutex = SDL_CreateMutex();

    int32 slot;
    for (slot = 0; slot < STREAMING_MAX_IMAGES; slot++)
    {
        if (CStreaming::ms_files[slot].m_name[0] == '\0')
            break;
    }
    if (slot == STREAMING_MAX_IMAGES)
    {
        CModLoader::Log("Warning: No streaming image slot left for the mods' files");
        return false;
    }

    SDL_IOStreamInterface iface;
    SDL_INIT_INTERFACE(&iface);
    iface.size = ImageSize;
    iface.seek = ImageSeek;
    iface.read = ImageRead;
    iface.write = ImageWrite;
    iface.close = ImageClose;
    s_pImageStream = SDL_OpenIO(&iface, NULL);
    if (!s_pImageStream)
        return false;

    int32 lsn = CdStream::OpenStream(s_pImageStream);
    if (lsn < 0)
    {
        CModLoader::Log("Warning: No cd stream slot left for the mods' files");
        SDL_CloseIO(s_pImageStream);
        return false;
    }

    StrCopy(CStreaming::ms_files[slot].m_name, MOD_IMAGE_NAME);
    CStreaming::ms_files[slot].m_lsn = lsn;
    CStreaming::ms_files[slot].m_bRegister = false;
    s_imageIndex = slot;
    return true;
}

//------------------------------------
// the entries

// player.img's item names, to tell clothes from new models
static std::unordered_set<std::string> s_playerItems;

static void ReadPlayerItems()
{
    s_playerItems.clear();
    std::vector<CDirectory::DirectoryInfo> entries;
    CDirectory::ReadEntries("MODELS\\PLAYER.IMG", entries);
    for (CDirectory::DirectoryInfo& info : entries)
    {
        info.name[MOD_ENTRY_NAME_LENGTH] = '\0';
        s_playerItems.insert(ToLower(info.name));
    }
}

// coach.dff is a vehicle and a clothes item both: the clothes one holds more than one clump
static bool HasManyClumps(const CModFile& file)
{
    SDL_IOStream* pStream = CModFiles::OpenStream(file.absPath);
    if (!pStream)
        return false;
    struct
    {
        uint32 type, size, version;
    } chunk;
    int32 clumps = 0;
    uint64 posn = 0;
    while (posn + sizeof(chunk) <= file.size && SDL_SeekIO(pStream, (Sint64)(file.offset + posn), SDL_IO_SEEK_SET) >= 0 &&
           SDL_ReadIO(pStream, &chunk, sizeof(chunk)) == sizeof(chunk) && chunk.type == 0x10)
    {
        posn += sizeof(chunk) + chunk.size;
        clumps++;
    }
    SDL_CloseIO(pStream);
    return clumps > 1;
}

void CModStreaming::SetModEntry(int32 index, uint32 sector, uint32 sectors, bool bInit)
{
    CStreamingInfo& info = CStreaming::ms_aInfoForModel[index];

    if (s_stock.find(index) == s_stock.end())
    {
        CModStockEntry stock;
        stock.image = info.m_image;
        stock.posn = info.m_cdPosn;
        stock.size = info.m_cdSize;
        s_stock[index] = stock;
    }

    // the stock entry before it read straight on into it
    int16 prev = s_prevOnCd[index];
    if (prev != -1 && CStreaming::ms_aInfoForModel[prev].GetNextModelOnCd() == index)
        CStreaming::ms_aInfoForModel[prev].SetNextModelOnCd(-1);

    info.SetCdImage(s_imageIndex);
    info.SetCdPosnAndSize(sector, sectors);
    info.SetNextModelOnCd(-1);
    if (bInit)
        info.ClearFlags();
    s_modEntries.insert(index);
}

// the entry in player.img's or the extra objects' directory: the image in the position's top byte
static CDirectory::DirectoryInfo MakeDirEntry(const char* name, uint32 sector, uint32 sectors)
{
    CDirectory::DirectoryInfo entry;
    memset(&entry, 0, sizeof(entry));
    entry.posn = sector | ((uint32)s_imageIndex << CDSTREAM_IMAGE_SHIFT);
    entry.size = (uint16)sectors;
    entry.realSize = 0;
    strncpy(entry.name, name, MOD_ENTRY_NAME_LENGTH);
    return entry;
}

// the resource index for a streamed file, -1 if it has none (a new slot outside init, an unknown nodes name)
static int32 FindResourceIndex(const char* base, const char* ext, bool bInit)
{
    int32 index = -1;
    if (strcmp(ext, "txd") == 0)
    {
        index = CTxdStore::FindTxdSlot(base);
        if (index == -1 && bInit)
        {
            index = CTxdStore::AddTxdSlot(base);
            AddVehicleRemapTxd(base, index);
        }
        return index == -1 ? -1 : index + RESOURCE_ID_TXD;
    }
    if (strcmp(ext, "col") == 0)
    {
        index = CColStore::FindColSlot(base);
        if (index == -1 && bInit)
            index = CColStore::AddColSlot(base);
        return index == -1 ? -1 : index + RESOURCE_ID_COL;
    }
    if (strcmp(ext, "ipl") == 0)
    {
        index = CIplStore::FindIplSlot(base);
        if (index == -1 && bInit)
            index = CIplStore::AddIplSlot(base);
        return index == -1 ? -1 : index + RESOURCE_ID_IPL;
    }
    if (strcmp(ext, "dat") == 0)
    {
        if (sscanf(base, "nodes%d", &index) != 1 || index < 0 || index >= RESOURCE_ID_IFP - RESOURCE_ID_DAT)
            return -1;
        return index + RESOURCE_ID_DAT;
    }
    if (strcmp(ext, "ifp") == 0)
    {
        index = bInit ? CAnimManager::RegisterAnimBlock(base) : CAnimManager::GetAnimationBlockIndex(base);
        return index == -1 ? -1 : index + RESOURCE_ID_IFP;
    }
    return -1;
}

// the files' entries; prevModel chains files that follow each other in the image, as an image's directory does
void CModStreaming::AddEntries(bool bInit)
{
    const std::vector<const CModFile*>& files = CModFiles::GetStreamFiles();

    // the last mod's file of a name wins
    std::unordered_map<std::string, size_t> lastOfName;
    for (size_t i = 0; i < files.size(); i++)
        lastOfName[files[i]->GetName()] = i;

    bool bPlayerItemsRead = false;
    int32 prevModel = -1;
    uint32 largest = 0;
    s_clothes.clear();
    s_entryStamps.clear();

    for (size_t i = 0; i < files.size(); i++)
    {
        const CModFile& file = *files[i];
        const char* name = file.GetName();
        if (lastOfName[name] != i || s_levelFiles.count(name))
            continue;

        const char* dot = strrchr(name, '.');
        size_t nameLength = strlen(name);
        if (!dot || nameLength > MOD_ENTRY_NAME_LENGTH || dot - name > MOD_ENTRY_BASE_LENGTH)
        {
            CModLoader::Log("Warning: \"%s\" has too long a name for the streaming", file.absPath.c_str());
            continue;
        }
        std::string base(name, dot - name);
        const char* ext = dot + 1;

        uint32 bytes = file.bInArchive ? (uint32)file.size : GetFileSize(file.absPath);
        int32 imageFile = bytes != 0 ? AddImageFile(file.absPath, file.offset, bytes) : -1;
        if (imageFile == -1)
        {
            prevModel = -1;
            continue;
        }
        uint32 sector = s_imageFiles[imageFile].sector;
        uint32 sectors = s_imageFiles[imageFile].sectors;

        bool bDff = strcmp(ext, "dff") == 0;
        bool bTxd = strcmp(ext, "txd") == 0;
        int32 index = -1;
        bool bClothes = file.type == MODFILE_CLOTHES;
        if (!bClothes && bDff)
        {
            CModelInfo::GetModelInfo(base.c_str(), &index);
            if (index != -1 && base == "coach")
                bClothes = HasManyClumps(file);
        }
        else if (!bClothes && bTxd)
            index = CTxdStore::FindTxdSlot(base.c_str());

        // not a model or a dictionary the game has but one of player.img's: a clothes item
        if (!bClothes && (bDff || bTxd) && index == -1)
        {
            if (!bPlayerItemsRead)
            {
                ReadPlayerItems();
                bPlayerItemsRead = true;
            }
            bClothes = s_playerItems.count(name) != 0;
        }

        if (bClothes || (bDff && index == -1))
        {
            if (sectors > 0xffff)
            {
                CModLoader::Log("Warning: \"%s\" is too big for a directory entry", file.absPath.c_str());
                prevModel = -1;
                continue;
            }
            if (bClothes)
                s_clothes.push_back(MakeDirEntry(name, sector, sectors));
            else
            {
                // a model with no model info, a special one (CStreaming::RequestSpecialModel's): the extra objects'
                CDirectory::DirectoryInfo entry = MakeDirEntry(base.c_str(), sector, sectors);
                CDirectory::DirectoryInfo* pExisting = CStreaming::ms_pExtraObjectsDir->FindItem(base.c_str());
                if (pExisting)
                    *pExisting = entry;
                else
                    CStreaming::ms_pExtraObjectsDir->AddItem(entry);
            }
            largest = std::max(largest, sectors);
            prevModel = -1;
            continue;
        }

        if (!bDff)
            index = FindResourceIndex(base.c_str(), ext, bInit);
        if (index == -1)
        {
            CModLoader::Log("Warning: \"%s\" adds a resource, it takes a restart", file.absPath.c_str());
            prevModel = -1;
            continue;
        }

        SetModEntry(index, sector, sectors, bInit);
        s_entryStamps[index] = GetFileStamp(file);
        largest = std::max(largest, sectors);

        // straight on from the file before, one read takes both
        uint32 prevPosn, prevSize;
        if (bInit && prevModel != -1 && CStreaming::ms_aInfoForModel[prevModel].GetCdPosnAndSize(prevPosn, prevSize) &&
            CStreaming::ms_aInfoForModel[prevModel].m_image == s_imageIndex && CStreaming::ms_aInfoForModel[prevModel].m_cdPosn + prevSize == sector)
            CStreaming::ms_aInfoForModel[prevModel].SetNextModelOnCd(index);
        prevModel = index;
    }

    for (const CDirectory::DirectoryInfo& entry : s_clothes)
        largest = std::max(largest, (uint32)entry.size);

    if (bInit)
    {
        // CStreaming::Init2 sizes the channels' buffers from it after this
        if ((int32)largest > CStreaming::ms_streamingBufferSize)
            CStreaming::ms_streamingBufferSize = largest;
    }
    else if ((int32)largest > CStreaming::ms_streamingBufferSize * 2)
    {
        // a file larger than both channels' buffers together, the big file read's: they grow (the channels are idle)
        uint32 total = (largest + 1) & ~1u;
        CMemoryMgr::FreeAlign(CStreaming::ms_pStreamingBuffer[0]);
        CStreaming::ms_pStreamingBuffer[0] = (char*)CMemoryMgr::MallocAlign((size_t)total * CDSTREAM_SECTOR_SIZE, CDSTREAM_SECTOR_SIZE, 0);
        CStreaming::ms_streamingBufferSize = total / 2;
        CStreaming::ms_pStreamingBuffer[1] = CStreaming::ms_pStreamingBuffer[0] + CStreaming::ms_streamingBufferSize * CDSTREAM_SECTOR_SIZE;
    }
}

// the txdp sections' links as the streaming starts: a parent without a file leaves its children's models waiting
static void LogTxdParents()
{
    int32 numChildren = 0, numModParents = 0;
    std::set<int32> parents, missing;
    for (int32 slot = 0; slot < TXDSTORE_SIZE; slot++)
    {
        if (!CTxdStore::IsValidSlot(slot) || CTxdStore::GetParentTxdSlot(slot) == -1)
            continue;
        int32 parent = CTxdStore::GetParentTxdSlot(slot);
        numChildren++;
        if (!parents.insert(parent).second)
            continue;
        uint32 posn, size;
        if (!CTxdStore::IsValidSlot(parent) || !CStreaming::ms_aInfoForModel[parent + RESOURCE_ID_TXD].GetCdPosnAndSize(posn, size))
            missing.insert(parent);
        else if (s_modEntries.count(parent + RESOURCE_ID_TXD))
            numModParents++;
    }
    CModLoader::Log("Texture dictionary parents: %d dictionaries have one of %d parents, %d of them the mods'", numChildren, (int32)parents.size(), numModParents);
    if (!missing.empty())
        CModLoader::Log("Warning: %d parent texture dictionaries have no file, their children's models won't load", (int32)missing.size());
}

void CModStreaming::LoadCdDirectory()
{
    s_bLoaded = true;
    s_stock.clear();
    s_modEntries.clear();
    s_clothes.clear();

    if (!CModFiles::IsActive() || CModFiles::GetStreamFiles().empty() || !OpenImage())
    {
        s_imageIndex = -1;
        return;
    }

    s_prevOnCd.assign(NUM_RESOURCE_IDS, -1);
    for (int32 i = 0; i < NUM_RESOURCE_IDS; i++)
    {
        int16 next = CStreaming::ms_aInfoForModel[i].GetNextModelOnCd();
        if (next >= 0 && next < NUM_RESOURCE_IDS)
            s_prevOnCd[next] = (int16)i;
    }

    AddEntries(true);
    LogTxdParents();
}

//------------------------------------
// the refresh, std.stream's Refresher

static bool IsTxd(int32 index)
{
    return index >= RESOURCE_ID_TXD && index < RESOURCE_ID_COL;
}

// a dictionary's slot may be gone from the pool while its streaming info still says loaded
static bool IsLoaded(int32 index)
{
    if (IsTxd(index) && !CTxdStore::IsValidSlot(index - RESOURCE_ID_TXD))
        return false;
    return CStreaming::ms_aInfoForModel[index].GetStatus() == STRINFO_LOADED;
}

// a dictionary's distance from the top of its parents
static int32 GetTxdDepth(int32 slot)
{
    int32 depth = 0;
    for (int32 parent = CTxdStore::GetParentTxdSlot(slot); parent != -1 && depth < TXDSTORE_SIZE; parent = CTxdStore::GetParentTxdSlot(parent))
    {
        depth++;
        if (!CTxdStore::IsValidSlot(parent))
            break;
    }
    return depth;
}

// a dictionary's models and child dictionaries go with it: they have its textures, the children a pointer to it
static void AddTxdUsers(std::set<int32>& refresh)
{
    std::unordered_map<int32, std::vector<int32>> users;
    for (int32 i = 1; i < RESOURCE_ID_TXD; i++)
    {
        CBaseModelInfo* pModelInfo = CModelInfo::GetModelInfo(i);
        if (pModelInfo && IsLoaded(i))
            users[pModelInfo->GetTexDictionary()].push_back(i);
    }
    for (int32 slot = 0; slot < TXDSTORE_SIZE; slot++)
    {
        if (!IsLoaded(slot + RESOURCE_ID_TXD))
            continue;
        int32 parent = CTxdStore::GetParentTxdSlot(slot);
        if (parent != -1)
            users[parent].push_back(slot + RESOURCE_ID_TXD);
    }

    std::vector<int32> pending;
    for (int32 index : refresh)
    {
        if (IsTxd(index))
            pending.push_back(index);
    }
    while (!pending.empty())
    {
        int32 txd = pending.back();
        pending.pop_back();
        auto it = users.find(txd - RESOURCE_ID_TXD);
        if (it == users.end())
            continue;
        for (int32 user : it->second)
        {
            if (refresh.insert(user).second && IsTxd(user))
                pending.push_back(user);
        }
    }
}

struct CRefreshPed
{
    CPed* pPed;
    int32 weaponModel;
    CAnimBlendAssociation* pAnims;
    int32 numBones;
    bool bVisible;
};

struct CRefreshVehicle
{
    CVehicle* pVehicle;
    CVehicle::CModRefresh saved;
};

static void ReloadResources(const std::set<int32>& changed)
{
    // what of it is loaded: the player's clothes model (0) is the clothes builder's, and binary ipls, nodes and
    // animations are taken as they're next streamed in, as std.stream leaves them
    std::set<int32> refresh;
    int32 numLater = 0;
    for (int32 index : changed)
    {
        if (index == 0 || !IsLoaded(index))
            continue;
        if (index >= RESOURCE_ID_IPL)
            numLater++;
        else
            refresh.insert(index);
    }
    if (numLater != 0)
        CModLoader::Log("%d loaded ipl, nodes or animation files changed, they're taken as they're loaded again", numLater);
    if (refresh.empty())
        return;
    AddTxdUsers(refresh);

    auto IsRefreshed = [&refresh](int32 index) { return index >= 0 && refresh.count(index) != 0; };
    auto IsTxdRefreshed = [&refresh](int32 slot) { return slot >= 0 && refresh.count(slot + RESOURCE_ID_TXD) != 0; };

    // the entities made from them
    std::vector<CRefreshPed> peds;
    std::vector<CRefreshVehicle> vehicles;
    std::vector<CObject*> objects;
    std::vector<CObject*> remappedObjects;
    std::set<int32> needed;

    for (int32 i = 0; i < CPools::ms_pVehiclePool->GetSize(); i++)
    {
        CVehicle* pVehicle = CPools::ms_pVehiclePool->GetSlot(i);
        if (!pVehicle || !pVehicle->GetRwObject())
            continue;
        bool bRefresh = IsRefreshed(pVehicle->GetModelIndex()) || IsTxdRefreshed(pVehicle->m_remapTxdIndex);
        for (int32 u = 0; u < NUM_VEHICLE_UPGRADES && !bRefresh; u++)
            bRefresh = IsRefreshed(pVehicle->m_upgrades[u]);
        if (!bRefresh)
            continue;
        vehicles.push_back({pVehicle, {}});
        needed.insert(pVehicle->GetModelIndex());
        for (int32 u = 0; u < NUM_VEHICLE_UPGRADES; u++)
        {
            if (pVehicle->m_upgrades[u] != -1)
                needed.insert(pVehicle->m_upgrades[u]);
        }
    }
    for (int32 i = 0; i < CPools::ms_pPedPool->GetSize(); i++)
    {
        CPed* pPed = CPools::ms_pPedPool->GetSlot(i);
        if (!pPed || !pPed->GetRwObject() || pPed->GetModelIndex() == 0)
            continue;
        bool bModel = IsRefreshed(pPed->GetModelIndex());
        if (!bModel && !IsRefreshed(pPed->WeaponModelInHand))
            continue;
        peds.push_back({pPed, pPed->WeaponModelInHand, NULL, bModel ? 0 : -1, false});
        if (bModel)
            needed.insert(pPed->GetModelIndex());
        if (pPed->WeaponModelInHand != -1)
            needed.insert(pPed->WeaponModelInHand);
    }
    for (int32 i = 0; i < CPools::ms_pObjectPool->GetSize(); i++)
    {
        CObject* pObject = CPools::ms_pObjectPool->GetSlot(i);
        if (!pObject)
            continue;
        if (IsTxdRefreshed(pObject->m_remapTxdIndex))
            remappedObjects.push_back(pObject);
        if (pObject->GetRwObject() && IsRefreshed(pObject->GetModelIndex()))
        {
            objects.push_back(pObject);
            needed.insert(pObject->GetModelIndex());
        }
    }

    // kept from the streaming's clean up until the entities have them again (the entities' references go meanwhile)
    std::map<int32, uint8> pinned;
    auto Pin = [&pinned](int32 index) {
        if (pinned.count(index))
            return;
        uint8 flags = CStreaming::ms_aInfoForModel[index].GetFlags();
        pinned[index] = flags;
        CStreaming::RequestModel(index, (flags & ~STRFLAG_PRIORITY_LOAD) | STRFLAG_DONTDELETE);
    };
    for (int32 index : needed)
    {
        if (IsLoaded(index) && !refresh.count(index))
            Pin(index);
    }

    // the entities let go of them
    for (CRefreshVehicle& vehicle : vehicles)
        vehicle.pVehicle->DeleteRwObjectForRefresh(vehicle.saved);
    for (CRefreshPed& ped : peds)
    {
        CPed* pPed = ped.pPed;
        // the molotov's flame follows the hand's matrix: the weapon goes and comes back (its new model with it)
        pPed->RemoveWeaponModel(-1);
        if (ped.numBones == -1)
            continue;

        // its animations stay with it, as std.stream keeps them: the tasks hold them
        rw::Clump* pClump = (rw::Clump*)pPed->GetRwObject();
        ped.numBones = RPANIMBLENDCLUMPDATAPTR(pClump)->GetNumberOfBones();
        if (RpAnimBlendClumpGetFirstAssociation(pClump))
            ped.pAnims = RpAnimBlendClumpExtractAssociations(pClump);
        // the ik chains point into the clump's bones
        if (CTask* pTask = pPed->GetPedIntelligence()->GetTaskManager().GetTaskSecondary(TASK_SECONDARY_IK))
            pTask->MakeAbortable(pPed, CTask::ABORT_PRIORITY_IMMEDIATE, NULL);
        ped.bVisible = pPed->m_nFlags.bIsVisible;
        pPed->DeleteRwObject();
    }
    for (CObject* pObject : objects)
        pObject->DeleteRwObject();
    // buildings make theirs again as they're drawn
    for (int32 i = 0; i < CPools::ms_pBuildingPool->GetSize(); i++)
    {
        CBuilding* pBuilding = CPools::ms_pBuildingPool->GetSlot(i);
        if (pBuilding && pBuilding->GetRwObject() && IsRefreshed(pBuilding->GetModelIndex()))
            pBuilding->DeleteRwObject();
    }

    // out of the streaming: the models first, then the collisions, then the dictionaries, children before parents
    std::vector<int32> order(refresh.begin(), refresh.end());
    std::stable_sort(order.begin(), order.end(), [](int32 a, int32 b) {
        if (IsTxd(a) != IsTxd(b))
            return !IsTxd(a);
        if (IsTxd(a))
            return GetTxdDepth(a - RESOURCE_ID_TXD) > GetTxdDepth(b - RESOURCE_ID_TXD);
        return a < b;
    });
    std::map<int32, uint8> flags;
    for (int32 index : order)
    {
        flags[index] = CStreaming::ms_aInfoForModel[index].GetFlags();
        CStreaming::RemoveModel(index);
    }

    // and in again from the new files
    for (int32 index : order)
    {
        pinned[index] = flags[index];
        CStreaming::RequestModel(index, (flags[index] & ~STRFLAG_PRIORITY_LOAD) | STRFLAG_DONTDELETE);
    }
    CStreaming::LoadAllRequestedModels(false);

    int32 numFailed = 0;
    for (int32 index : order)
    {
        if (!IsLoaded(index))
            numFailed++;
    }
    if (numFailed != 0)
        CModLoader::Log("Warning: %d resources failed to load again", numFailed);

    // the entities, made again
    for (CRefreshVehicle& vehicle : vehicles)
    {
        if (IsLoaded(vehicle.pVehicle->GetModelIndex()))
            vehicle.pVehicle->CreateRwObjectAfterRefresh(vehicle.saved);
    }
    for (CRefreshPed& ped : peds)
    {
        CPed* pPed = ped.pPed;
        if (ped.numBones != -1 && IsLoaded(pPed->GetModelIndex()))
        {
            int32 model = pPed->GetModelIndex();
            pPed->m_nModelIndex = -1;
            pPed->SetModelIndex(model);
            pPed->m_nFlags.bIsVisible = ped.bVisible;

            rw::Clump* pClump = (rw::Clump*)pPed->GetRwObject();
            if (ped.pAnims)
            {
                // the animations' nodes are per bone: a skeleton of another size starts from idle
                RpAnimBlendClumpGiveAssociations(pClump, ped.pAnims);
                if (RPANIMBLENDCLUMPDATAPTR(pClump)->GetNumberOfBones() != ped.numBones)
                {
                    RpAnimBlendClumpRemoveAllAssociations(pClump);
                    CAnimManager::AddAnimation(pClump, pPed->m_motionAnimGroup, ANIM_STD_IDLE);
                }
            }
        }
        if (pPed->GetRwObject() && ped.weaponModel != -1 && IsLoaded(ped.weaponModel))
            pPed->AddWeaponModel(ped.weaponModel);
    }
    for (CObject* pObject : objects)
    {
        if (IsLoaded(pObject->GetModelIndex()))
            pObject->CreateRwObject();
    }
    for (CObject* pObject : remappedObjects)
        pObject->ReloadRemapTexture();

    // the streaming may let go of them again
    for (const auto& pin : pinned)
    {
        if (pin.second & STRFLAG_DONTDELETE)
            continue;
        CBaseModelInfo* pModelInfo = pin.first < RESOURCE_ID_TXD ? CModelInfo::GetModelInfo(pin.first) : NULL;
        if (pModelInfo && (pModelInfo->GetModelType() == MI_TYPE_PED || pModelInfo->GetModelType() == MI_TYPE_VEHICLE))
            CStreaming::ms_aInfoForModel[pin.first].ClearFlag(STRFLAG_DONTDELETE);
        else
            CStreaming::SetModelIsDeletable(pin.first);
    }

    CModLoader::Log("Refreshed %d resources, %d vehicles, %d peds and %d objects made again", (int32)refresh.size(), (int32)vehicles.size(), (int32)peds.size(),
                    (int32)objects.size());
}

void CModStreaming::Refresh()
{
    // the streaming hasn't read its directories yet, it takes the files as they are then
    if (!s_bLoaded || !CStreaming::IsInitialised())
        return;

    if (s_imageIndex == -1)
    {
        if (!CModFiles::GetStreamFiles().empty())
            CModLoader::Log("Warning: Streamed files added to the mods take a restart");
        return;
    }

    // nothing may be on its way in while the entries change
    CStreaming::FlushChannels();
    // a file read before may have been written again or replaced since
    SDL_LockMutex(s_pImageMutex);
    CloseReadFiles();
    SDL_UnlockMutex(s_pImageMutex);

    std::unordered_map<int32, std::string> stampsBefore;
    stampsBefore.swap(s_entryStamps);

    // the entries the mods had go back to the images', or out of the read chains if they had none
    std::unordered_set<int32> previous;
    previous.swap(s_modEntries);
    for (int32 index : previous)
    {
        CStreamingInfo& info = CStreaming::ms_aInfoForModel[index];
        const CModStockEntry& stock = s_stock[index];
        info.SetNextModelOnCd(-1);
        if (stock.size != 0)
        {
            info.SetCdImage(stock.image);
            info.SetCdPosnAndSize(stock.posn, stock.size);
        }
        else
        {
            // a slot the mods made can't go: it keeps its file until the game restarts
            s_modEntries.insert(index);
        }
    }

    AddEntries(false);

    // the entries whose file changed: a slot that kept its file hasn't
    std::set<int32> changed;
    for (const auto& before : stampsBefore)
    {
        auto it = s_entryStamps.find(before.first);
        if (it != s_entryStamps.end() ? it->second != before.second : !s_modEntries.count(before.first))
            changed.insert(before.first);
    }
    for (const auto& after : s_entryStamps)
    {
        if (!stampsBefore.count(after.first))
            changed.insert(after.first);
    }

    // the directories point into the image just rebuilt. the player is built once at the start, so a changed clothes
    // item or special model isn't taken before a restart
    CClothesBuilder::LoadCdDirectory();

    if (!changed.empty())
        ReloadResources(changed);
}

void CModStreaming::AddClothes(CDirectory& dir)
{
    for (const CDirectory::DirectoryInfo& entry : s_clothes)
    {
        CDirectory::DirectoryInfo* pExisting = dir.FindItem(entry.name);
        if (pExisting)
            *pExisting = entry;
        else
            dir.AddItem(entry);
    }
}

const char* CModStreaming::FindLevelFile(const char* pFilename)
{
    if (!CModFiles::IsActive())
        return pFilename;

    const char* name = pFilename;
    for (const char* p = pFilename; *p; p++)
    {
        if (*p == '\\' || *p == '/')
            name = p + 1;
    }
    std::string key = ToLower(name);
    while (!key.empty() && (key.back() == ' ' || key.back() == '.'))
        key.pop_back();

    auto it = s_levelFiles.find(key);
    if (it != s_levelFiles.end())
        return it->second;

    // only before the streaming has taken the files
    if (s_bLoaded)
        return pFilename;

    const std::vector<const CModFile*>& files = CModFiles::GetStreamFiles();
    for (auto file = files.rbegin(); file != files.rend(); ++file)
    {
        // the game opens a level file by its path, an archive's entry has none
        if ((*file)->type == MODFILE_STREAM && !(*file)->bInArchive && key == (*file)->GetName())
        {
            const char* path = CModFiles::KeepString((*file)->absPath);
            s_levelFiles[key] = path;
            CModLoader::Log("Using \"%s\" as a level file", path);
            return path;
        }
    }
    return pFilename;
}
