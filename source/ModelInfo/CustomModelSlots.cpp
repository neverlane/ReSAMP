#include "CustomModelSlots.h"

#include "../Core/CdStream.h"
#include "../Core/Log.h"
#include "../Core/Platform/platform.h"
#include "../Core/Timer.h"
#include "../Peds/PlayerPed.h"
#include "../Renderer/RwStuff/TxdStore.h"
#include "../World/Objects/Object.h"
#include "../World/Pickups.h"
#include "../World/Pools.h"
#include "../World/Streaming/Streaming.h"
#include "ModelInfo.h"
#include "PedModelInfo.h"
#include "TimeModelInfo.h"

#include <SDL3/SDL.h>
#include <unordered_map>
#include <unordered_set>

#include <algorithm>
#include <stdio.h>
#include <string>
#include <vector>

#define CUSTOM_IMAGE_NAME "CUSTOMMODELS"
#define MAX_CUSTOM_FILE_SIZE (64 * 1024 * 1024)            // the streaming's buffers grow to the largest
#define LEAVING_CHECK_FRAMES 16
#define TXD_SLOTS_LEFT_FREE 16            // for the game's own

struct SCustomModelSlot
{
    enum eState
    {
        SLOT_FREE,            // its model info stays till the next model, an index left somewhere is still one of a model
        SLOT_USED,
        SLOT_LEAVING,
    };
    eState state;
    bool bFailed;
    int32 nServerId;
    int32 nTxd;
    uint32 nSize, nCrc;            // the dff's
};

struct SCustomTxd
{
    int32 nUsers;
    uint32 nSize, nCrc;
};

// a file's place in the image, the last sector is padded with zeros
struct SCustomImageFile
{
    std::string path;
    uint32 nSector, nSectors, nBytes;
};

static SCustomModelSlot s_aSlots[NUM_CUSTOM_MODEL_INFOS];
static int32 s_nNextSlot;
static std::unordered_map<int32, int32> s_ids;            // the slots by the server's ids
static std::vector<int32> s_aLeaving;
static std::unordered_map<int32, SCustomTxd> s_txds;            // by their txd slots
static bool s_bUnusedTxds;

// append only: the cd stream's threads read it, and what was asked for before still reads the right file
static std::vector<SCustomImageFile> s_aImageFiles;
static std::unordered_map<std::string, int32> s_imageFileByPath;
static uint32 s_nImageSectors;
static uint64 s_nImagePosition;
static SDL_Mutex* s_pImageMutex;
static int32 s_nImage = -1;            // in CStreaming::ms_files

// the image

static Sint64 SDLCALL ImageSize(void* pUserData)
{
    return (Sint64)s_nImageSectors * CDSTREAM_SECTOR_SIZE;
}

static Sint64 SDLCALL ImageSeek(void* pUserData, Sint64 nOffset, SDL_IOWhence whence)
{
    const Sint64 nBase = whence == SDL_IO_SEEK_CUR ? (Sint64)s_nImagePosition : whence == SDL_IO_SEEK_END ? ImageSize(pUserData) : 0;
    if (nBase + nOffset < 0)
        return -1;
    s_nImagePosition = (uint64)(nBase + nOffset);
    return (Sint64)s_nImagePosition;
}

static size_t SDLCALL ImageRead(void* pUserData, void* pData, size_t nSize, SDL_IOStatus* pStatus)
{
    uint8* pOut = (uint8*)pData;
    size_t nDone = 0;

    SDL_LockMutex(s_pImageMutex);
    while (nDone < nSize)
    {
        const uint32 nSector = (uint32)(s_nImagePosition / CDSTREAM_SECTOR_SIZE);
        auto it = std::upper_bound(s_aImageFiles.begin(), s_aImageFiles.end(), nSector, [](uint32 n, const SCustomImageFile& file) { return n < file.nSector; });
        if (it == s_aImageFiles.begin() || nSector >= (it - 1)->nSector + (it - 1)->nSectors)
        {
            *pStatus = SDL_IO_STATUS_EOF;
            break;
        }
        --it;

        const uint64 nOffset = s_nImagePosition - (uint64)it->nSector * CDSTREAM_SECTOR_SIZE;
        const size_t nChunk = (size_t)std::min<uint64>(nSize - nDone, (uint64)it->nSectors * CDSTREAM_SECTOR_SIZE - nOffset);
        const size_t nWanted = nOffset < it->nBytes ? (size_t)std::min<uint64>(nChunk, it->nBytes - nOffset) : 0;
        size_t nRead = 0;
        if (nWanted)
        {
            if (FILE* pFile = GameFOpen(it->path.c_str(), "rb"))
            {
                if (fseek(pFile, (long)nOffset, SEEK_SET) == 0)
                    nRead = fread(pOut + nDone, 1, nWanted, pFile);
                fclose(pFile);
            }
        }
        // one that's gone or cut short is zeros: the streaming would try a failed read forever, the checksum tells it
        memset(pOut + nDone + nRead, 0, nChunk - nRead);
        nDone += nChunk;
        s_nImagePosition += nChunk;
    }
    SDL_UnlockMutex(s_pImageMutex);
    return nDone;
}

static size_t SDLCALL ImageWrite(void* pUserData, const void* pData, size_t nSize, SDL_IOStatus* pStatus)
{
    *pStatus = SDL_IO_STATUS_READONLY;
    return 0;
}

static bool SDLCALL ImageClose(void* pUserData)
{
    s_nImage = -1;
    return true;
}

static bool OpenImage()
{
    if (s_nImage != -1)
        return true;
    if (!s_pImageMutex)
        s_pImageMutex = SDL_CreateMutex();
    SDL_IOStreamInterface iface;
    SDL_INIT_INTERFACE(&iface);
    iface.size = ImageSize;
    iface.seek = ImageSeek;
    iface.read = ImageRead;
    iface.write = ImageWrite;
    iface.close = ImageClose;
    SDL_IOStream* pStream = SDL_OpenIO(&iface, NULL);
    if (!pStream)
        return false;
    s_nImage = CStreaming::AddImageStream(CUSTOM_IMAGE_NAME, pStream);
    if (s_nImage == -1)
        SDL_CloseIO(pStream);
    return s_nImage != -1;
}

static uint32 GetNumSectors(uint32 nBytes)
{
    return (nBytes + CDSTREAM_SECTOR_SIZE - 1) / CDSTREAM_SECTOR_SIZE;
}

// its first sector, -1 if the image is full
static int32 AddImageFile(const SCustomModelFile& file)
{
    auto it = s_imageFileByPath.find(file.szPath);
    if (it != s_imageFileByPath.end() && s_aImageFiles[it->second].nBytes == file.nSize)
        return (int32)s_aImageFiles[it->second].nSector;

    const uint32 nSectors = GetNumSectors(file.nSize);
    if ((uint64)s_nImageSectors + nSectors > CDSTREAM_SECTOR_MASK)
        return -1;
    SDL_LockMutex(s_pImageMutex);
    const uint32 nSector = s_nImageSectors;
    s_aImageFiles.push_back({file.szPath, nSector, nSectors, file.nSize});
    s_nImageSectors += nSectors;
    SDL_UnlockMutex(s_pImageMutex);
    s_imageFileByPath[file.szPath] = (int32)s_aImageFiles.size() - 1;
    return (int32)nSector;
}

// the txds, models of the same file share one

static int32 AddTxd(const SCustomModelFile& file)
{
    for (auto& txd : s_txds)
    {
        if (txd.second.nCrc == file.nCrc && txd.second.nSize == file.nSize)
        {
            txd.second.nUsers++;
            return txd.first;
        }
    }
    if (CTxdStore::GetNumFreeSlots() <= TXD_SLOTS_LEFT_FREE)
        return -1;
    const int32 nSector = AddImageFile(file);
    if (nSector == -1)
        return -1;
    char szName[24];
    snprintf(szName, sizeof(szName), "mdl_%08X", file.nCrc);
    const int32 nTxd = CTxdStore::AddTxdSlot(szName);
    s_txds[nTxd] = {1, file.nSize, file.nCrc};
    CStreaming::SetFile(nTxd + RESOURCE_ID_TXD, s_nImage, (uint32)nSector, GetNumSectors(file.nSize));
    return nTxd;
}

static void ReleaseTxd(int32 nTxd)
{
    s_bUnusedTxds |= --s_txds[nTxd].nUsers == 0;
}

// what's been read of one that's still being read refers to it
static void FreeUnusedTxds()
{
    s_bUnusedTxds = false;
    for (auto it = s_txds.begin(); it != s_txds.end();)
    {
        const int32 nTxd = it->first;
        if (it->second.nUsers > 0 || CTxdStore::GetNumRefs(nTxd) > 0)
        {
            s_bUnusedTxds |= it->second.nUsers == 0;
            ++it;
            continue;
        }
        CStreaming::RemoveTxd(nTxd);
        CStreaming::SetFile(nTxd + RESOURCE_ID_TXD, 0, 0, 0);
        CTxdStore::RemoveTxdSlot(nTxd);
        it = s_txds.erase(it);
    }
}

// the models

static CBaseModelInfo* CopyModelInfo(int32 nBaseModel, bool bPed)
{
    CBaseModelInfo* pBase = nBaseModel >= 0 && nBaseModel < NUM_STOCK_MODEL_INFOS ? CModelInfo::GetModelInfo(nBaseModel) : NULL;
    if (!pBase)
        return NULL;
    switch (pBase->GetModelType())
    {
        case MI_TYPE_PED:
            return bPed ? new CPedModelInfo(*(CPedModelInfo*)pBase) : NULL;
        case MI_TYPE_ATOMIC:
            // one that breaks has only its whole version, sa-mp's have one atomic
            return bPed ? NULL : new CAtomicModelInfo(*pBase->AsAtomicModelInfoPtr());
        case MI_TYPE_LOD:
            return bPed ? NULL : new CLodAtomicModelInfo(*pBase->AsLodAtomicModelInfoPtr());
        case MI_TYPE_TIME:
            if (bPed)
                return NULL;
            if (pBase->AsLodAtomicModelInfoPtr())
                return new CLodTimeModelInfo(*(CLodTimeModelInfo*)pBase);
            return new CTimeModelInfo(*(CTimeModelInfo*)pBase);
    }
    return NULL;
}

static int32 FindFreeSlot()
{
    for (int32 i = 0; i < NUM_CUSTOM_MODEL_INFOS; i++)
    {
        const int32 nSlot = (s_nNextSlot + i) % NUM_CUSTOM_MODEL_INFOS;
        if (s_aSlots[nSlot].state == SCustomModelSlot::SLOT_FREE)
        {
            // the ones just left are taken last
            s_nNextSlot = (nSlot + 1) % NUM_CUSTOM_MODEL_INFOS;
            return nSlot;
        }
    }
    return -1;
}

int32 CCustomModelSlots::Add(int32 nServerId, int32 nBaseModel, bool bPed, const SCustomModelFile& dff, const SCustomModelFile& txd)
{
    Remove(nServerId);
    // the server's ids of the two kinds, one mustn't be taken for the other
    if (bPed ? nServerId <= 20000 || nServerId > 30000 : nServerId > -1000 || nServerId < -30000)
        return -1;
    if (!CStreaming::IsInitialised() || dff.nSize == 0 || dff.nSize > MAX_CUSTOM_FILE_SIZE || txd.nSize == 0 || txd.nSize > MAX_CUSTOM_FILE_SIZE || !OpenImage() ||
        !CStreaming::GrowBuffers(GetNumSectors(std::max(dff.nSize, txd.nSize))))
        return -1;
    const int32 nSlot = FindFreeSlot();
    if (nSlot == -1)
        return -1;
    const int32 nSector = AddImageFile(dff);
    if (nSector == -1)
        return -1;
    const int32 nTxd = AddTxd(txd);
    if (nTxd == -1)
        return -1;
    CBaseModelInfo* pModelInfo = CopyModelInfo(nBaseModel, bPed);
    if (!pModelInfo)
    {
        ReleaseTxd(nTxd);
        return -1;
    }

    char szName[24];
    snprintf(szName, sizeof(szName), "mdl%d", nServerId);
    pModelInfo->InitCopy(szName);
    pModelInfo->SetTexDictionary(nTxd);

    const int32 nModel = NUM_STOCK_MODEL_INFOS + nSlot;
    if (CBaseModelInfo* pOld = CModelInfo::GetModelInfo(nModel))
    {
        pOld->DeleteCollisionModel();
        delete pOld;
    }
    CModelInfo::SetModelInfo(nModel, pModelInfo);
    CStreaming::RemoveModel(nModel);
    CStreaming::SetFile(nModel, s_nImage, (uint32)nSector, GetNumSectors(dff.nSize));

    s_aSlots[nSlot] = {SCustomModelSlot::SLOT_USED, false, nServerId, nTxd, dff.nSize, dff.nCrc};
    s_ids[nServerId] = nSlot;
    return nModel;
}

void CCustomModelSlots::Remove(int32 nServerId)
{
    auto it = s_ids.find(nServerId);
    if (it == s_ids.end())
        return;
    s_aSlots[it->second].state = SCustomModelSlot::SLOT_LEAVING;
    s_aLeaving.push_back(it->second);
    s_ids.erase(it);
}

void CCustomModelSlots::RemoveAll()
{
    while (!s_ids.empty())
        Remove(s_ids.begin()->first);
}

void CCustomModelSlots::Process()
{
    if (s_bUnusedTxds)
        FreeUnusedTxds();
    if (s_aLeaving.empty() || CTimer::m_FrameCounter % LEAVING_CHECK_FRAMES)
        return;

    // an entity that isn't drawn holds no reference to its model, but it may ask for it again. so may a pickup too far to have one
    std::unordered_set<int32> used;
    for (int32 i = 0; i < CPools::GetPedPool().GetSize(); i++)
        if (CPed* pPed = CPools::GetPedPool().GetSlot(i))
            used.insert(pPed->GetModelIndex());
    for (int32 i = 0; i < CPools::GetObjectPool().GetSize(); i++)
        if (CObject* pObject = CPools::GetObjectPool().GetSlot(i))
            used.insert(pObject->GetModelIndex());
    for (const CPickup& pickup : CPickups::aPickUps)
        if (pickup.Type != PICKUP_NONE)
            used.insert(pickup.MI);

    size_t nKept = 0;
    for (int32 nSlot : s_aLeaving)
    {
        SCustomModelSlot& slot = s_aSlots[nSlot];
        const int32 nModel = NUM_STOCK_MODEL_INFOS + nSlot;
        if (CModelInfo::GetModelInfo(nModel)->GetNumRefs() > 0 || used.count(nModel))
        {
            s_aLeaving[nKept++] = nSlot;
            continue;
        }
        CStreaming::RemoveModel(nModel);
        CStreaming::SetFile(nModel, 0, 0, 0);
        ReleaseTxd(slot.nTxd);
        slot.nTxd = -1;
        slot.state = SCustomModelSlot::SLOT_FREE;
    }
    s_aLeaving.resize(nKept);
}

int32 CCustomModelSlots::Find(int32 nServerId)
{
    auto it = s_ids.find(nServerId);
    return it != s_ids.end() && !s_aSlots[it->second].bFailed ? NUM_STOCK_MODEL_INFOS + it->second : -1;
}

bool CCustomModelSlots::IsCustomModel(int32 nModel)
{
    return nModel >= NUM_STOCK_MODEL_INFOS && nModel < NUM_MODEL_INFOS;
}

int32 CCustomModelSlots::GetServerId(int32 nModel)
{
    return IsCustomModel(nModel) ? s_aSlots[nModel - NUM_STOCK_MODEL_INFOS].nServerId : nModel;
}

bool CCustomModelSlots::IsCustom(int32 nResource)
{
    return IsCustomModel(nResource) || (nResource >= RESOURCE_ID_TXD && nResource < RESOURCE_ID_COL && s_txds.count(nResource - RESOURCE_ID_TXD));
}

bool CCustomModelSlots::GetFile(int32 nResource, uint32& nSize, uint32& nCrc)
{
    if (IsCustomModel(nResource))
    {
        const SCustomModelSlot& slot = s_aSlots[nResource - NUM_STOCK_MODEL_INFOS];
        nSize = slot.nSize;
        nCrc = slot.nCrc;
        return true;
    }
    if (nResource < RESOURCE_ID_TXD || nResource >= RESOURCE_ID_COL)
        return false;
    auto it = s_txds.find(nResource - RESOURCE_ID_TXD);
    if (it == s_txds.end())
        return false;
    nSize = it->second.nSize;
    nCrc = it->second.nCrc;
    return true;
}

void CCustomModelSlots::OnFileFailed(int32 nResource, const char* szError)
{
    CStreaming::RemoveModel(nResource);
    CStreaming::SetFile(nResource, 0, 0, 0);
    if (IsCustomModel(nResource))
    {
        SCustomModelSlot& slot = s_aSlots[nResource - NUM_STOCK_MODEL_INFOS];
        slot.bFailed = true;
        CLog::Print("! custom model %d (0x%X.dff): %s", slot.nServerId, slot.nCrc, szError);
    }
    else
        CLog::Print("! custom textures 0x%X.txd: %s", s_txds[nResource - RESOURCE_ID_TXD].nCrc, szError);
}

void CCustomModelSlots::Shutdown()
{
    for (int32 i = NUM_STOCK_MODEL_INFOS; i < NUM_MODEL_INFOS; i++)
        if (CBaseModelInfo* pModelInfo = CModelInfo::GetModelInfo(i))
            pModelInfo->Shutdown();
    s_ids.clear();
    s_aLeaving.clear();
}
