#include "Streaming.h"

#include "../../Animation/AnimManager.h"
#include "../../Collision/ColModel.h"
#include "../../Collision/ColStore.h"
#include "../../Core/CdStream.h"
#include "../../Core/Charset.h"
#include "../../Core/Directory.h"
#include "../../Core/Exceptions.h"
#include "../../Core/FileMgr.h"
#include "../../Core/KeyGen.h"
#include "../../Core/Log.h"
#include "../../Core/Maths/Maths.h"
#include "../../Core/MemoryMgr.h"
#include "../../Core/Platform/platform.h"
#include "../../Core/Templates/PtrList.h"
#include "../../Core/Threading/JobManager.h"
#include "../../Core/Timer.h"
#include "../../FrontEnd/Frontend.h"
#include "../../FrontEnd/Radar.h"
#include "../../ModLoader/DataMerge.h"
#include "../../ModLoader/ModStreaming.h"
#include "../../ModelInfo/AtomicModelInfo.h"
#include "../../ModelInfo/ClumpModelInfo.h"
#include "../../ModelInfo/CustomModelSlots.h"
#include "../../ModelInfo/ModelIds.h"
#include "../../ModelInfo/ModelInfo.h"
#include "../../ModelInfo/TimeModelInfo.h"
#include "../../ModelInfo/VehicleModelInfo.h"
#include "../../Network/NetGame.h"
#include "../../Network/RpcQueue.h"
#include "../../Peds/Clothes/ClothesBuilder.h"
#include "../../Peds/Input/Pad.h"
#include "../../Peds/Ped.h"
#include "../../Peds/Player.h"
#include "../../Peds/PlayerPed.h"
#include "../../Peds/Wanted.h"
#include "../../Renderer/RwStuff/TxdStore.h"
#include "../../Vehicles/Vehicle.h"
#include "../2dEffect.h"
#include "../Buildings/Building.h"
#include "../Buildings/IplStore.h"
#include "../Camera/Camera.h"
#include "../Entity/Entity.h"
#include "../Game.h"
#include "../Objects/Dummy.h"
#include "../Objects/Object.h"
#include "../PathFind.h"
#include "../Pools.h"
#include "../Scene/Frame.h"
#include "../Scene/PostEffects.h"
#include "../Scene/Renderer.h"
#include "../Sector.h"
#include "../Weather/Clock.h"
#include "../Weather/Weather.h"
#include "../World.h"
#include "../Zones.h"
#include "FileLoader.h"
#include "StreamingThread.h"
#include "StreamingUtil.h"

#include <SDL3/SDL_timer.h>
#include <tracy/Tracy.hpp>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>

int32 timeBeforeNextLoad;
static int32 gForcedLayer;
static bool gbForceLayerRead;
static int32 gTimeBeforeChangeVehicles;
static bool gDisableCopsOnBikes;
static bool gGenerateCopsOnBikes;
bool bLoadingScene;
int32 CStreaming::ms_bIsInitialised;
CStreamingInfo* CStreamingInfo::ms_pArrayBase;
bool CStreaming::ms_disableStreaming;
bool CStreaming::ms_bPlayerWaits;
CStreamingInfo CStreaming::ms_aInfoForModel[NUM_RESOURCE_IDS];
int32 CStreaming::ms_numModelsRequested;
uint32 CStreaming::ms_numReads;
bool CStreaming::ms_abUnreadable[NUM_RESOURCE_IDS];
int32 CStreaming::ms_memoryUsed;
char* CStreaming::ms_pStreamingBuffer[NUM_STREAMING_CHANNELS];
int32 CStreaming::ms_streamingBufferSize;
bool CStreaming::ms_bEnableRequestListPurge;
CStreamingInfo* CStreaming::ms_pStartLoadedList;
CStreamingInfo* CStreaming::ms_pEndLoadedList;
CStreamingInfo* CStreaming::ms_pStartRequestedList;
CStreamingInfo* CStreaming::ms_pEndRequestedList;
CLoadedCarGroup CStreaming::ms_vehiclesLoaded;
int32 CStreaming::ms_lastCullZone;
int32 CStreaming::ms_numPriorityRequests;
bool CStreaming::m_bStreamHarvesterModelsThisFrame;
bool CStreaming::m_bHarvesterModelsRequested;
int32 CStreaming::ms_oldSectorX;
int32 CStreaming::ms_oldSectorY;
int32 CStreaming::ms_channelError;
CStreaming::StreamChannel CStreaming::ms_channel[NUM_STREAMING_CHANNELS];
bool CStreaming::ms_bLoadingBigModel;
CStreamingFile CStreaming::ms_files[STREAMING_MAX_IMAGES];
CDirectory* CStreaming::ms_pExtraObjectsDir;
CLinkList<CEntity*> CStreaming::ms_rwObjectInstances;
CStreaming::DebugStats CStreaming::ms_debugStats;
struct SLoadingFile
{
    SStreamedFile file;
    // its results are still to be put in or discarded, whatever became of the model since
    bool bGiven;
    // held for it, -1 for none
    int32 nTxd;
    int32 nAnimBlock;
};
static SLoadingFile s_aLoadingFiles[NUM_STREAMING_CHANNELS][NUM_STREAMING_CHANNEL_MODELS];
static int32 gGta3ImageIndex;
static int32 gGtaIntImageIndex;
static CLink<CEntity*>* pCurrentRenderLink;
static uint64 s_nFrameLoadNs;
// the channel whose turn it is: its read was asked for first, the other's models may need its txds
static int32 s_nCurrentChannel;
// that many pieces come within a frame: a disk that has to seek reads one or two, the rest all
static int32 s_nMostReads = NUM_STREAMING_CHANNEL_MODELS;
static const uint64 SLOW_READ_NS = 10000000;
uint32 CStreaming::ms_memoryAvailable = 25600000;
int32 CStreaming::desiredNumVehiclesLoaded = 12;

static bool bLoadVehiclesWhenLoadingScene = true;
static int32 gCopCarList[5] = {599, 596, 597, 598, 523};
static int32 gCopList[5] = {283, 280, 281, 282, 284};
static int32 gAmbulanceList[4] = {-1, 416, 416, 416};
static int32 gMedicList[4] = {-1, 274, 276, 275};
static int32 gFireEngineList[4] = {-1, 407, 407, 407};
static int32 gFiremanList[4] = {-1, 277, 279, 278};

inline void CStreaming::RequestTxd(int32 index, int32 flags)
{
    RequestModel(index + RESOURCE_ID_TXD, flags);
}

void CStreamingInfo::Init()
{
    SetStatus(STRINFO_NOTLOADED);
    m_nextIndex = -1;
    m_prevIndex = -1;
    m_nextModelOnCd = -1;
    m_image = 0;
    m_cdSize = 0;
    m_cdPosn = 0;
}

void CStreamingInfo::AddToList(CStreamingInfo* pListHead)
{
    int32 thisIndex = (int32)(this - ms_pArrayBase);
    int32 headIndex = (int32)(pListHead - ms_pArrayBase);

    m_nextIndex = pListHead->m_nextIndex;
    m_prevIndex = headIndex;
    pListHead->m_nextIndex = thisIndex;
    ms_pArrayBase[m_nextIndex].m_prevIndex = thisIndex;
}

void CStreamingInfo::RemoveFromList()
{
    ms_pArrayBase[m_nextIndex].m_prevIndex = m_prevIndex;
    ms_pArrayBase[m_prevIndex].m_nextIndex = m_nextIndex;
    m_nextIndex = -1;
    m_prevIndex = -1;
}

CStreamingInfo* CStreamingInfo::GetNext()
{
    if (m_nextIndex == -1)
        return NULL;
    return &ms_pArrayBase[m_nextIndex];
}

CStreamingInfo* CStreamingInfo::GetPrev()
{
    if (m_prevIndex == -1)
        return NULL;
    return &ms_pArrayBase[m_prevIndex];
}

bool CStreamingInfo::InList()
{
    return m_nextIndex != -1;
}

uint32 CStreamingInfo::GetCdPosn()
{
    return m_cdPosn + CStreaming::ms_files[m_image].m_lsn;
}

uint32 CStreamingInfo::GetCdSize()
{
    return m_cdSize;
}

bool CStreamingInfo::GetCdPosnAndSize(uint32& posn, uint32& size)
{
    if (m_cdSize == 0)
        return false;
    posn = m_cdPosn + CStreaming::ms_files[m_image].m_lsn;
    size = m_cdSize;
    return true;
}

void CStreamingInfo::SetCdPosnAndSize(uint32 posn, uint32 size)
{
    m_cdPosn = posn;
    m_cdSize = size;
}

bool CStreaming::IsInitialised()
{
    return ms_bIsInitialised;
}

void CStreaming::InitImageList()
{
    for (int32 i = 0; i < STREAMING_MAX_IMAGES; i++)
    {
        ms_files[i].m_name[0] = '\0';
        ms_files[i].m_lsn = 0;
    }

    gGta3ImageIndex = AddImageToList("MODELS\\GTA3.IMG", true);
    gGtaIntImageIndex = AddImageToList("MODELS\\GTA_INT.IMG", true);
    if (ms_files[1].m_name[0] == '\0')
        FatalError("models\\gta3.img or models\\gta_int.img is missing, the game has to be started from its folder");
}

int32 CStreaming::AddImageToList(const char* pName, bool bRegisterFiles)
{
    // the .dat files' lines end in a space, only windows opens a file with it
    std::string name = pName;
    name.erase(name.find_last_not_of(' ') + 1);
    const char* pImageName = name.c_str();

    // sa-mp's default.dat lists gta3.img again
    for (int32 i = 0; i < STREAMING_MAX_IMAGES; i++)
    {
        if (!StrICmp(ms_files[i].m_name, pImageName))
            return i;
    }
    for (int32 i = 0; i < STREAMING_MAX_IMAGES; i++)
    {
        if (ms_files[i].m_name[0] == '\0')
        {
            // an image that can't be opened takes no slot, its entries would read another image's sectors
            int32 lsn = CdStream::Open(pImageName);
            if (lsn < 0)
            {
                CFileMgr::LogError("image couldn't be opened: %s", pImageName);
                return 0;
            }
            StrCopy(ms_files[i].m_name, pImageName);
            ms_files[i].m_lsn = lsn;
            ms_files[i].m_bRegister = bRegisterFiles;
            char utf8Name[GAME_MAX_PATH * 2];
            SystemToUtf8(pImageName, utf8Name, sizeof(utf8Name));
            CLog::Print("* image: %s", utf8Name);
            return i;
        }
    }
    CFileMgr::LogError("no image slot left for %s", pImageName);
    return 0;
}

int32 CStreaming::AddImageStream(const char* pName, SDL_IOStream* pStream)
{
    for (int32 i = 0; i < STREAMING_MAX_IMAGES; i++)
    {
        if (ms_files[i].m_name[0] != '\0')
            continue;
        const int32 lsn = CdStream::OpenStream(pStream);
        if (lsn < 0)
            return -1;
        StrCopy(ms_files[i].m_name, pName);
        ms_files[i].m_lsn = lsn;
        ms_files[i].m_bRegister = false;
        return i;
    }
    return -1;
}

bool CStreaming::GrowBuffers(uint32 sectors)
{
    // the largest file takes both channels' together
    if ((int32)sectors <= ms_streamingBufferSize * 2)
        return true;
    for (int32 i = 0; i < 4 && IsReading(); i++)
        FlushChannels();
    if (IsReading())
        return false;
    const uint32 total = (sectors + 1) & ~1u;
    char* pBuffer = (char*)CMemoryMgr::MallocAlign((size_t)total * CDSTREAM_SECTOR_SIZE, CDSTREAM_SECTOR_SIZE, 0);
    if (!pBuffer)
        return false;
    CMemoryMgr::FreeAlign(ms_pStreamingBuffer[0]);
    ms_streamingBufferSize = total / 2;
    ms_pStreamingBuffer[0] = pBuffer;
    ms_pStreamingBuffer[1] = pBuffer + ms_streamingBufferSize * CDSTREAM_SECTOR_SIZE;
    return true;
}

void CStreaming::SetFile(int32 index, int32 image, uint32 sector, uint32 sectors)
{
    CStreamingInfo& info = ms_aInfoForModel[index];
    ASSERT(info.GetStatus() == STRINFO_NOTLOADED, "resource %d", index);
    info.SetCdImage(image);
    info.SetCdPosnAndSize(sector, sectors);
    info.SetNextModelOnCd(-1);
    info.ClearFlags();
    ms_abUnreadable[index] = false;
}

void CStreaming::LoadCdDirectory()
{
    int32 i = 0;
    while (i < STREAMING_MAX_IMAGES && ms_files[i].m_name[0] != '\0')
    {
        if (ms_files[i].m_bRegister)
            LoadCdDirectory(ms_files[i].m_name, i);
        i++;
    }

    // mod loader: the mods' streamed files, in place of the images' entries of the same name
    CModStreaming::LoadCdDirectory();
}

// an entry with an unknown extension clears isValid and skips the GetCdPosnAndSize test
void CStreaming::LoadCdDirectory(const char* pDirName, int32 imgIndex)
{
    uint32 posn, size;
    int32 index = 0;
    char* pDot;
    int32 prevModel = -1;
    bool isValid;

    std::vector<CDirectory::DirectoryInfo> entries;
    CDirectory::ReadEntries(pDirName, entries);
    for (CDirectory::DirectoryInfo& info : entries)
    {
        if (info.size > ms_streamingBufferSize)
            ms_streamingBufferSize = info.size;

        info.name[23] = '\0';
        pDot = strchr(info.name, '.');

        if (pDot == NULL || pDot - info.name > 20)
        {
            info.name[23] = '\0';
            prevModel = -1;
            continue;
        }

        *pDot = '\0';
        isValid = true;

        if (!StrNICmp(pDot + 1, "DFF", 3))
        {
            if (CModelInfo::GetModelInfo(info.name, &index) == NULL)
            {
                info.posn |= imgIndex << 24;            // the image's index in the position's top byte
                ms_pExtraObjectsDir->AddItem(info);
                prevModel = -1;
                continue;
            }
        }
        else if (!StrNICmp(pDot + 1, "TXD", 3))
        {
            index = CTxdStore::FindTxdSlot(info.name);
            if (index == -1)
            {
                index = CTxdStore::AddTxdSlot(info.name);
                AddVehicleRemapTxd(info.name, index);
            }
            index += RESOURCE_ID_TXD;
        }
        else if (!StrNICmp(pDot + 1, "COL", 3))
        {
            index = CColStore::FindColSlot(info.name);
            if (index == -1)
                index = CColStore::AddColSlot(info.name);
            if (index == -1)
                isValid = false;
            index += RESOURCE_ID_COL;
        }
        else if (!StrNICmp(pDot + 1, "IPL", 3))
        {
            index = CIplStore::FindIplSlot(info.name);
            if (index == -1)
                index = CIplStore::AddIplSlot(info.name);
            if (index == -1)
                isValid = false;
            index += RESOURCE_ID_IPL;
        }
        else if (!StrNICmp(pDot + 1, "DAT", 3))
        {
            if (sscanf(&info.name[5], "%d", &index) != 1)            // the path region's number, after "nodes"
                isValid = false;
            index += RESOURCE_ID_DAT;
        }
        else if (!StrNICmp(pDot + 1, "IFP", 3))
        {
            index = CAnimManager::RegisterAnimBlock(info.name);
            if (index == -1)
                isValid = false;
            index += RESOURCE_ID_IFP;
        }
        else
        {
            *pDot = '.';
            isValid = false;
        }

        if (isValid && !ms_aInfoForModel[index].GetCdPosnAndSize(posn, size))
        {
            ms_aInfoForModel[index].SetCdImage(imgIndex);
            if (info.realSize != 0)
                info.size = info.realSize;
            ms_aInfoForModel[index].SetCdPosnAndSize(info.posn, info.size);
            ms_aInfoForModel[index].ClearFlags();
            if (prevModel != -1)
                ms_aInfoForModel[prevModel].SetNextModelOnCd(index);
            prevModel = index;
        }
        else
            prevModel = -1;
    }
}

void CStreaming::Init2()
{
    int32 i;

    for (i = 0; i < NUM_RESOURCE_IDS; i++)
        ms_aInfoForModel[i].Init();

    CStreamingInfo::SetArrayBase(ms_aInfoForModel);

    ms_pStartLoadedList = &ms_aInfoForModel[RESOURCE_ID_LISTS + 0];
    ms_pEndLoadedList = &ms_aInfoForModel[RESOURCE_ID_LISTS + 1];
    ms_pStartRequestedList = &ms_aInfoForModel[RESOURCE_ID_LISTS + 2];
    ms_pEndRequestedList = &ms_aInfoForModel[RESOURCE_ID_LISTS + 3];

    ms_pStartLoadedList->m_nextIndex = RESOURCE_ID_LISTS + 1;
    ms_pStartLoadedList->m_prevIndex = -1;
    ms_pEndLoadedList->m_nextIndex = -1;
    ms_pEndLoadedList->m_prevIndex = RESOURCE_ID_LISTS;

    ms_pStartRequestedList->m_nextIndex = RESOURCE_ID_LISTS + 3;
    ms_pStartRequestedList->m_prevIndex = -1;
    ms_pEndRequestedList->m_nextIndex = -1;
    ms_pEndRequestedList->m_prevIndex = RESOURCE_ID_LISTS + 2;

    ms_oldSectorX = 0;
    ms_oldSectorY = 0;

    // the models CModelInfo::Initialise adds itself (MODELID_CAR_DOOR to MODELID_BODYPART_2) are always loaded
    ms_aInfoForModel[374].SetStatus(STRINFO_LOADED);
    ms_aInfoForModel[375].SetStatus(STRINFO_LOADED);
    ms_aInfoForModel[376].SetStatus(STRINFO_LOADED);
    ms_aInfoForModel[377].SetStatus(STRINFO_LOADED);
    ms_aInfoForModel[378].SetStatus(STRINFO_LOADED);
    ms_aInfoForModel[379].SetStatus(STRINFO_LOADED);
    ms_aInfoForModel[380].SetStatus(STRINFO_LOADED);
    ms_aInfoForModel[381].SetStatus(STRINFO_LOADED);

    ms_streamingBufferSize = 0;
    ms_disableStreaming = false;
    ms_memoryUsed = 0;
    ms_channelError = -1;
    ms_bLoadingBigModel = false;
    ms_bEnableRequestListPurge = true;
    m_bStreamHarvesterModelsThisFrame = false;
    m_bHarvesterModelsRequested = false;

    ms_channel[0].status = STATUS_IDLE;
    ms_channel[1].status = STATUS_IDLE;

    for (i = 0; i < 16; i++)
    {
        ms_channel[0].currentLoading[i] = -1;
        ms_channel[1].currentLoading[i] = -1;
    }

    // what's already loaded (the level's model and texture files) stays loaded
    for (i = 0; i < NUM_MODEL_INFOS; i++)
    {
        CBaseModelInfo* pModelInfo = CModelInfo::GetModelInfo(i);
        if (pModelInfo && pModelInfo->GetRwObject())
        {
            CAtomicModelInfo* pAtomicModelInfo = pModelInfo->AsAtomicModelInfoPtr();
            ms_aInfoForModel[i].ClearFlags();
            ms_aInfoForModel[i].SetFlag(STRFLAG_DONTDELETE);
            ms_aInfoForModel[i].SetStatus(STRINFO_LOADED);
            if (pAtomicModelInfo)
                pAtomicModelInfo->SetAlpha(255);
        }
    }

    for (i = 0; i < TXDSTORE_SIZE; i++)
    {
        if (CTxdStore::IsValidSlot(i) && CTxdStore::GetTxd(i))
            ms_aInfoForModel[i + RESOURCE_ID_TXD].SetStatus(STRINFO_LOADED);
    }

    ms_vehiclesLoaded.Clear();
    ms_pExtraObjectsDir = new CDirectory(550);
    ms_lastCullZone = -1;
    ms_numPriorityRequests = 0;

    LoadCdDirectory();
    // the buffer also fits player.img's largest file, the original sized it by the registered images only
    // and a clothes txd larger than their largest file (stripped gta3.imgs) ran past it
    ms_streamingBufferSize = MAX(ms_streamingBufferSize, (int32)CClothesBuilder::LoadCdDirectory());

    if (ms_streamingBufferSize & 1)
        ms_streamingBufferSize++;

    // two buffers (one per channel) of half the largest file's sectors each, rounded up to even; sectors are 2048 bytes
    ms_pStreamingBuffer[0] = (char*)CMemoryMgr::MallocAlign(ms_streamingBufferSize * CDSTREAM_SECTOR_SIZE, CDSTREAM_SECTOR_SIZE, 0);
    ms_streamingBufferSize /= 2;
    ms_pStreamingBuffer[1] = ms_pStreamingBuffer[0] + ms_streamingBufferSize * CDSTREAM_SECTOR_SIZE;

    // sa-mp: streaming budget scaled by physical memory
    ms_memoryAvailable = GetStreamingBudget();
    desiredNumVehiclesLoaded = 22;

    ms_rwObjectInstances.Init(MAX_RW_OBJECT_INSTANCES);

    ms_bIsInitialised = true;
}

void CStreaming::Init()
{
    Init2();
}

void CStreaming::ReadIniFile()
{
    char* pLine;
    char* pToken1;
    char* pToken2;
    bool memFound = false;

    FILE* fid = CFileMgr::OpenFile(CModData::GetPath("stream.ini"), "r");

    while ((pLine = CFileMgr::LoadLine(fid)) != NULL)
    {
        if (*pLine == '#' || *pLine == '\0')
            continue;

        pToken1 = strtok(pLine, " ,\t");
        pToken2 = strtok(NULL, " ,\t");
        if (!StrICmp(pToken1, "memory") && !memFound)
        {
            ms_memoryAvailable = atoi(pToken2) * 1024;
        }
        else if (!StrICmp(pToken1, "devkit_memory"))
        {
            ms_memoryAvailable = atoi(pToken2) * 1024;
            memFound = true;
        }
        else if (!StrICmp(pToken1, "vehicles"))
        {
            desiredNumVehiclesLoaded = atoi(pToken2);
        }
        else if (!StrICmp(pToken1, "pe_lightchangerate"))
        {
            CPostEffects::SCREEN_EXTRA_MULT_CHANGE_RATE = atof(pToken2);
        }
        else if (!StrICmp(pToken1, "pe_lightingbasecap"))
        {
            CPostEffects::SCREEN_EXTRA_MULT_BASE_CAP = atof(pToken2);
        }
        else if (!StrICmp(pToken1, "pe_lightingbasemult"))
        {
            CPostEffects::SCREEN_EXTRA_MULT_BASE_MULT = atof(pToken2);
        }
        else if (!StrICmp(pToken1, "def_brightness_pal"))
        {
            FrontEndMenuManager.m_PrefsBrightness = atoi(pToken2);
        }
    }

    CFileMgr::CloseFile(fid);
}

void CStreaming::Shutdown()
{
    // the thread's gone, it finished them
    for (auto& aFiles : s_aLoadingFiles)
    {
        for (SLoadingFile& loading : aFiles)
        {
            if (loading.bGiven)
                loading.file.Discard();
            loading.bGiven = false;
        }
    }
    CMemoryMgr::FreeAlign(ms_pStreamingBuffer[0]);
    ms_streamingBufferSize = 0;
    delete ms_pExtraObjectsDir;
}

void CStreaming::ReInit()
{
    FlushRequestList();
    DeleteAllRwObjects();
    RemoveAllUnusedModels();

    for (int32 i = 0; i < NUM_RESOURCE_IDS; i++)
    {
        if (ms_aInfoForModel[i].IsFlagSet(STRFLAG_MISSION_REQUIRED))
            SetMissionDoesntRequireModel(i);
    }

    for (int32 i = 0; i < 82; i++)
        RemoveScript(i);

    ms_disableStreaming = false;

    gGenerateCopsOnBikes = false;
    gDisableCopsOnBikes = false;
    gTimeBeforeChangeVehicles = 0;

    for (int32 i = 290; i <= 299; i++)
    {
        RemoveModel(i);
        CModelInfo::GetModelInfo(i)->SetModelName("");
    }
    for (int32 i = 384; i <= 393; i++)
    {
        RemoveModel(i);
        CModelInfo::GetModelInfo(i)->SetModelName("");
    }
    for (int32 i = 300; i <= 319; i++)
    {
        RemoveModel(i);
        CModelInfo::GetModelInfo(i)->SetModelName("");
    }
}

// for so long after a jump the streaming waits for the disk in its time of a frame
static const uint32 AFTER_JUMP_MS = 5000;
// no vehicle goes that far in a frame
static const float JUMP_DISTANCE = 50.0f;
// longer than this nothing's held, the game stands still for the disk as the original does
static const uint32 MOST_HOLD_MS = 3000;

// our player or the camera was put somewhere else a moment ago. with what has been read by itself in each frame it would be seconds till all is there
static bool IsAfterJump(const CVector& playerPosn)
{
    static CVector s_vecPlayer, s_vecCamera;
    static uint32 s_nJumped;
    static bool s_bJumped;
    const CVector& cameraPosn = TheCamera.GetPosition();
    if ((playerPosn - s_vecPlayer).MagnitudeSqr() > CMaths::Sqr(JUMP_DISTANCE) || (cameraPosn - s_vecCamera).MagnitudeSqr() > CMaths::Sqr(JUMP_DISTANCE))
    {
        s_bJumped = true;
        s_nJumped = TickCount();
    }
    else if (TickCount() - s_nJumped > AFTER_JUMP_MS)
        s_bJumped = false;
    s_vecPlayer = playerPosn;
    s_vecCamera = cameraPosn;
    return s_bJumped;
}

static bool IsGroundComing(const CVector& playerPosn)
{
    static bool s_bWaited;
    static uint32 s_nWaitsSince;
    CPlayerPed* pPlayer = FindPlayerPed();
    const bool bHas = CStreaming::IsStreamingDisabled() || (pPlayer && pPlayer->GetAreaCode() != CGame::currArea) ||
                      (CColStore::HasCollisionLoaded(playerPosn, -1) && CIplStore::HaveIplsLoaded(playerPosn, -1));
    // or no image has it
    if (bHas || (!CStreaming::GetNumberPriorityRequests() && !CStreaming::IsReading()))
    {
        s_bWaited = false;
        return false;
    }
    if (!s_bWaited)
        s_nWaitsSince = TickCount();
    s_bWaited = true;
    if (TickCount() - s_nWaitsSince <= MOST_HOLD_MS)
        return true;
    CTimer::Suspend();
    CStreaming::LoadAllRequestedModels(true);
    CTimer::Resume();
    return false;
}

void CStreaming::Update()
{
    ZoneScopedN("CStreaming::Update");
    s_nFrameLoadNs = 0;
    CCustomModelSlots::Process();
    if (TIMER_PAUSED)
        return;

    float height = TheCamera.CalculateGroundHeight(0);
    height = TheCamera.GetPosition().z - height;

    if (!ms_disableStreaming && !CRenderer::IsLoadingPriority())
    {
        if (height < 50.0f)
        {
            if (CRenderer::ms_bRenderOutsideTunnels)
                AddModelsToRequestList(TheCamera.GetPosition(), 0);
        }
        else if (CGame::currArea == AREA_MAIN_MAP)
            AddLodsToRequestList(TheCamera.GetPosition(), 0);
    }

    if (!ms_disableStreaming && CGame::currArea == AREA_MAIN_MAP && height < 50.0f)
    {
        if (!IsVeryBusy())
        {
            StreamVehiclesAndPeds();            // sa-mp: no zone peds to stream, nothing spawns them
        }
    }

    const CVector playerPosn = FindPlayerCoors();

    // before the reading, so what a jump needs first is read in the same frame
    CColStore::LoadCollision(playerPosn, false);
    CIplStore::LoadIpls(playerPosn, false);

    // the server's calls that wait have their half
    const uint64 nMostNs = CRpcQueue::IsEmpty() ? FRAME_LOAD_NS : FRAME_LOAD_NS / 2;
    const bool bAfterJump = IsAfterJump(playerPosn);
    // both channels with nothing read and there's nothing more yet
    for (int32 nNothingRead = 0; nNothingRead < NUM_STREAMING_CHANNELS && s_nFrameLoadNs < nMostNs;)
    {
        // the rest of the time goes to the disk then, too
        if (bAfterJump)
            WaitForChannel(ms_bLoadingBigModel ? 0 : s_nCurrentChannel, nMostNs);
        nNothingRead = LoadRequestedModels(nMostNs) ? 0 : nNothingRead + 1;
    }

    ms_bPlayerWaits = IsGroundComing(playerPosn);

    if (ms_bEnableRequestListPurge)
        PurgeRequestList();
}

void CStreaming::PurgeRequestList()
{
    ZoneScopedN("CStreaming::PurgeRequestList");
    CStreamingInfo* pToDelete;
    CStreamingInfo* pPrev;
    int32 index;

    pToDelete = ms_pEndRequestedList->GetPrev();
    while (pToDelete != ms_pStartRequestedList)
    {
        index = (int32)(pToDelete - ms_aInfoForModel);
        pPrev = pToDelete->GetPrev();
        if (!pToDelete->IsFlagSet(STRFLAG_DONTDELETE | STRFLAG_MISSION_REQUIRED | STRFLAG_FORCE_LOAD | STRFLAG_PRIORITY_LOAD))
            RemoveModel(index);
        pToDelete = pPrev;
    }
}

bool CStreaming::IsVeryBusy()
{
    return (CRenderer::IsLoadingPriority() || ms_numModelsRequested > 5) ? TRUE : FALSE;
}

void CStreaming::RetryLoadFile(int32 ch)
{
    int32 cdStreamStatus;

    while (ms_channelError != -1)
    {
        switch (ms_channel[ch].status)
        {
            case STATUS_ERROR:
                ms_channel[ch].attempts++;
                cdStreamStatus = GetChannelStatus(ch);
                if (cdStreamStatus == CDSTREAM_STATUS_READING)
                {
                    cdStreamStatus = GetChannelStatus(ch);
                    if (cdStreamStatus == CDSTREAM_STATUS_READING)
                        break;
                }
                else if (cdStreamStatus == CDSTREAM_STATUS_QUEUED)
                    break;
            case STATUS_IDLE:
                ReadChannel(ch);
                ms_channel[ch].status = STATUS_LOADING;
                ms_channel[ch].loadTime = -600;
                break;
            case STATUS_LOADING:
                if (ProcessLoadingChannel(ch))
                    ms_channelError = -1;
                break;
            default:
                break;
        }
    }
}

void CStreaming::AddModelsToRequestList(const CVector& posn, uint32 reqFlag)
{
    ZoneScopedN("CStreaming::AddModelsToRequestList");
    float MinX, MinY, MaxX, MaxY;
    int32 nLeft, nBottom, nRight, nTop, nMiddleX, nMiddleY, nDistX, nDistY;
    int32 LoopX, LoopY;
    float radius;

    radius = 80.0f;
    if (CGame::currArea != AREA_MAIN_MAP)
        radius = 40.0f;

    MinX = posn.x - radius;
    MaxX = posn.x + radius;
    MinY = posn.y - radius;
    MaxY = posn.y + radius;

    int32 visAreaSector = radius / 50.0f;

    nMiddleX = SECTOR_FROM_COORD(posn.x);
    nMiddleY = SECTOR_FROM_COORD(posn.y);
    nLeft = MAX((int32)CMaths::Floor(MinX / 50.0f + 60.0f), 0);
    nBottom = MAX((int32)CMaths::Floor(MinY / 50.0f + 60.0f), 0);
    nRight = MIN((int32)CMaths::Floor(MaxX / 50.0f + 60.0f), NUM_SECTORS_X - 1);
    nTop = MIN((int32)CMaths::Floor(MaxY / 50.0f + 60.0f), NUM_SECTORS_Y - 1);

    CWorld::AdvanceCurrentScanCode();

    nDistY = nBottom - nMiddleY;
    for (LoopY = nBottom; LoopY <= nTop; LoopY++)
    {
        nDistX = nLeft - nMiddleX;
        for (LoopX = nLeft; LoopX <= nRight; LoopX++)
        {
            CSector& sector = CWorld::GetSector(LoopX, LoopY);
            CRepeatSector& rsector = CWorld::GetRepeatSector(LoopX, LoopY);
            if (nDistX * nDistX + nDistY * nDistY <= (visAreaSector - 1) * (visAreaSector - 1))
            {
                ProcessEntitiesInSectorList(sector.GetOverlapBuildingPtrList(), reqFlag);
                ProcessEntitiesInSectorList(rsector.GetOverlapObjectPtrList(), reqFlag);
                ProcessEntitiesInSectorList(sector.GetOverlapDummyPtrList(), reqFlag);
            }
            else if (nDistX * nDistX + nDistY * nDistY <= (visAreaSector + 2) * (visAreaSector + 2))
            {
                ProcessEntitiesInSectorList(sector.GetOverlapBuildingPtrList(), posn.x, posn.y, MinX, MinY, MaxX, MaxY, radius, reqFlag);
                ProcessEntitiesInSectorList(rsector.GetOverlapObjectPtrList(), posn.x, posn.y, MinX, MinY, MaxX, MaxY, radius, reqFlag);
                ProcessEntitiesInSectorList(sector.GetOverlapDummyPtrList(), posn.x, posn.y, MinX, MinY, MaxX, MaxY, radius, reqFlag);
            }
            nDistX++;
        }
        nDistY++;
    }
}

void CStreaming::ProcessEntitiesInSectorList(CPtrList& list, float CenterX, float CenterY, float MinX, float MinY, float MaxX, float MaxY, float radius, uint32 reqFlag)
{
    float DistanceSqr;
    CBaseModelInfo* pModelInfo;
    CTimeInfo* pTimeInfo;
    float maxDist;
    float radiusSqr = radius * radius;

    CPtrNode* pNode = list.GetHeadPtr();

    while (pNode)
    {
        CEntity* pEntity = (CEntity*)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetScanCode() == CWorld::GetCurrentScanCode())
            continue;
        pEntity->SetScanCode(CWorld::GetCurrentScanCode());

        if (!CStreaming::HasModelLoaded(pEntity->GetModelIndex()) && !pEntity->m_nFlags.bStreamingDontDelete && pEntity->IsInCurrentArea() && !pEntity->m_nFlags.bDontStream &&
            pEntity->m_nFlags.bIsVisible)
        {
            pModelInfo = CModelInfo::GetModelInfo(pEntity->GetModelIndex());
            pTimeInfo = pModelInfo->GetTimeInfo();
            if (pTimeInfo && !CClock::GetIsTimeInRange(pTimeInfo->GetTimeOn(), pTimeInfo->GetTimeOff()))
                continue;

            maxDist = pModelInfo->GetLodDistance();
            maxDist = CMaths::Min(radiusSqr, maxDist * maxDist);

            if (pEntity->GetPosition().x > MinX && pEntity->GetPosition().x < MaxX && pEntity->GetPosition().y > MinY && pEntity->GetPosition().y < MaxY)
            {
                DistanceSqr =
                    (CenterX - pEntity->GetPosition().x) * (CenterX - pEntity->GetPosition().x) + (CenterY - pEntity->GetPosition().y) * (CenterY - pEntity->GetPosition().y);
                if (DistanceSqr < maxDist)
                {
                    if (pModelInfo->GetRwObject() && !pEntity->GetRwObject())
                        pEntity->CreateRwObject();
                    RequestModel(pEntity->GetModelIndex(), reqFlag);
                }
            }
        }
    }
}

void CStreaming::ProcessEntitiesInSectorList(CPtrList& list, uint32 reqFlag)
{
    CBaseModelInfo* pModelInfo;
    CTimeInfo* pTimeInfo;

    CPtrNode* pNode = list.GetHeadPtr();

    while (pNode)
    {
        CEntity* pEntity = (CEntity*)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetScanCode() == CWorld::GetCurrentScanCode())
            continue;
        pEntity->SetScanCode(CWorld::GetCurrentScanCode());

        if (!CStreaming::HasModelLoaded(pEntity->GetModelIndex()) && !pEntity->m_nFlags.bStreamingDontDelete && pEntity->IsInCurrentArea() && !pEntity->m_nFlags.bDontStream &&
            pEntity->m_nFlags.bIsVisible)
        {
            pModelInfo = CModelInfo::GetModelInfo(pEntity->GetModelIndex());
            pTimeInfo = pModelInfo->GetTimeInfo();
            if (pTimeInfo && !CClock::GetIsTimeInRange(pTimeInfo->GetTimeOn(), pTimeInfo->GetTimeOff()))
                continue;

            if (pModelInfo->GetRwObject() && !pEntity->GetRwObject())
                pEntity->CreateRwObject();
            RequestModel(pEntity->GetModelIndex(), reqFlag);
        }
    }
}

void CStreaming::AddLodsToRequestList(const CVector& posn, uint32 reqFlag)
{
    ZoneScopedN("CStreaming::AddLodsToRequestList");
    float MinX, MinY, MaxX, MaxY;
    int32 nLeft, nBottom, nRight, nTop;
    int32 LoopX, LoopY;
    float radius = CRenderer::ms_fFarClipPlane;

    MinX = posn.x - radius;
    MaxX = radius + posn.x;
    MinY = posn.y - radius;
    MaxY = radius + posn.y;

    nLeft = MAX((int32)(MinX / 200.0f + 15.0f), 0);
    nBottom = MAX((int32)(MinY / 200.0f + 15.0f), 0);
    nRight = MIN((int32)(MaxX / 200.0f + 15.0f), NUM_LOD_SECTORS_X - 1);
    nTop = MIN((int32)(MaxY / 200.0f + 15.0f), NUM_LOD_SECTORS_Y - 1);

    CWorld::AdvanceCurrentScanCode();

    for (LoopY = nBottom; LoopY <= nTop; LoopY++)
    {
        for (LoopX = nLeft; LoopX <= nRight; LoopX++)
        {
            ProcessEntitiesInSectorList(CWorld::GetLodPtrList(LoopX, LoopY), posn.x, posn.y, MinX, MinY, MaxX, MaxY, radius, reqFlag);
        }
    }
}

void CStreaming::InstanceLoadedModels(const CVector& posn)
{
    float MinX, MinY, MaxX, MaxY;
    int32 nLeft, nBottom, nRight, nTop, nMiddleX, nMiddleY;
    int32 LoopX, LoopY;
    float radius;

    radius = 80.0f;
    if (CGame::currArea != AREA_MAIN_MAP)
        radius = 40.0f;

    MinX = posn.x - radius;
    MaxX = posn.x + radius;
    MinY = posn.y - radius;
    MaxY = posn.y + radius;

    nMiddleX = SECTOR_FROM_COORD(posn.x);
    nMiddleY = SECTOR_FROM_COORD(posn.y);
    nLeft = MAX((int32)CMaths::Floor(MinX / 50.0f + 60.0f), 0);
    nBottom = MAX((int32)CMaths::Floor(MinY / 50.0f + 60.0f), 0);
    nRight = MIN((int32)CMaths::Floor(MaxX / 50.0f + 60.0f), NUM_SECTORS_X - 1);
    nTop = MIN((int32)CMaths::Floor(MaxY / 50.0f + 60.0f), NUM_SECTORS_Y - 1);

    for (LoopY = nBottom; LoopY <= nTop; LoopY++)
    {
        for (LoopX = nLeft; LoopX <= nRight; LoopX++)
        {
            CSector& sector = CWorld::GetSector(LoopX, LoopY);
            CRepeatSector& rsector = CWorld::GetRepeatSector(LoopX, LoopY);
            InstanceLoadedModelsInSectorList(sector.GetOverlapBuildingPtrList());
            InstanceLoadedModelsInSectorList(rsector.GetOverlapObjectPtrList());
            InstanceLoadedModelsInSectorList(sector.GetOverlapDummyPtrList());
        }
    }
}

void CStreaming::InstanceLoadedModelsInSectorList(CPtrList& list)
{
    CPtrNode* pNode = list.GetHeadPtr();

    while (pNode)
    {
        CEntity* pEntity = (CEntity*)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->IsInCurrentArea() && !pEntity->GetRwObject())
            pEntity->CreateRwObject();
    }
}

bool CStreaming::IsModelComing(int32 index)
{
    if (ms_aInfoForModel[index].GetStatus() <= STRINFO_LOADED || ms_abUnreadable[index])
        return false;
    if (index >= RESOURCE_ID_COL)
        return true;
    for (int32 txd = index < RESOURCE_ID_TXD ? CModelInfo::GetModelInfo(index)->GetTexDictionary() : index - RESOURCE_ID_TXD; txd != -1; txd = CTxdStore::GetParentTxdSlot(txd))
        if (ms_abUnreadable[txd + RESOURCE_ID_TXD])
            return false;
    return true;
}

bool CStreaming::IsObjectInCdImage(int32 index)
{
    uint32 posn, size;
    return ms_aInfoForModel[index].GetCdPosnAndSize(posn, size);
}

void CStreaming::RequestModel(int32 index, int32 flags)
{
    ASSERT_NOT_IN_JOB();
    if (0)
        RequestIpl(index, flags);
    if (ms_aInfoForModel[index].GetStatus() == STRINFO_LOADREQUESTED)
    {
        if ((flags & STRFLAG_PRIORITY_LOAD) && !ms_aInfoForModel[index].IsFlagSet(STRFLAG_PRIORITY_LOAD))
        {
            ms_numPriorityRequests++;
            ms_aInfoForModel[index].SetFlag(STRFLAG_PRIORITY_LOAD);
        }
    }
    else if (ms_aInfoForModel[index].GetStatus() != STRINFO_NOTLOADED)
        flags &= ~STRFLAG_PRIORITY_LOAD;

    ms_aInfoForModel[index].SetFlag(flags);

    if (ms_aInfoForModel[index].GetStatus() == STRINFO_LOADED)
    {
        if (ms_aInfoForModel[index].InList())
        {
            ms_aInfoForModel[index].RemoveFromList();
            if (index >= RESOURCE_ID_TXD || (CModelInfo::GetModelInfo(index)->GetModelType() != MI_TYPE_PED && CModelInfo::GetModelInfo(index)->GetModelType() != MI_TYPE_VEHICLE))
            {
                if (!ms_aInfoForModel[index].IsFlagSet(STRFLAG_DONTDELETE | STRFLAG_MISSION_REQUIRED))
                    ms_aInfoForModel[index].AddToList(ms_pStartLoadedList);
            }
        }
    }
    else if (ms_aInfoForModel[index].GetStatus() != STRINFO_LOADING && ms_aInfoForModel[index].GetStatus() != STRINFO_LOADREQUESTED)
    {
        if (ms_aInfoForModel[index].GetStatus() == STRINFO_NOTLOADED)
        {
            if (index < RESOURCE_ID_TXD)
            {
                CBaseModelInfo* pModelInfo = CModelInfo::GetModelInfo(index);
                RequestTxd(pModelInfo->GetTexDictionary(), flags);
                int32 animFileIndex = pModelInfo->GetAnimFileIndex();
                if (animFileIndex != -1)
                    RequestAnimations(animFileIndex, STRFLAG_FORCE_LOAD);
            }
            else if (index < RESOURCE_ID_COL)
            {
                int32 parent = CTxdStore::GetParentTxdSlot(index - RESOURCE_ID_TXD);
                if (parent != -1)
                    RequestTxd(parent, flags);
            }
            ms_aInfoForModel[index].AddToList(ms_pStartRequestedList);
            ms_numModelsRequested++;
            if (flags & STRFLAG_PRIORITY_LOAD)
                ms_numPriorityRequests++;
        }
        ms_aInfoForModel[index].ClearFlags();
        ms_aInfoForModel[index].SetFlag(flags);
        ms_aInfoForModel[index].SetStatus(STRINFO_LOADREQUESTED);
    }
}

void CStreaming::RemoveModel(int32 index)
{
    ASSERT_NOT_IN_JOB();
    if (ms_aInfoForModel[index].GetStatus() == STRINFO_NOTLOADED)
        return;

    if (ms_aInfoForModel[index].GetStatus() == STRINFO_LOADED)
    {
        if (index < RESOURCE_ID_TXD)
        {
            CBaseModelInfo* pModelInfo = CModelInfo::GetModelInfo(index);
            pModelInfo->DeleteRwObject();
            if (pModelInfo->GetModelType() == MI_TYPE_VEHICLE)
                RemoveCarModel(index);
        }
        else if (index < RESOURCE_ID_COL)
            CTxdStore::RemoveTxd(index - RESOURCE_ID_TXD);
        else if (index < RESOURCE_ID_IPL)
            CColStore::RemoveCol(index - RESOURCE_ID_COL);
        else if (index < RESOURCE_ID_DAT)
            CIplStore::RemoveIpl(index - RESOURCE_ID_IPL);
        else if (index < RESOURCE_ID_IFP)
            ThePaths.UnLoadPathFindData(index - RESOURCE_ID_DAT);
        else if (index < RESOURCE_ID_RRR)
            CAnimManager::RemoveAnimBlock(index - RESOURCE_ID_IFP);

        ms_memoryUsed -= ms_aInfoForModel[index].GetCdSize() * CDSTREAM_SECTOR_SIZE;
    }

    if (ms_aInfoForModel[index].InList())
    {
        if (ms_aInfoForModel[index].GetStatus() == STRINFO_LOADREQUESTED)
        {
            ms_numModelsRequested--;
            if (ms_aInfoForModel[index].IsFlagSet(STRFLAG_PRIORITY_LOAD))
            {
                ms_aInfoForModel[index].ClearFlag(STRFLAG_PRIORITY_LOAD);
                ms_numPriorityRequests--;
            }
        }
        ms_aInfoForModel[index].RemoveFromList();
    }
    else if (ms_aInfoForModel[index].GetStatus() == STRINFO_LOADING)
    {
        for (int32 i = 0; i < NUM_STREAMING_CHANNEL_MODELS; i++)
        {
            if (ms_channel[0].currentLoading[i] == index)
                ms_channel[0].currentLoading[i] = -1;
            if (ms_channel[1].currentLoading[i] == index)
                ms_channel[1].currentLoading[i] = -1;
        }
    }

    ms_aInfoForModel[index].SetStatus(STRINFO_NOTLOADED);
}

void CStreaming::RequestVehicleUpgrade(int32 modelId, int32 flags)
{
    RequestModel(modelId, flags);

    int32 otherModelId = CVehicleModelInfo::GetLinkedUpgradeList().FindOtherUpgrade(modelId);
    if (otherModelId != -1)
        RequestModel(otherModelId, flags);
}

bool CStreaming::HasVehicleUpgradeLoaded(int32 modelId)
{
    bool hasLoaded = HasModelLoaded(modelId);

    if (hasLoaded)
    {
        int32 otherModelId = CVehicleModelInfo::GetLinkedUpgradeList().FindOtherUpgrade(modelId);
        if (otherModelId != -1)
            hasLoaded = HasModelLoaded(otherModelId);
    }
    return hasLoaded;
}

void CStreaming::RequestAgain(int32 index)
{
    RemoveModel(index);
    RequestModel(index, ms_aInfoForModel[index].GetFlags());
}

bool CStreaming::GiveFile(int32 ch, int32 i)
{
    SLoadingFile& loading = s_aLoadingFiles[ch][i];
    const int32 index = ms_channel[ch].currentLoading[i];
    if (loading.bGiven || index == -1 || index >= RESOURCE_ID_IPL)
        return false;

    SStreamedFile& file = loading.file;
    file.pTextures = NULL;
    file.bVehicleTextures = false;
    loading.nTxd = -1;
    loading.nAnimBlock = -1;

    if (index < RESOURCE_ID_TXD)
    {
        CBaseModelInfo* pModelInfo = CModelInfo::GetModelInfo(index);
        const int32 txd = pModelInfo->GetTexDictionary();
        const int32 animBlock = pModelInfo->GetAnimFileIndex();
        const bool bHasTxd = CTxdStore::GetTxd(txd) != NULL;
        const bool bHasAnims = animBlock == -1 || CAnimManager::GetAnimationBlock(animBlock)->m_loaded;
        if (!bHasTxd || !bHasAnims)
        {
            // it waits for those that are on their way
            if ((!bHasTxd && ms_aInfoForModel[txd + RESOURCE_ID_TXD].GetStatus() != STRINFO_LOADING) ||
                (!bHasAnims && ms_aInfoForModel[animBlock + RESOURCE_ID_IFP].GetStatus() != STRINFO_LOADING))
                RequestAgain(index);
            return false;
        }

        const bool bVehicle = pModelInfo->GetModelType() == MI_TYPE_VEHICLE;
        if (pModelInfo->GetRwModelType() == rw::Atomic::ID)
        {
            CAtomicModelInfo* pAtomicModelInfo = pModelInfo->AsAtomicModelInfoPtr();
            file.kind = SStreamedFile::ATOMIC;
            file.bVehicleTextures = pAtomicModelInfo && pAtomicModelInfo->GetIsUpgrade();
        }
        else if (((CClumpModelInfo*)pModelInfo)->GetHasComplexHierarchy())
            file.kind = SStreamedFile::HIERARCHY;
        else
        {
            file.kind = SStreamedFile::CLUMP;
            file.bVehicleTextures = bVehicle;
        }
        file.pTextures = CTxdStore::GetTxd(txd);
        C2dEffect::FindParticleTxd();

        loading.nTxd = txd;
        if (animBlock != -1)
            CAnimManager::AddAnimBlockRef(animBlock);
        loading.nAnimBlock = animBlock;
    }
    else if (index < RESOURCE_ID_COL)
    {
        const int32 txd = index - RESOURCE_ID_TXD;
        const int32 parent = CTxdStore::GetParentTxdSlot(txd);
        if (parent != -1 && !CTxdStore::GetTxd(parent))
        {
            if (ms_aInfoForModel[parent + RESOURCE_ID_TXD].GetStatus() != STRINFO_LOADING)
                RequestAgain(index);
            return false;
        }
        if (!ms_aInfoForModel[index].IsFlagSet(STRFLAG_DONTDELETE | STRFLAG_MISSION_REQUIRED | STRFLAG_FORCE_LOAD) && !IsTxdUsedByRequestedModels(txd))
        {
            RemoveModel(index);
            return false;
        }
        file.kind = SStreamedFile::TXD;
        loading.nTxd = parent;
    }
    else
        file.kind = SStreamedFile::COL;

    if (loading.nTxd != -1)
        CTxdStore::AddRef(loading.nTxd);
    file.pData = (uint8*)&ms_pStreamingBuffer[ch][ms_channel[ch].bufferOffset[i] * CDSTREAM_SECTOR_SIZE];
    file.nSize = ms_aInfoForModel[index].GetCdSize() * CDSTREAM_SECTOR_SIZE;
    file.bCustom = CCustomModelSlots::GetFile(index, file.nSize, file.nCrc);
    loading.bGiven = true;
    CStreamingThread::Give(file);
    return true;
}

static void ReleaseHeld(SLoadingFile& loading)
{
    if (loading.nTxd != -1)
        CTxdStore::RemoveRefWithoutDelete(loading.nTxd);
    if (loading.nAnimBlock != -1)
        CAnimManager::RemoveAnimBlockRefWithoutDelete(loading.nAnimBlock);
    loading.nTxd = -1;
    loading.nAnimBlock = -1;
}

void CStreaming::PutInFile(int32 ch, int32 i)
{
    ZoneScopedN("CStreaming::PutInFile");
    SLoadingFile& loading = s_aLoadingFiles[ch][i];
    SStreamedFile& file = loading.file;
    const int32 index = ms_channel[ch].currentLoading[i];
    loading.bGiven = false;

    // removed since
    if (index == -1)
    {
        ReleaseHeld(loading);
        file.Discard();
        return;
    }

    CBaseModelInfo* pModelInfo = index < RESOURCE_ID_TXD ? CModelInfo::GetModelInfo(index) : NULL;
    const bool bVehicle = pModelInfo && pModelInfo->GetModelType() == MI_TYPE_VEHICLE;
    if (bVehicle && ms_vehiclesLoaded.CountMembers() >= desiredNumVehiclesLoaded && !RemoveLoadedVehicle() &&
        !ms_aInfoForModel[index].IsFlagSet(STRFLAG_DONTDELETE | STRFLAG_MISSION_REQUIRED))
    {
        const int32 txd = loading.nTxd;
        ReleaseHeld(loading);
        file.Discard();
        RemoveModel(index);
        if (CTxdStore::GetNumRefs(txd) == 0)
            RemoveTxd(txd);
        return;
    }

    if (file.bCustom && !file.bRead)
    {
        ReleaseHeld(loading);
        file.Discard();
        ms_channel[ch].currentLoading[i] = -1;
        CCustomModelSlots::OnFileFailed(index, file.szError ? file.szError : "it can't be read");
        return;
    }

    MakeSpaceFor(ms_aInfoForModel[index].GetCdSize() * CDSTREAM_SECTOR_SIZE);

    bool rt = file.bRead;
    if (index < RESOURCE_ID_TXD)
    {
        if (rt)
        {
            if (file.bCustom && file.collision && !pModelInfo->DoesItOwnTheColModel())
            {
                // it stays when the model goes, what stands there still collides
                if (CPools::GetColModelPool().GetNoOfFreeSpaces() > 0)
                {
                    CColModel* pColModel = new CColModel;
                    pColModel->Take(*file.collision);
                    pModelInfo->SetColModel(pColModel, true);
                }
            }
            if (bVehicle && file.collision)
            {
                CColModel* pColModel = new CColModel;
                pColModel->Take(*file.collision);
                pModelInfo->SetColModel(pColModel, true);
                ((CClumpModelInfo*)pModelInfo)->SetCollisionWasStreamedWithModel(true);
            }
            if (file.kind == SStreamedFile::ATOMIC)
                rt = CFileLoader::SetModelAtomics(file.pClump, index);
            else
                CFileLoader::SetModelClump(file.pClump, index);
            file.pClump = NULL;
        }
        ms_abUnreadable[index] = !rt;
        if (!rt)
            CFileMgr::LogError("streaming: model %d couldn't be read", index);
        else if (bVehicle)
            rt = AddToLoadedVehiclesList(index);
    }
    else if (index < RESOURCE_ID_COL)
    {
        if (rt)
            CTxdStore::SetTxd(index - RESOURCE_ID_TXD, file.pTxd);
        file.pTxd = NULL;
        ms_abUnreadable[index] = !rt;
        if (!rt)
            CFileMgr::LogError("streaming: txd %d couldn't be read", index - RESOURCE_ID_TXD);
    }
    else
        CColStore::LoadCol(index - RESOURCE_ID_COL, file.aCols);

    ReleaseHeld(loading);
    file.Discard();
    if (rt)
        FinishLoading(index);
    else
        RequestAgain(index);
    ms_channel[ch].currentLoading[i] = -1;
}

// size is the sector count; the byte length is size * CDSTREAM_SECTOR_SIZE
bool CStreaming::ConvertBufferToObject(char* pBuffer, int32 index)
{
    const int32 size = ms_aInfoForModel[index].GetCdSize() * CDSTREAM_SECTOR_SIZE;

    if (index < RESOURCE_ID_DAT)
    {
        if (!CIplStore::LoadIpl(index - RESOURCE_ID_IPL, (uint8*)pBuffer, size))
        {
            CFileMgr::LogError("streaming: ipl %d couldn't be read", index - RESOURCE_ID_IPL);
            RequestAgain(index);
            return false;
        }
    }
    else if (index < RESOURCE_ID_RRR)
    {
        if (index >= RESOURCE_ID_IFP && !ms_aInfoForModel[index].IsFlagSet(STRFLAG_DONTDELETE | STRFLAG_MISSION_REQUIRED | STRFLAG_FORCE_LOAD) &&
            !AreAnimsUsedByRequestedModels(index - RESOURCE_ID_IFP))
        {
            RemoveModel(index);
            return false;
        }

        rw::StreamMemory stream;
        stream.open((uint8*)pBuffer, size);
        if (index < RESOURCE_ID_IFP)
            ThePaths.LoadPathFindData(&stream, index - RESOURCE_ID_DAT);
        else
        {
            CAnimManager::LoadAnimFile(&stream, true, NULL);
            CAnimManager::CreateAnimAssocGroups();
        }
        stream.close();
    }

    FinishLoading(index);
    return true;
}

void CStreaming::FinishLoading(int32 index)
{
    CStreamingInfo* pHasLoaded = &ms_aInfoForModel[index];

    if (index < RESOURCE_ID_TXD)
    {
        CBaseModelInfo* pModelInfo = CModelInfo::GetModelInfo(index);
        if (pModelInfo->GetModelType() != MI_TYPE_VEHICLE && pModelInfo->GetModelType() != MI_TYPE_PED)
        {
            CAtomicModelInfo* pAtomicModelInfo = pModelInfo->AsAtomicModelInfoPtr();
            if (pAtomicModelInfo)
            {
                if (pHasLoaded->GetFlags() & (STRFLAG_LOADSCENE | STRFLAG_MISSION_REQUIRED))
                    pAtomicModelInfo->SetAlpha(255);
                else
                    pAtomicModelInfo->SetAlpha(0);
            }
            if (!pHasLoaded->IsFlagSet(STRFLAG_DONTDELETE | STRFLAG_MISSION_REQUIRED))
                pHasLoaded->AddToList(ms_pStartLoadedList);
        }
    }
    else if (index < RESOURCE_ID_COL || (index >= RESOURCE_ID_IFP && index < RESOURCE_ID_RRR) || index >= RESOURCE_ID_SCM)
    {
        if (!pHasLoaded->IsFlagSet(STRFLAG_DONTDELETE | STRFLAG_MISSION_REQUIRED))
            pHasLoaded->AddToList(ms_pStartLoadedList);
    }

    pHasLoaded->SetStatus(STRINFO_LOADED);
    ms_debugStats.numBytesLoaded += pHasLoaded->GetCdSize() * CDSTREAM_SECTOR_SIZE;
    ms_memoryUsed += pHasLoaded->GetCdSize() * CDSTREAM_SECTOR_SIZE;
}

static int32 GetCdChannel(int32 ch, int32 read)
{
    return ch * NUM_STREAMING_CHANNEL_MODELS + read;
}

void CStreaming::ReadChannel(int32 ch)
{
    ms_channel[ch].readSinceNs = SDL_GetTicksNS();
    ms_channel[ch].bSlow = false;
    ms_channel[ch].error = 0;
    for (int32 i = 0; i < ms_channel[ch].numReads; i++)
    {
        const auto& read = ms_channel[ch].reads[i];
        CdStream::Read(GetCdChannel(ch, i), &ms_pStreamingBuffer[ch][read.bufferOffset * CDSTREAM_SECTOR_SIZE], read.posn, read.size);
    }
}

void CStreaming::SyncChannel(int32 ch)
{
    for (int32 i = 0; i < ms_channel[ch].numReads; i++)
        CdStream::Sync(GetCdChannel(ch, i));
}

// CdStream::GetStatus's for all its pieces, an error once they've ended
int32 CStreaming::GetChannelStatus(int32 ch)
{
    int32 coming = 0;
    for (int32 i = 0; i < ms_channel[ch].numReads; i++)
    {
        const int32 status = CdStream::GetStatus(GetCdChannel(ch, i));
        if (status == CDSTREAM_STATUS_READING || status == CDSTREAM_STATUS_QUEUED)
            coming = status;
        else if (status)
            ms_channel[ch].error = status;
    }
    if (coming)
        return coming;
    const int32 error = ms_channel[ch].error;
    ms_channel[ch].error = 0;
    return error;
}

bool CStreaming::ProcessLoadingChannel(int32 ch, uint64 nUntilNs)
{
    bool bProgress = false;
    if (ms_channel[ch].status != STATUS_CONVERTING)
    {
        const int32 status = GetChannelStatus(ch);
        if (status == CDSTREAM_STATUS_READING || status == CDSTREAM_STATUS_QUEUED)
        {
            if (!ms_channel[ch].bSlow && SDL_GetTicksNS() - ms_channel[ch].readSinceNs > SLOW_READ_NS)
            {
                ms_channel[ch].bSlow = true;
                s_nMostReads = MAX(s_nMostReads / 2, 1);
            }
            return false;
        }
        if (status != 0)
        {
            ms_channel[ch].error = status;
            ms_channel[ch].status = STATUS_ERROR;
            if (ms_channelError != -1)
                return false;
            ms_channelError = ch;
            CFileMgr::LogError("streaming: an image read failed, trying again (image %d, sector %u and %d more)", ms_channel[ch].reads[0].posn >> CDSTREAM_IMAGE_SHIFT,
                               ms_channel[ch].reads[0].posn & CDSTREAM_SECTOR_MASK, ms_channel[ch].numReads - 1);
            RetryLoadFile(ch);
            return true;
        }
        if (!ms_channel[ch].bSlow)
            s_nMostReads = MIN(s_nMostReads + 1, NUM_STREAMING_CHANNEL_MODELS);
        ms_channel[ch].status = STATUS_CONVERTING;
        bProgress = true;
    }

    if (ConvertChannel(ch, nUntilNs))
        bProgress = true;
    if (bProgress)
        ms_numReads++;
    return bProgress;
}

bool CStreaming::ConvertChannel(int32 ch, uint64 nUntilNs)
{
    const bool bTillDone = nUntilNs == TILL_DONE;
    auto& aIndices = ms_channel[ch].currentLoading;
    auto& aFiles = s_aLoadingFiles[ch];
    bool bAnyDone = false;
    bool bAgain;
    int32 i;

    do
    {
        bAgain = false;
        for (i = 0; i < NUM_STREAMING_CHANNEL_MODELS; i++)
            GiveFile(ch, i);

        for (i = 0; i < NUM_STREAMING_CHANNEL_MODELS; i++)
        {
            const bool bGiven = aFiles[i].bGiven;
            // or one that still waits for what it needs
            if (!bGiven && (aIndices[i] == -1 || aIndices[i] < RESOURCE_ID_IPL))
                continue;
            if (bGiven && bTillDone)
                CStreamingThread::Wait(aFiles[i].file);
            else if (bGiven && !CStreamingThread::IsDone(aFiles[i].file))
                continue;
            if (bAnyDone && SDL_GetTicksNS() >= nUntilNs)
                return true;

            if (bGiven)
                PutInFile(ch, i);
            else
            {
                if (aIndices[i] >= RESOURCE_ID_DAT)
                    MakeSpaceFor(ms_aInfoForModel[aIndices[i]].GetCdSize() * CDSTREAM_SECTOR_SIZE);
                ConvertBufferToObject(&ms_pStreamingBuffer[ch][ms_channel[ch].bufferOffset[i] * CDSTREAM_SECTOR_SIZE], aIndices[i]);
                aIndices[i] = -1;
            }
            bAnyDone = true;
            // others may have waited for it
            bAgain = true;
        }
    }
    while (bAgain);

    // what they wait for is in the other channel
    for (i = 0; bTillDone && i < NUM_STREAMING_CHANNEL_MODELS; i++)
        if (aIndices[i] != -1)
            RequestAgain(aIndices[i]);

    for (i = 0; i < NUM_STREAMING_CHANNEL_MODELS; i++)
        if (aIndices[i] != -1 || aFiles[i].bGiven)
            return bAnyDone;

    ms_channel[ch].status = STATUS_IDLE;
    ms_bLoadingBigModel = false;
    return true;
}

// a requested file no image has: a txd is loaded empty so its models still show, the rest are dropped.
// true if it's loaded now
bool CStreaming::HandleMissingFile(int32 index)
{
    // a server's is told of when it fails
    const bool bCustom = CCustomModelSlots::IsCustom(index);
    if (index < RESOURCE_ID_TXD)
    {
        const char* pName = CModelInfo::GetModelInfo(index)->GetModelName();
        if (!bCustom)
            CFileMgr::LogError("streaming: no dff \"%s\" for model %d", pName ? pName : "?", index);
    }
    else if (index < RESOURCE_ID_COL)
    {
        int32 txd = index - RESOURCE_ID_TXD;
        int32 parent = CTxdStore::GetParentTxdSlot(txd);
        if (parent != -1 && !CTxdStore::GetTxd(parent))
            return false;

        if (!bCustom)
            CFileMgr::LogError("streaming: no txd \"%s\", its models have no textures", CTxdStore::GetTxdName(txd));
        uint32 flags = ms_aInfoForModel[index].GetFlags();
        RemoveModel(index);
        CTxdStore::CreateEmpty(txd);
        ms_aInfoForModel[index].SetStatus(STRINFO_LOADED);
        if (!(flags & (STRFLAG_DONTDELETE | STRFLAG_MISSION_REQUIRED)))
            ms_aInfoForModel[index].AddToList(ms_pStartLoadedList);
        return true;
    }
    else if (index < RESOURCE_ID_IPL)
        CFileMgr::LogError("streaming: no col %d", index - RESOURCE_ID_COL);
    else if (index < RESOURCE_ID_DAT)
        CFileMgr::LogError("streaming: no ipl %d", index - RESOURCE_ID_IPL);
    else if (index < RESOURCE_ID_IFP)
        CFileMgr::LogError("streaming: no nodes%d.dat", index - RESOURCE_ID_DAT);
    else if (index < RESOURCE_ID_RRR)
        CFileMgr::LogError("streaming: no ifp \"%.*s\"", ANIM_BLOCK_NAME_LENGTH, CAnimManager::GetAnimationBlock(index - RESOURCE_ID_IFP)->m_name);
    else
        CFileMgr::LogError("streaming: no file for resource %d", index);

    RemoveModel(index);
    return false;
}

int32 CStreaming::GetNextFileOnCd(int32 cdPosn, bool bUsePriority)
{
    CStreamingInfo *pRequest, *pNextRequest;
    uint32 nextPosnOnCd = (uint32)-1;
    uint32 firstPosnOnCd = (uint32)-1;
    int32 firstOnCdIndex = -1;
    int32 nextOnCdIndex = -1;
    int32 index;
    uint32 posn;

    pRequest = ms_pStartRequestedList->GetNext();
    while (pRequest != ms_pEndRequestedList)
    {
        index = (int32)(pRequest - ms_aInfoForModel);
        pNextRequest = pRequest->GetNext();

        if (bUsePriority && ms_numPriorityRequests != 0 && !pRequest->IsFlagSet(STRFLAG_PRIORITY_LOAD))
        {
            pRequest = pNextRequest;
            continue;
        }

        if (index < RESOURCE_ID_TXD)
        {
            CBaseModelInfo* pModelInfo = CModelInfo::GetModelInfo(index);
            int32 txd = pModelInfo->GetTexDictionary();
            int32 status = ms_aInfoForModel[txd + RESOURCE_ID_TXD].GetStatus();
            if (status != STRINFO_LOADED && status != STRINFO_LOADING)
            {
                pRequest = pNextRequest;
                RequestModel(txd + RESOURCE_ID_TXD, ms_aInfoForModel[index].GetFlags());
                continue;
            }
            int32 animIndex = pModelInfo->GetAnimFileIndex();
            if (animIndex != -1)
            {
                animIndex += RESOURCE_ID_IFP;
                status = ms_aInfoForModel[animIndex].GetStatus();
                if (status != STRINFO_LOADED && status != STRINFO_LOADING)
                {
                    pRequest = pNextRequest;
                    RequestModel(animIndex, STRFLAG_FORCE_LOAD);
                    continue;
                }
            }
        }
        else if (index < RESOURCE_ID_COL)
        {
            int32 parentTxd = CTxdStore::GetParentTxdSlot(index - RESOURCE_ID_TXD);
            if (parentTxd != -1)
            {
                parentTxd += RESOURCE_ID_TXD;
                int32 status = ms_aInfoForModel[parentTxd].GetStatus();
                if (status != STRINFO_LOADED && status != STRINFO_LOADING)
                {
                    pRequest = pNextRequest;
                    RequestModel(parentTxd, STRFLAG_FORCE_LOAD);
                    continue;
                }
            }
        }
        else if (index >= RESOURCE_ID_IFP && index < RESOURCE_ID_RRR)
        {
            // model 7: its anims wait for it
            if (ms_aInfoForModel[7].GetStatus() != STRINFO_LOADED)
            {
                pRequest = pNextRequest;
                continue;
            }
        }

        // fix: the original read a missing file from an uninitialised place and size
        if (!IsObjectInCdImage(index))
        {
            // the models waiting for the txd may be behind already
            pRequest = HandleMissingFile(index) ? ms_pStartRequestedList->GetNext() : pNextRequest;
            continue;
        }

        posn = ms_aInfoForModel[index].GetCdPosn();
        if (posn < firstPosnOnCd)
        {
            firstPosnOnCd = posn;
            firstOnCdIndex = index;
        }
        if (posn < nextPosnOnCd && posn >= (uint32)cdPosn)
        {
            nextPosnOnCd = posn;
            nextOnCdIndex = index;
        }
        pRequest = pNextRequest;
    }

    if (nextOnCdIndex == -1)
        nextOnCdIndex = firstOnCdIndex;

    if (nextOnCdIndex == -1 && ms_numPriorityRequests != 0)
    {
        ms_numPriorityRequests = 0;
        nextOnCdIndex = GetNextFileOnCd(cdPosn, false);
    }

    return nextOnCdIndex;
}

int32 CStreaming::GetNextNeededFile(int32 cdPosn)
{
    int32 index = GetNextFileOnCd(cdPosn, true);
    while (index != -1 && !ms_aInfoForModel[index].IsFlagSet(STRFLAG_DONTDELETE | STRFLAG_MISSION_REQUIRED | STRFLAG_FORCE_LOAD) &&
           (index >= RESOURCE_ID_TXD && index < RESOURCE_ID_COL && !IsTxdUsedByRequestedModels(index - RESOURCE_ID_TXD) ||
            index >= RESOURCE_ID_IFP && index < RESOURCE_ID_RRR && !AreAnimsUsedByRequestedModels(index - RESOURCE_ID_IFP)))
    {
        uint32 posn, size;
        RemoveModel(index);
        ms_aInfoForModel[index].GetCdPosnAndSize(posn, size);
        index = GetNextFileOnCd(posn + size, true);
    }
    return index;
}

void CStreaming::RequestModelStream(int32 ch)
{
    CStreamingInfo* pToLoad;
    uint32 posn, size;
    int32 index;
    int32 totalSize = 0;
    int32 i;
    int32 cdPosn = CdStream::GetLastPosn();
    bool bIsLoadingPed = false;
    bool bIsLoadingLargeFile = false;
    int32 numReads = 0;
    uint32 nextPosn = 0;

    index = GetNextNeededFile(cdPosn);
    if (index == -1)
        return;

    ms_aInfoForModel[index].GetCdPosnAndSize(posn, size);

    if (size > (uint32)ms_streamingBufferSize)
    {
        if (ch == 1 || ms_channel[1].status != STATUS_IDLE)
            return;
        ms_bLoadingBigModel = true;
    }

    // those that are waited for don't wait for others
    const bool bPriority = ms_aInfoForModel[index].IsFlagSet(STRFLAG_PRIORITY_LOAD);

    for (i = 0; i < NUM_STREAMING_CHANNEL_MODELS && index != -1; i++)
    {
        if (ms_aInfoForModel[index].GetStatus() != STRINFO_LOADREQUESTED)
            break;

        ms_aInfoForModel[index].GetCdPosnAndSize(posn, size);

        if (ms_numPriorityRequests != 0 && !ms_aInfoForModel[index].IsFlagSet(STRFLAG_PRIORITY_LOAD))
            break;

        if (index < RESOURCE_ID_TXD)
        {
            CBaseModelInfo* pModelInfo = CModelInfo::GetModelInfo(index);
            if (bIsLoadingPed && pModelInfo->GetModelType() == MI_TYPE_PED)
                break;
            if (bIsLoadingLargeFile && pModelInfo->GetModelType() == MI_TYPE_VEHICLE)
                break;

            int32 txd = pModelInfo->GetTexDictionary() + RESOURCE_ID_TXD;
            if (ms_aInfoForModel[txd].GetStatus() != STRINFO_LOADED && ms_aInfoForModel[txd].GetStatus() != STRINFO_LOADING)
                break;

            int32 animIndex = pModelInfo->GetAnimFileIndex();
            if (animIndex != -1)
            {
                animIndex += RESOURCE_ID_IFP;
                if (ms_aInfoForModel[animIndex].GetStatus() != STRINFO_LOADED && ms_aInfoForModel[animIndex].GetStatus() != STRINFO_LOADING)
                    break;
            }
        }
        else if (index >= RESOURCE_ID_IFP && index < RESOURCE_ID_RRR)
        {
            if (ms_aInfoForModel[7].GetStatus() != STRINFO_LOADED)
                break;
        }
        else if (bIsLoadingLargeFile && size > 200)
            break;

        ms_channel[ch].currentLoading[i] = index;
        ms_channel[ch].bufferOffset[i] = totalSize;

        totalSize += size;

        if (totalSize > ms_streamingBufferSize && i > 0)
        {
            totalSize -= size;
            break;
        }

        auto& reads = ms_channel[ch].reads;
        if (numReads && posn == nextPosn)
            reads[numReads - 1].size += size;
        else
            reads[numReads++] = {posn, size, (uint32)(totalSize - size)};
        nextPosn = posn + size;

        if (index < RESOURCE_ID_TXD)
        {
            if (CModelInfo::GetModelInfo(index)->GetModelType() == MI_TYPE_PED)
                bIsLoadingPed = true;
            if (CModelInfo::GetModelInfo(index)->GetModelType() == MI_TYPE_VEHICLE)
                bIsLoadingLargeFile = true;
        }
        else
        {
            if (size > 200)
                bIsLoadingLargeFile = true;
        }

        pToLoad = &ms_aInfoForModel[index];
        pToLoad->SetStatus(STRINFO_LOADING);
        pToLoad->RemoveFromList();
        ms_numModelsRequested--;
        if (ms_aInfoForModel[index].IsFlagSet(STRFLAG_PRIORITY_LOAD))
        {
            pToLoad->ClearFlag(STRFLAG_PRIORITY_LOAD);
            ms_numPriorityRequests--;
        }

        index = ms_aInfoForModel[index].GetNextModelOnCd();
        if (index != -1 && ms_aInfoForModel[index].GetStatus() == STRINFO_LOADREQUESTED)
            continue;
        index = numReads < s_nMostReads && (!bPriority || ms_numPriorityRequests != 0) ? GetNextNeededFile(nextPosn) : -1;
    }

    for (; i < NUM_STREAMING_CHANNEL_MODELS; i++)
        ms_channel[ch].currentLoading[i] = -1;

    ms_channel[ch].numReads = numReads;
    ReadChannel(ch);

    ms_channel[ch].status = STATUS_LOADING;
    ms_channel[ch].loadTime = 0;
    ms_channel[ch].attempts = 0;

    if (gbForceLayerRead)
        gbForceLayerRead = false;
}

bool CStreaming::HasFrameTime(uint64 nMoreNs)
{
    return s_nFrameLoadNs < FRAME_LOAD_NS + nMoreNs;
}

void CStreaming::AddFrameTime(uint64 nNs)
{
    s_nFrameLoadNs += nNs;
}

bool CStreaming::LoadRequestedModels(uint64 nMostNs)
{
    ZoneScopedN("CStreaming::LoadRequestedModels");
    const uint64 nStartNs = SDL_GetTicksNS();
    int32& ch = s_nCurrentChannel;
    bool bRead = false;

    if (ms_bLoadingBigModel)
        ch = 0;

    if (ms_channel[ch].status != STATUS_IDLE)
        bRead = ProcessLoadingChannel(ch, nStartNs + (nMostNs > s_nFrameLoadNs ? nMostNs - s_nFrameLoadNs : 0));

    if (!ms_bLoadingBigModel)
    {
        if (ms_channel[1 - ch].status == STATUS_IDLE)
            RequestModelStream(1 - ch);
        if (ms_channel[ch].status == STATUS_IDLE && !ms_bLoadingBigModel)
            RequestModelStream(ch);
    }

    // one that waits for the disk or the thread doesn't keep the other
    ch = 1 - ch;
    AddFrameTime(SDL_GetTicksNS() - nStartNs);
    return bRead;
}

void CStreaming::WaitForChannel(int32 ch, uint64 nMostNs)
{
    if (s_nFrameLoadNs >= nMostNs)
        return;
    const uint64 nStartNs = SDL_GetTicksNS();
    const uint64 nUntilNs = nStartNs + nMostNs - s_nFrameLoadNs;
    if (ms_channel[ch].status == STATUS_LOADING)
    {
        for (int32 i = 0; i < ms_channel[ch].numReads; i++)
            if (!CdStream::SyncFor(GetCdChannel(ch, i), nUntilNs))
                break;
    }
    else if (ms_channel[ch].status == STATUS_CONVERTING)
    {
        for (const SLoadingFile& loading : s_aLoadingFiles[ch])
        {
            if (loading.bGiven)
            {
                CStreamingThread::WaitFor(loading.file, nUntilNs);
                break;
            }
        }
    }
    AddFrameTime(SDL_GetTicksNS() - nStartNs);
}

void CStreaming::LoadAllRequestedModels(bool bPriorityRequestsOnly)
{
    ASSERT_NOT_IN_JOB();
    static bool bInsideLoadAll;
    int32& ch = s_nCurrentChannel;
    int32 numRequests;

    if (bInsideLoadAll)
        return;

    bInsideLoadAll = true;

    FlushChannels();

    numRequests = MAX(10, 2 * ms_numModelsRequested);

    while ((ms_pEndRequestedList->GetPrev() != ms_pStartRequestedList || ms_channel[0].status != STATUS_IDLE || ms_channel[1].status != STATUS_IDLE) && numRequests > 0)
    {
        if (ms_bLoadingBigModel)
            ch = 0;

        if (ms_channel[ch].status != STATUS_IDLE)
        {
            SyncChannel(ch);
            ms_channel[ch].loadTime = 100;
        }

        if (ms_channel[ch].status == STATUS_LOADING || ms_channel[ch].status == STATUS_CONVERTING)
            ProcessLoadingChannel(ch);

        if (bPriorityRequestsOnly && ms_numPriorityRequests == 0)
            break;

        if (!ms_bLoadingBigModel)
        {
            if (ms_channel[1 - ch].status == STATUS_IDLE)
                RequestModelStream(1 - ch);
            if (ms_channel[ch].status == STATUS_IDLE && !ms_bLoadingBigModel)
                RequestModelStream(ch);
        }

        if (ms_channel[0].status == STATUS_IDLE && ms_channel[1].status == STATUS_IDLE)
            break;

        ch = 1 - ch;
        numRequests--;
    }

    FlushChannels();
    bInsideLoadAll = false;
}

void CStreaming::SetLoadVehiclesInLoadScene(bool bLoad)
{
    bLoadVehiclesWhenLoadingScene = bLoad;
}

void CStreaming::FlushChannels()
{
    const int32 aChannels[NUM_STREAMING_CHANNELS] = {s_nCurrentChannel, 1 - s_nCurrentChannel};
    for (int32 ch : aChannels)
    {
        if (ms_channel[ch].status == STATUS_LOADING)
        {
            SyncChannel(ch);
            ms_channel[ch].loadTime = 100;
        }
        if (ms_channel[ch].status == STATUS_LOADING || ms_channel[ch].status == STATUS_CONVERTING)
            ProcessLoadingChannel(ch);
    }
}

void CStreaming::FlushRequestList()
{
    CStreamingInfo* pRequest;
    CStreamingInfo* pNextRequest;

    pRequest = ms_pStartRequestedList->GetNext();
    while (pRequest != ms_pEndRequestedList)
    {
        pNextRequest = pRequest->GetNext();
        RemoveModel((int32)(pRequest - ms_aInfoForModel));
        pRequest = pNextRequest;
    }
    FlushChannels();
}

void CStreaming::LoadScene(const CVector& posn)
{
    bLoadingScene = true;

    CStreamingInfo *pToDelete, *pPrev;
    int32 index;

    pToDelete = ms_pEndRequestedList->GetPrev();
    while (pToDelete != ms_pStartRequestedList)
    {
        index = (int32)(pToDelete - ms_aInfoForModel);
        pPrev = pToDelete->GetPrev();
        if (!pToDelete->IsFlagSet(STRFLAG_DONTDELETE | STRFLAG_MISSION_REQUIRED | STRFLAG_FORCE_LOAD | STRFLAG_PRIORITY_LOAD | STRFLAG_LOADSCENE))
            RemoveModel(index);
        pToDelete = pPrev;
    }

    CRenderer::SetIsLoadingPriority(false);
    DeleteAllRwObjects();
    RequestBigBuildings(posn);
    CIplStore::LoadIpls(posn, true);
    LoadAllRequestedModels(false);
    AddModelsToRequestList(posn, STRFLAG_LOADSCENE);
    CRadar::StreamRadarSections(posn);
    ThePaths.LoadSceneForPathNodes(posn);
    // sa-mp: no cop models kept, no cops spawn

    LoadAllRequestedModels(false);
    InstanceLoadedModels(posn);
    ClearFlagForAll(STRFLAG_LOADSCENE);
    bLoadingScene = false;

    if (CWorld::Players[0].pPed)
        CWorld::ManageAllObjectsAndDummies();
}

void CStreaming::ClearFlagForAll(uint32 flag)
{
    for (int32 i = 0; i < NUM_RESOURCE_IDS; i++)
        ms_aInfoForModel[i].ClearFlag(flag);
}

void CStreaming::LoadSceneCollision(const CVector& posn)
{
    CColStore::LoadCollision(posn, true);
    CIplStore::LoadIpls(posn, true);
    LoadAllRequestedModels(false);
}

void CStreaming::DeleteAllRwObjects()
{
    // sa-mp: no-op, deleting every rw object would drop the server's objects
}

void CStreaming::RequestBigBuildings(const CVector& posn)
{
    int32 i;

    CBuildingPool& pool = CPools::GetBuildingPool();
    CEntity* pEntity;
    i = pool.GetSize();
    float farPlane = TheCamera.m_pRwCamera->farPlane;

    while (i--)
    {
        pEntity = pool.GetSlot(i);
        if (pEntity && pEntity->m_nFlags.bIsBIGBuilding)
        {
            if (CRenderer::ShouldModelBeStreamed(pEntity, posn, farPlane))
                RequestModel(pEntity->GetModelIndex(), 0);
        }
    }
}

void CStreaming::RemoveBuildingsNotInArea(int32 area)
{
    int32 i;
    CBuildingPool& pool = CPools::GetBuildingPool();
    CEntity* pEntity;

    for (i = pool.GetSize(); i--;)
    {
        pEntity = pool.GetSlot(i);
        if (pEntity && pEntity->GetRwObject())
        {
            if (!pEntity->IsInArea(area) && !pEntity->m_nFlags.bIsBIGBuilding && !pEntity->m_nFlags.bImBeingRendered)
            {
                pEntity->DeleteRwObject();
            }
        }
    }

    CObjectPool& pool3 = CPools::GetObjectPool();
    CObject* pObject;

    for (i = pool3.GetSize(); i--;)
    {
        pObject = pool3.GetSlot(i);
        if (pObject && pObject->GetRwObject())
        {
            if (!pObject->IsInArea(area) && !pObject->m_nFlags.bImBeingRendered && pObject->ObjectCreatedBy == RANDOM_OBJECT)
            {
                pObject->DeleteRwObject();
            }
        }
    }

    CDummyPool& pool4 = CPools::GetDummyPool();

    for (i = pool4.GetSize(); i--;)
    {
        pEntity = pool4.GetSlot(i);
        if (pEntity && pEntity->GetRwObject())
        {
            if (!pEntity->IsInArea(area) && !pEntity->m_nFlags.bImBeingRendered)
            {
                pEntity->DeleteRwObject();
            }
        }
    }
}

void CStreaming::RemoveAllUnusedModels()
{
    for (int32 i = 0; i < 50; i++)
        RemoveLoadedVehicle();

    for (int32 i = 1000; i < RESOURCE_ID_TXD; i++)
    {
        if (ms_aInfoForModel[i].GetStatus() == STRINFO_LOADED && CModelInfo::GetModelInfo(i)->GetNumRefs() == 0)
        {
            RemoveModel(i);
            ms_aInfoForModel[i].ClearFlags();
        }
    }
}

void CStreaming::MakeSpaceFor(int32 bytes)
{
    while ((uint32)ms_memoryUsed >= ms_memoryAvailable - bytes)
    {
        if (!RemoveLeastUsedModel(STRFLAG_LOADSCENE))
        {
            DeleteRwObjectsBehindCamera(ms_memoryAvailable - bytes);
            return;
        }
    }
}

CLink<CEntity*>* CStreaming::AddEntity(CEntity* pEntity)
{
    if (pEntity->GetIsTypePed() || pEntity->GetIsTypeVehicle())
        return NULL;

    CLink<CEntity*>* pLink = ms_rwObjectInstances.Insert(pEntity);
    // sa-mp: an object never evicts another entity's rw object when the instance list is full
    if (pLink == NULL && pEntity->GetIsTypeObject() && pNetGame)
        return NULL;
    if (pLink == NULL)
    {
        CLink<CEntity*>* pLastLink = ms_rwObjectInstances.GetLast()->GetPrevious();
        while (pLastLink != ms_rwObjectInstances.GetFirst())
        {
            if (!pLastLink->item->m_nFlags.bImBeingRendered && !pLastLink->item->m_nFlags.bStreamingDontDelete)
            {
                pLastLink->item->DeleteRwObject();
                ms_debugStats.numRwObjectsEvicted++;
                break;
            }
            pLastLink = pLastLink->GetPrevious();
        }
        pLink = ms_rwObjectInstances.Insert(pEntity);
    }
    if (pLink)
    {
        ms_debugStats.numRwObjects++;
        ms_debugStats.numRwObjectsAdded++;
    }
    return pLink;
}

void CStreaming::StartRenderEntities()
{
    ZoneScopedN("CStreaming::StartRenderEntities");
    pCurrentRenderLink = ms_rwObjectInstances.GetFirst();
}

static std::vector<CLink<CEntity*>*> s_apPartLinks[NUM_SCENE_PART_JOBS];

void CStreaming::RenderEntitiesOfParts()
{
    for (std::vector<CLink<CEntity*>*>& links : s_apPartLinks)
    {
        for (CLink<CEntity*>* pLink : links)
            RenderEntity(pLink);
        links.clear();
    }
}

void CStreaming::RenderEntity(CLink<CEntity*>* pLink)
{
    if (rw::vk::inPart())
    {
        s_apPartLinks[GetScenePartJob()].push_back(pLink);
        return;
    }
    if (pLink && pLink != pCurrentRenderLink)
    {
        pLink->Remove();
        pCurrentRenderLink->Insert(pLink);
        pCurrentRenderLink = pLink;
    }
}

void CStreaming::RemoveEntity(CLink<CEntity*>* pLink)
{
    if (pLink)
    {
        if (pLink == pCurrentRenderLink)
            pCurrentRenderLink = pCurrentRenderLink->GetPrevious();
        ms_rwObjectInstances.Remove(pLink);
        ms_debugStats.numRwObjects--;
        ms_debugStats.numRwObjectsRemoved++;
    }
}

bool CStreaming::DeleteLeastUsedEntityRwObject(bool bVisibleOnly, uint32 ignoreFlags)
{
    CLink<CEntity*>* pLastLink = ms_rwObjectInstances.GetLast()->GetPrevious();
    CPlayerPed* pPlayerPed = FindPlayerPed();
    float farPlane = TheCamera.m_pRwCamera->farPlane;

    while (pLastLink != ms_rwObjectInstances.GetFirst())
    {
        CEntity* pEntity = pLastLink->item;
        pLastLink = pLastLink->GetPrevious();

        if (!pEntity->m_nFlags.bImBeingRendered && !pEntity->m_nFlags.bStreamingDontDelete)
        {
            int32 index = pEntity->GetModelIndex();
            float lodDist = CModelInfo::GetModelInfo(index)->GetLodDistance();
            if (pEntity->m_nFlags.bIsBIGBuilding)
                lodDist *= CRenderer::GetLowLodDistanceScale();

            CVector distV;
            CEntity* pLod = pEntity->GetLod();
            if (pLod)
                distV = pLod->GetPosition();
            else
                distV = pEntity->GetPosition();
            distV -= TheCamera.GetPosition();

            float dist = distV.Magnitude();

            pLod = pEntity;
            while (pLod->m_pLod)
                pLod = pLod->m_pLod;

            if (bLoadingScene || (bVisibleOnly && !pLod->GetIsOnScreen()) || !pEntity->IsInCurrentArea() || dist > lodDist + 50.0f || dist > farPlane + pEntity->GetBoundRadius())
            {
                if (ms_aInfoForModel[index].InList() && !ms_aInfoForModel[index].IsFlagSet(ignoreFlags))
                {
                    if (pPlayerPed == NULL || pPlayerPed->m_nPedFlags.bInVehicle || pPlayerPed->m_pEntityStandingOn != pEntity)
                    {
                        pEntity->DeleteRwObject();
                        if (CModelInfo::GetModelInfo(index)->GetNumRefs() == 0)
                        {
                            RemoveModel(index);
                            return true;
                        }
                    }
                }
            }
        }
    }

    return false;
}

// the second pass's bounds are nStart (the near end) and nEnd (the far end), walked from nEnd back
void CStreaming::DeleteRwObjectsBehindCamera(int32 memory)
{
    float dirY, dirX;
    int32 i, j;
    int32 posnSectorX, posnSectorY;
    int32 nLeft, nBottom, nRight, nTop;
    int32 nStart, nEnd;
    int32 direction;

    if (ms_memoryUsed < memory)
        return;

    posnSectorX = SECTOR_FROM_COORD(TheCamera.GetPosition().x);
    posnSectorY = SECTOR_FROM_COORD(TheCamera.GetPosition().y);

    dirX = TheCamera.GetMatrix().xy;
    dirY = TheCamera.GetMatrix().yy;

    if (CMaths::Abs(dirX) > CMaths::Abs(dirY))
    {
        nBottom = posnSectorY - 10 > 0 ? posnSectorY - 10 : 0;
        nTop = posnSectorY + 10 < NUM_SECTORS_Y - 1 ? posnSectorY + 10 : NUM_SECTORS_Y - 1;

        if (dirX > 0.0f)
        {
            nStart = posnSectorX - 10 > 0 ? posnSectorX - 10 : 0;
            nEnd = posnSectorX - 2 > 0 ? posnSectorX - 2 : 0;
            direction = 1;
        }
        else
        {
            nEnd = posnSectorX + 2 < NUM_SECTORS_X - 1 ? posnSectorX + 2 : NUM_SECTORS_X - 1;
            nStart = posnSectorX + 10 < NUM_SECTORS_X - 1 ? posnSectorX + 10 : NUM_SECTORS_X - 1;
            direction = -1;
        }

        CWorld::AdvanceCurrentScanCode();
        for (i = nStart; i != nEnd; i += direction)
        {
            for (j = nBottom; j <= nTop; j++)
            {
                if (DeleteRwObjectsBehindCameraInSectorList(CWorld::GetSector(i, j).GetOverlapBuildingPtrList(), memory))
                    return;
                if (DeleteRwObjectsBehindCameraInSectorList(CWorld::GetSector(i, j).GetOverlapDummyPtrList(), memory))
                    return;
                if (DeleteRwObjectsBehindCameraInSectorList(CWorld::GetRepeatSector(i, j).GetOverlapObjectPtrList(), memory))
                    return;
            }
        }

        if (dirX > 0.0f)
        {
            nStart = posnSectorX - 2 > 0 ? posnSectorX - 2 : 0;
            nEnd = posnSectorX + 10 < NUM_SECTORS_X - 1 ? posnSectorX + 10 : NUM_SECTORS_X - 1;
            direction = 1;
        }
        else
        {
            nStart = posnSectorX + 2 < NUM_SECTORS_X - 1 ? posnSectorX + 2 : NUM_SECTORS_X - 1;
            nEnd = posnSectorX - 10 > 0 ? posnSectorX - 10 : 0;
            direction = -1;
        }

        CWorld::AdvanceCurrentScanCode();
        for (i = nEnd; i != nStart; i -= direction)
        {
            for (j = nBottom; j <= nTop; j++)
            {
                if (DeleteRwObjectsNotInFrustumInSectorList(CWorld::GetSector(i, j).GetOverlapBuildingPtrList(), memory))
                    return;
                if (DeleteRwObjectsNotInFrustumInSectorList(CWorld::GetSector(i, j).GetOverlapDummyPtrList(), memory))
                    return;
                if (DeleteRwObjectsNotInFrustumInSectorList(CWorld::GetRepeatSector(i, j).GetOverlapObjectPtrList(), memory))
                    return;
            }
        }

        CWorld::AdvanceCurrentScanCode();
        for (i = nEnd; i != nStart; i -= direction)
        {
            for (j = nBottom; j <= nTop; j++)
            {
                if (DeleteRwObjectsBehindCameraInSectorList(CWorld::GetSector(i, j).GetOverlapBuildingPtrList(), memory))
                    return;
                if (DeleteRwObjectsBehindCameraInSectorList(CWorld::GetSector(i, j).GetOverlapDummyPtrList(), memory))
                    return;
                if (DeleteRwObjectsBehindCameraInSectorList(CWorld::GetRepeatSector(i, j).GetOverlapObjectPtrList(), memory))
                    return;
            }
        }
    }
    else
    {
        nLeft = posnSectorX - 10 > 0 ? posnSectorX - 10 : 0;
        nRight = posnSectorX + 10 < NUM_SECTORS_X - 1 ? posnSectorX + 10 : NUM_SECTORS_X - 1;

        if (dirY > 0.0f)
        {
            nStart = posnSectorY - 10 > 0 ? posnSectorY - 10 : 0;
            nEnd = posnSectorY - 2 > 0 ? posnSectorY - 2 : 0;
            direction = 1;
        }
        else
        {
            nEnd = posnSectorY + 2 < NUM_SECTORS_Y - 1 ? posnSectorY + 2 : NUM_SECTORS_Y - 1;
            nStart = posnSectorY + 10 < NUM_SECTORS_Y - 1 ? posnSectorY + 10 : NUM_SECTORS_Y - 1;
            direction = -1;
        }

        CWorld::AdvanceCurrentScanCode();
        for (j = nStart; j != nEnd; j += direction)
        {
            for (i = nLeft; i <= nRight; i++)
            {
                if (DeleteRwObjectsBehindCameraInSectorList(CWorld::GetSector(i, j).GetOverlapBuildingPtrList(), memory))
                    return;
                if (DeleteRwObjectsBehindCameraInSectorList(CWorld::GetSector(i, j).GetOverlapDummyPtrList(), memory))
                    return;
                if (DeleteRwObjectsBehindCameraInSectorList(CWorld::GetRepeatSector(i, j).GetOverlapObjectPtrList(), memory))
                    return;
            }
        }

        if (dirY > 0.0f)
        {
            nStart = posnSectorY - 2 > 0 ? posnSectorY - 2 : 0;
            nEnd = posnSectorY + 10 < NUM_SECTORS_Y - 1 ? posnSectorY + 10 : NUM_SECTORS_Y - 1;
            direction = 1;
        }
        else
        {
            nStart = posnSectorY + 2 < NUM_SECTORS_Y - 1 ? posnSectorY + 2 : NUM_SECTORS_Y - 1;
            nEnd = posnSectorY - 10 > 0 ? posnSectorY - 10 : 0;
            direction = -1;
        }

        CWorld::AdvanceCurrentScanCode();
        for (j = nEnd; j != nStart; j -= direction)
        {
            for (i = nLeft; i <= nRight; i++)
            {
                if (DeleteRwObjectsNotInFrustumInSectorList(CWorld::GetSector(i, j).GetOverlapBuildingPtrList(), memory))
                    return;
                if (DeleteRwObjectsNotInFrustumInSectorList(CWorld::GetSector(i, j).GetOverlapDummyPtrList(), memory))
                    return;
                if (DeleteRwObjectsNotInFrustumInSectorList(CWorld::GetRepeatSector(i, j).GetOverlapObjectPtrList(), memory))
                    return;
            }
        }

        if (RemoveLeastUsedTxds(memory))
            return;

        for (j = nEnd; j != nStart; j -= direction)
        {
            for (i = nLeft; i <= nRight; i++)
            {
                if (DeleteRwObjectsBehindCameraInSectorList(CWorld::GetSector(i, j).GetOverlapBuildingPtrList(), memory))
                    return;
                if (DeleteRwObjectsBehindCameraInSectorList(CWorld::GetSector(i, j).GetOverlapDummyPtrList(), memory))
                    return;
                if (DeleteRwObjectsBehindCameraInSectorList(CWorld::GetRepeatSector(i, j).GetOverlapObjectPtrList(), memory))
                    return;
            }
        }
    }

    while (ms_memoryUsed >= memory)
    {
        if (!RemoveLeastUsedModel(0))
            break;
    }
}

bool CStreaming::RemoveLeastUsedModel(uint32 ignoreFlags)
{
    CStreamingInfo* pToDelete;
    int32 index;

    pToDelete = ms_pEndLoadedList->GetPrev();
    while (pToDelete != ms_pStartLoadedList)
    {
        index = (int32)(pToDelete - ms_aInfoForModel);
        if (pToDelete->IsFlagSet(ignoreFlags))
        {
            pToDelete = pToDelete->GetPrev();
            continue;
        }
        if (index < RESOURCE_ID_TXD)
        {
            if (CModelInfo::GetModelInfo(index)->GetNumRefs() == 0)
            {
                RemoveModel(index);
                return true;
            }
        }
        else if (index < RESOURCE_ID_COL)
        {
            index -= RESOURCE_ID_TXD;
            if (CTxdStore::GetNumRefs(index) == 0 && !IsTxdUsedByRequestedModels(index))
            {
                RemoveTxd(index);
                return true;
            }
        }
        else if (index >= RESOURCE_ID_IFP && index < RESOURCE_ID_RRR)
        {
            index -= RESOURCE_ID_IFP;
            if (CAnimManager::GetNumRefsToAnimBlock(index) == 0 && !AreAnimsUsedByRequestedModels(index))
            {
                RemoveAnimations(index);
                return true;
            }
        }
        pToDelete = pToDelete->GetPrev();
    }

    if (TheCamera.GetPosition().z - TheCamera.CalculateGroundHeight(0) > 50.0f)
    {
        if (ms_vehiclesLoaded.CountMembers() > 4 && RemoveLoadedVehicle())
            return true;
    }

    if (!bLoadingScene)
    {
        if (DeleteLeastUsedEntityRwObject(false, ignoreFlags))
            return true;
        if ((ms_vehiclesLoaded.CountMembers() > 7 || (CGame::currArea != AREA_MAIN_MAP && ms_vehiclesLoaded.CountMembers() > 4)) && RemoveLoadedVehicle())
            return true;
    }

    if (DeleteLeastUsedEntityRwObject(true, ignoreFlags))
        return true;
    if ((ms_vehiclesLoaded.CountMembers() > 7 || (CGame::currArea != AREA_MAIN_MAP && ms_vehiclesLoaded.CountMembers() > 4)) && RemoveLoadedVehicle())
        return true;

    return false;
}

bool CStreaming::DeleteRwObjectsBehindCameraInSectorList(CPtrList& list, int32 memory)
{
    CPtrNode* pNode = list.GetHeadPtr();

    while (pNode)
    {
        CEntity* pEntity = (CEntity*)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode())
        {
            pEntity->SetScanCode(CWorld::GetCurrentScanCode());
            if (!pEntity->m_nFlags.bImBeingRendered && !pEntity->m_nFlags.bStreamingDontDelete && pEntity->m_pRwObject)
            {
                int32 index = pEntity->GetModelIndex();
                if (ms_aInfoForModel[index].InList() && FindPlayerPed()->m_pEntityStandingOn != pEntity)
                {
                    pEntity->DeleteRwObject();
                    if (CModelInfo::GetModelInfo(index)->GetNumRefs() == 0)
                    {
                        RemoveModel(index);
                        if (ms_memoryUsed < memory)
                            return true;
                    }
                }
            }
        }
    }

    return false;
}

bool CStreaming::DeleteRwObjectsNotInFrustumInSectorList(CPtrList& list, int32 memory)
{
    CPtrNode* pNode = list.GetHeadPtr();

    while (pNode)
    {
        CEntity* pEntity = (CEntity*)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode())
        {
            pEntity->SetScanCode(CWorld::GetCurrentScanCode());
            if (!pEntity->m_nFlags.bImBeingRendered && !pEntity->m_nFlags.bStreamingDontDelete && pEntity->m_pRwObject && (!pEntity->IsVisible() || pEntity->m_nFlags.bOffscreen))
            {
                int32 index = pEntity->GetModelIndex();
                if (ms_aInfoForModel[index].InList())
                {
                    pEntity->DeleteRwObject();
                    if (CModelInfo::GetModelInfo(index)->GetNumRefs() == 0)
                    {
                        RemoveModel(index);
                        if (ms_memoryUsed < memory)
                            return true;
                    }
                }
            }
        }
    }

    return false;
}

bool CStreaming::IsTxdUsedByRequestedModels(int32 txd)
{
    CStreamingInfo* pRequest = ms_pStartRequestedList->GetNext();
    int32 index;

    while (pRequest != ms_pEndRequestedList)
    {
        index = (int32)(pRequest - ms_aInfoForModel);
        if (index < RESOURCE_ID_TXD)
        {
            if (CModelInfo::GetModelInfo(index)->GetTexDictionary() == txd)
                return true;
        }
        else if (index < RESOURCE_ID_COL)
        {
            if (CTxdStore::GetParentTxdSlot(index - RESOURCE_ID_TXD) == txd)
                return true;
        }
        pRequest = pRequest->GetNext();
    }

    for (int32 i = 0; i < NUM_STREAMING_CHANNEL_MODELS; i++)
    {
        index = ms_channel[0].currentLoading[i];
        if (index != -1)
        {
            if (index < RESOURCE_ID_TXD)
            {
                if (CModelInfo::GetModelInfo(index)->GetTexDictionary() == txd)
                    return true;
            }
            else if (index < RESOURCE_ID_COL)
            {
                if (CTxdStore::GetParentTxdSlot(index - RESOURCE_ID_TXD) == txd)
                    return true;
            }
        }
        index = ms_channel[1].currentLoading[i];
        if (index != -1)
        {
            if (index < RESOURCE_ID_TXD)
            {
                if (CModelInfo::GetModelInfo(index)->GetTexDictionary() == txd)
                    return true;
            }
            else if (index < RESOURCE_ID_COL)
            {
                if (CTxdStore::GetParentTxdSlot(index - RESOURCE_ID_TXD) == txd)
                    return true;
            }
        }
    }

    return false;
}

bool CStreaming::RemoveLeastUsedTxds(int32 memory)
{
    CStreamingInfo* pToDelete;
    CStreamingInfo* pPrev;
    int32 index;

    pToDelete = ms_pEndLoadedList->GetPrev();
    while (pToDelete != ms_pStartLoadedList)
    {
        index = (int32)(pToDelete - ms_aInfoForModel);
        pPrev = pToDelete->GetPrev();
        if (index >= RESOURCE_ID_TXD && index < RESOURCE_ID_COL && !pToDelete->IsFlagSet(STRFLAG_LOADSCENE))
        {
            index -= RESOURCE_ID_TXD;
            if (CTxdStore::GetNumRefs(index) == 0)
            {
                RemoveTxd(index);
                if (ms_memoryUsed < memory)
                    return true;
            }
        }
        pToDelete = pPrev;
    }

    return false;
}

bool CStreaming::AreAnimsUsedByRequestedModels(int32 index)
{
    CBaseModelInfo* pModelInfo;
    CStreamingInfo* pRequest = ms_pStartRequestedList->GetNext();
    int32 i;

    while (pRequest != ms_pEndRequestedList)
    {
        if (pRequest - ms_aInfoForModel < RESOURCE_ID_TXD)
        {
            pModelInfo = CModelInfo::GetModelInfo((int32)(pRequest - ms_aInfoForModel));
            if (pModelInfo->GetAnimFileIndex() == index)
                return true;
        }
        pRequest = pRequest->GetNext();
    }

    for (i = 0; i < NUM_STREAMING_CHANNEL_MODELS; i++)
    {
        if (ms_channel[0].currentLoading[i] != -1 && ms_channel[0].currentLoading[i] < RESOURCE_ID_TXD)
        {
            pModelInfo = CModelInfo::GetModelInfo(ms_channel[0].currentLoading[i]);
            if (pModelInfo->GetAnimFileIndex() == index)
                return true;
        }
        if (ms_channel[1].currentLoading[i] != -1 && ms_channel[1].currentLoading[i] < RESOURCE_ID_TXD)
        {
            pModelInfo = CModelInfo::GetModelInfo(ms_channel[1].currentLoading[i]);
            if (pModelInfo->GetAnimFileIndex() == index)
                return true;
        }
    }

    return false;
}

void CStreaming::SetModelIsDeletable(int32 index)
{
    ms_aInfoForModel[index].ClearFlag(STRFLAG_DONTDELETE);
    if (!ms_aInfoForModel[index].IsFlagSet(STRFLAG_MISSION_REQUIRED))
    {
        if (ms_aInfoForModel[index].GetStatus() == STRINFO_LOADED)
        {
            if (!ms_aInfoForModel[index].InList())
                ms_aInfoForModel[index].AddToList(ms_pStartLoadedList);
        }
        else if (!ms_aInfoForModel[index].IsFlagSet(STRFLAG_FORCE_LOAD))
            RemoveModel(index);
    }
}

void CStreaming::SetMissionDoesntRequireModel(int32 index)
{
    ms_aInfoForModel[index].ClearFlag(STRFLAG_MISSION_REQUIRED);
    if (!ms_aInfoForModel[index].IsFlagSet(STRFLAG_DONTDELETE))
    {
        if (ms_aInfoForModel[index].GetStatus() == STRINFO_LOADED)
        {
            if (!ms_aInfoForModel[index].InList())
                ms_aInfoForModel[index].AddToList(ms_pStartLoadedList);
        }
        else if (!ms_aInfoForModel[index].IsFlagSet(STRFLAG_FORCE_LOAD))
            RemoveModel(index);
    }

    if (index < RESOURCE_ID_TXD)
    {
        int32 txdIndex = CModelInfo::GetModelInfo(index)->GetTexDictionary();
        SetMissionDoesntRequireModel(txdIndex + RESOURCE_ID_TXD);
    }
}

void CStreaming::RequestSpecialModel(int32 index, const char* pName, int32 flags)
{
    CBaseModelInfo* pModelInfo = CModelInfo::GetModelInfo(index);
    uint32 size = 0, posn = 0;
    int32 txdIndex;
    int32 PoolIndex;
    CPed* pPed;
    CObject* pObj;

    if (CKeyGen::GetUppercaseKey(pName) == pModelInfo->GetHashKey() && ms_aInfoForModel[index].GetCdPosnAndSize(posn, size))
    {
        RequestModel(index, flags);
        return;
    }

    if (pModelInfo->GetNumRefs() > 0)
    {
        PoolIndex = CPools::GetPedPool().GetSize();

        while ((PoolIndex--) && pModelInfo->GetNumRefs() > 0)
        {
            pPed = CPools::GetPedPool().GetSlot(PoolIndex);
            if (pPed)
            {
                if ((int32)pPed->GetModelIndex() == index)
                {
                    if (pPed->IsPlayer() == false)
                    {
                        if (pPed->CanBeDeletedEvenInVehicle())
                            CWorld::RemoveThisPed(pPed);
                    }
                }
            }
        }

        PoolIndex = CPools::GetObjectPool().GetSize();

        while ((PoolIndex--) && pModelInfo->GetNumRefs() > 0)
        {
            pObj = CPools::GetObjectPool().GetSlot(PoolIndex);
            if (pObj)
            {
                if ((int32)pObj->GetModelIndex() == index)
                {
                    if (pObj->CanBeDeleted())
                    {
                        CWorld::Remove(pObj);
                        CWorld::RemoveReferencesToDeletedObject(pObj);
                        delete pObj;
                    }
                }
            }
        }
    }

    uint32 oldHashKey = pModelInfo->GetHashKey();
    pModelInfo->SetModelName(pName);

    CBaseModelInfo* pOtherModelInfo = NULL;
    for (int32 i = 0; i < 1000; i++)
    {
        if (CModelInfo::GetModelInfo(i) && CModelInfo::GetModelInfo(i)->GetHashKey() == oldHashKey)
            pOtherModelInfo = CModelInfo::GetModelInfo(i);
    }

    if (pOtherModelInfo)
    {
        txdIndex = pOtherModelInfo->GetTexDictionary();
        if (txdIndex != -1 && CTxdStore::GetTxd(txdIndex))
        {
            CTxdStore::AddRef(txdIndex);
            RemoveModel(index);
            CTxdStore::RemoveRefWithoutDelete(txdIndex);
        }
        else
            RemoveModel(index);
    }
    else
        RemoveModel(index);

    // not found: no size, the request logs it and drops it
    ms_pExtraObjectsDir->FindItem(pName, posn, size);

    pModelInfo->ClearTexDictionary();
    if (CTxdStore::FindTxdSlot(pName) == -1)
        pModelInfo->SetTexDictionary("generic");
    else
        pModelInfo->SetTexDictionary(pName);

    ms_aInfoForModel[index].SetCdPosnAndSize(posn & CDSTREAM_SECTOR_MASK, size);
    ms_aInfoForModel[index].SetCdImage(posn >> CDSTREAM_IMAGE_SHIFT);
    ms_aInfoForModel[index].SetNextModelOnCd(-1);
    RequestModel(index, flags);
}

void CStreaming::RequestFile(int32 index, int32 posn, int32 size, int32 image, int32 flags)
{
    uint32 oldSize, oldPosn;

    posn |= image << 24;

    if (ms_aInfoForModel[index].GetCdPosnAndSize(oldPosn, oldSize))
    {
        if (oldPosn == (uint32)posn && oldSize == (uint32)size)
        {
            RequestModel(index, flags);
            return;
        }
    }

    RemoveModel(index);
    ms_aInfoForModel[index].SetCdPosnAndSize(posn & CDSTREAM_SECTOR_MASK, size);
    ms_aInfoForModel[index].SetCdImage(image);
    RequestModel(index, flags);
}

void CStreaming::LoadInitialPeds()
{
    RequestModel(7, STRFLAG_DONTDELETE);
}

void CStreaming::LoadInitialWeapons()
{
    RequestModel(MODEL_COLT45, STRFLAG_DONTDELETE);
    RequestModel(MODEL_NITESTICK, STRFLAG_DONTDELETE);
    RequestModel(MODEL_MISSILE, STRFLAG_DONTDELETE);
}

void CStreaming::StreamVehiclesAndPeds()
{
    ZoneScopedN("CStreaming::StreamVehiclesAndPeds");
    // unused
    static int32 modelQualityClass;

    // no wanted level: the swat, fbi, army and heli models are never needed
    SetModelIsDeletable(MODEL_ENFORCER);
    if (!HasModelLoaded(MODEL_ENFORCER))
        SetModelIsDeletable(MODEL_SWAT);

    SetModelIsDeletable(MODEL_FBIRANCH);
    if (!HasModelLoaded(MODEL_FBIRANCH))
        SetModelIsDeletable(MODEL_FBI);

    SetModelIsDeletable(MODEL_BARRACKS);
    SetModelIsDeletable(MODEL_RHINO);
    if (!HasModelLoaded(MODEL_BARRACKS) && !HasModelLoaded(MODEL_RHINO))
        SetModelIsDeletable(MODEL_ARMY);

    SetModelIsDeletable(MODEL_VCNMAV);
    SetModelIsDeletable(MODEL_POLMAV);

    if (m_bStreamHarvesterModelsThisFrame)
    {
        RequestModel(MODEL_KMB_DEADARM, STRFLAG_DONTDELETE);
        RequestModel(MODEL_KMB_DEADLEG, STRFLAG_DONTDELETE);
        RequestModel(MODEL_KMB_DEADHEAD, STRFLAG_DONTDELETE);
        RequestModel(MODEL_KMB_DEADTORSO, STRFLAG_DONTDELETE);
        m_bHarvesterModelsRequested = true;
    }
    else
    {
        if (m_bHarvesterModelsRequested)
        {
            RemoveModel(MODEL_KMB_DEADARM);
            RemoveModel(MODEL_KMB_DEADLEG);
            RemoveModel(MODEL_KMB_DEADHEAD);
            RemoveModel(MODEL_KMB_DEADTORSO);
            m_bHarvesterModelsRequested = false;
        }
    }
    m_bStreamHarvesterModelsThisFrame = false;
}

bool CStreaming::AddToLoadedVehiclesList(int32 MI)
{
    ms_vehiclesLoaded.AddMember(MI);
    return true;
}

bool CStreaming::CarIsCandateForRemoval(int32 MI)
{
    return CModelInfo::GetModelInfo(MI)->GetNumRefs() == 0 && !ms_aInfoForModel[MI].IsFlagSet(STRFLAG_DONTDELETE | STRFLAG_MISSION_REQUIRED) && HasModelLoaded(MI);
}

// no zone car groups, so the loaded car models go in the order they came in
bool CStreaming::RemoveLoadedVehicle()
{
    for (int32 C = 0; C < ms_vehiclesLoaded.CountMembers(); C++)
    {
        int32 MI = ms_vehiclesLoaded.GetMember(C);
        if (CarIsCandateForRemoval(MI))
        {
            RemoveModel(MI);
            return true;
        }
    }

    return false;
}

void CLoadedCarGroup::Clear()
{
    memset(aMembers, 0xff, sizeof(aMembers));
}

void CLoadedCarGroup::AddMember(int32 NewMember)
{
    for (int32 C = 0; C < MAX_LOADED_CAR_GROUP_MEMBERS; C++)
    {
        if (aMembers[C] < 0)
        {
            aMembers[C] = NewMember;
            return;
        }
    }
}

void CLoadedCarGroup::RemoveMember(int32 OldMember)
{
    for (int32 C = 0; C < MAX_LOADED_CAR_GROUP_MEMBERS; C++)
    {
        if (aMembers[C] == OldMember)
        {
            for (int32 K = C; K < MAX_LOADED_CAR_GROUP_MEMBERS - 1; K++)
            {
                aMembers[K] = aMembers[K + 1];
            }
            aMembers[MAX_LOADED_CAR_GROUP_MEMBERS - 1] = -1;
            return;
        }
    }
}

int32 CLoadedCarGroup::GetMember(int32 Member)
{
    return aMembers[Member];
}

int32 CLoadedCarGroup::CountMembers()
{
    int32 Result = 0;

    for (int32 C = 0; C < MAX_LOADED_CAR_GROUP_MEMBERS; C++)
    {
        if (aMembers[C] >= 0)
            Result++;
        else
            break;
    }

    return Result;
}

void CStreaming::RemoveCarModel(int32 modelId)
{
    ms_vehiclesLoaded.RemoveMember(modelId);
}

void CStreaming::DisableCopBikes(bool disable)
{
    gDisableCopsOnBikes = disable;
}

void CStreaming::RequestSpecialChar(int32 index, const char* pName, int32 flags)
{
    RequestSpecialModel(index + 290, pName, flags);
}

bool CStreaming::HasSpecialCharLoaded(int32 index)
{
    return HasModelLoaded(index + 290);
}

void CStreaming::SetMissionDoesntRequireSpecialChar(int32 index)
{
    SetMissionDoesntRequireModel(index + 290);
}
