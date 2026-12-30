#pragma once

#include "../../Core/Templates/LinkList.h"
#include "../../Core/_types.h"
#include "../../ModelInfo/ModelInfo.h"
#include "../../Renderer/RwStuff/TxdStore.h"

struct SDL_IOStream;
class CDirectory;
class CEntity;
class CPtrList;
#define STREAMING_MAX_IMAGES 16            // .img files streamed from; was 8, too few for sa-mp's extra images plus player.img
// entities with an rw object at once, past it the least recently drawn loses its own
#define MAX_RW_OBJECT_INSTANCES 15000            // silentpatch: 12000 -> 15000, the world flickered looking down with a high draw distance

struct CStreamingFile;
class CStreamingInfo;
class CVector;

#define MAX_LOADED_CAR_GROUP_MEMBERS 23
class CLoadedCarGroup
{
public:
    int16 aMembers[MAX_LOADED_CAR_GROUP_MEMBERS];
    void Clear();
    void AddMember(int32 NewMember);
    void RemoveMember(int32 OldMember);
    int32 GetMember(int32 Member);
    int32 CountMembers();
};

enum
{
    STRFLAG_ONHARDDRIVE = 0x1,
    STRFLAG_DONTDELETE = 0x2,
    STRFLAG_MISSION_REQUIRED = 0x4,
    STRFLAG_FORCE_LOAD = 0x8,
    STRFLAG_PRIORITY_LOAD = 0x10,
    STRFLAG_LOADSCENE = 0x20,
    STRFLAG_READFROMHD = 0x40,
    STRFLAG_CPU_TEXTURE = 0x80,
};

// the models come first
#define RESOURCE_ID_TXD NUM_MODEL_INFOS
#define RESOURCE_ID_COL (RESOURCE_ID_TXD + TXDSTORE_SIZE)
#define RESOURCE_ID_IPL (RESOURCE_ID_COL + 255)
#define RESOURCE_ID_DAT (RESOURCE_ID_IPL + 256)
#define RESOURCE_ID_IFP (RESOURCE_ID_DAT + 64)
#define RESOURCE_ID_RRR (RESOURCE_ID_IFP + 180)
#define RESOURCE_ID_SCM (RESOURCE_ID_RRR + 475)
#define RESOURCE_ID_LISTS (RESOURCE_ID_SCM + 82)
#define NUM_RESOURCE_IDS (RESOURCE_ID_LISTS + 4)

#define NUM_STREAMING_CHANNELS 2
#define NUM_STREAMING_CHANNEL_MODELS 16

enum
{
    STRINFO_NOTLOADED,
    STRINFO_LOADED,
    STRINFO_LOADREQUESTED,
    STRINFO_LOADING,
};

class CStreamingInfo
{
    int32 m_nextIndex;
    int32 m_prevIndex;
    int32 m_nextModelOnCd;
    uint8 m_flags;
    uint8 m_image;
    uint32 m_cdPosn;
    uint32 m_cdSize;
    uint8 m_status;
    static CStreamingInfo* ms_pArrayBase;
    friend class CStreaming;
    friend class CModStreaming;

public:
    void Init();
    int32 GetStatus()
    {
        return m_status;
    }
    void SetStatus(int32 status)
    {
        m_status = status;
    }
    void ClearFlags()
    {
        m_flags = 0;
    }
    uint8 GetFlags()
    {
        return m_flags;
    }
    void ClearFlag(int32 flag)
    {
        m_flags &= ~flag;
    }
    void SetFlag(int32 flag)
    {
        m_flags |= flag;
    }
    uint8 IsFlagSet(int32 flag)
    {
        return m_flags & flag;
    }
    void AddToList(CStreamingInfo* pListHead);
    void RemoveFromList();
    CStreamingInfo* GetNext();
    CStreamingInfo* GetPrev();
    bool InList();
    uint32 GetCdPosn();
    uint32 GetCdSize();
    bool GetCdPosnAndSize(uint32& posn, uint32& size);
    void SetCdPosnAndSize(uint32 posn, uint32 size);
    int32 GetNextModelOnCd()
    {
        return m_nextModelOnCd;
    }
    void SetNextModelOnCd(int32 next)
    {
        m_nextModelOnCd = next;
    }
    void SetCdImage(int32 image)
    {
        m_image = image;
    }
    static void SetArrayBase(CStreamingInfo* pBase)
    {
        ms_pArrayBase = pBase;
    }
};

struct CStreamingFile
{
    char m_name[40];
    bool m_bRegister;
    int32 m_lsn;
};

class CStreaming
{
    friend class CStreamingInfo;
    friend class CModStreaming;

public:
    static void SetMissionDoesntRequireAnimations(int32 index)
    {
        SetMissionDoesntRequireModel(index + RESOURCE_ID_IFP);
    }
    enum Status
    {
        STATUS_IDLE,
        STATUS_LOADING,
        STATUS_CONVERTING,            // off the disk, its files are being read and put in
        STATUS_ERROR,
    };
    struct StreamChannel
    {
        int32 currentLoading[NUM_STREAMING_CHANNEL_MODELS];
        int32 bufferOffset[NUM_STREAMING_CHANNEL_MODELS];
        CStreaming::Status status;
        int32 loadTime;
        // the pieces its files are read in, straight on from each other in an image: a cd stream channel for each
        struct
        {
            uint32 posn;
            uint32 size;
            uint32 bufferOffset;
        } reads[NUM_STREAMING_CHANNEL_MODELS];
        int32 numReads;
        uint64 readSinceNs;
        bool bSlow;            // they took longer than a frame should
        int32 attempts;
        int32 error;
    };
    static void Init();
    static void Init2();
    static void ReadIniFile();
    static void ReInit();
    static void Update();
    static bool IsInitialised();
    static void InitImageList();
    static int32 AddImageToList(const char* pImageName, bool bRegisterFiles);
    static void Shutdown();
    static void EnableStreaming()
    {
        ms_disableStreaming = false;
    }
    static void DisableStreaming()
    {
        ms_disableStreaming = true;
    }
    static bool IsStreamingDisabled()
    {
        return ms_disableStreaming;
    }
    static int32 GetMemoryUsed()
    {
        return ms_memoryUsed;
    }
    static bool HasModelLoaded(int32 index)
    {
        return ms_aInfoForModel[index].GetStatus() == STRINFO_LOADED;
    }
    static bool IsModelComing(int32 index);            // asked for and not in yet. one whose file or txd couldn't be read is asked for again and again, it isn't coming
    // goes up whenever something came off the disk or was put in
    static uint32 GetNumReads()
    {
        return ms_numReads;
    }
    static uint32 GetModelFlags(int32 index)
    {
        return ms_aInfoForModel[index].GetFlags();
    }
    static bool IsObjectInCdImage(int32 index);
    static int32 GetNumberModelsRequested()
    {
        return ms_numModelsRequested;
    }
    static int32 GetNumberPriorityRequests()
    {
        return ms_numPriorityRequests;
    }
    static void ClearFlagForAll(uint32 flag);
    static bool IsVeryBusy();
    static bool IsReading()
    {
        return ms_channel[0].status != STATUS_IDLE || ms_channel[1].status != STATUS_IDLE;
    }
    static void DeleteAllRwObjects();
    static void AddModelsToRequestList(const CVector& posn, uint32 reqFlag);
    static void AddLodsToRequestList(const CVector& posn, uint32 reqFlag);
    static void InstanceLoadedModels(const CVector& posn);
    static void RequestModel(int32 index, int32 flags);
    static void RemoveModel(int32 index);
    static void RemoveAllUnusedModels();
    static void LoadAllRequestedModels(bool bPriorityRequestsOnly);
    // a frame's time for what's been read and for the server's calls that wait for it, the rest is the next frame's
    static const uint64 FRAME_LOAD_NS = 2000000;
    static bool HasFrameTime(uint64 nMoreNs = 0);
    static void AddFrameTime(uint64 nNs);
    // one channel's turn until the frame's time is up, one file at least. true if it had something read
    static bool LoadRequestedModels(uint64 nMostNs = FRAME_LOAD_NS);
    // the collision or the buildings where our player is haven't come yet: what would fall there has to be held.
    // sa-mp stood still till they had
    static bool IsPlayerWaiting()
    {
        return ms_bPlayerWaits;
    }
    static void FlushChannels();
    static int32 AddImageStream(const char* pName, SDL_IOStream* pStream);            // an image that isn't a file, its slot or -1
    // room for a file of that many sectors, false if what's being read now can't be finished
    static bool GrowBuffers(uint32 sectors);
    static void SetFile(int32 index, int32 image, uint32 sector, uint32 sectors);            // of one that isn't loaded, none with no sectors
    static void FlushRequestList();
    static void LoadScene(const CVector& posn);
    static void LoadSceneCollision(const CVector& posn);
    static void SetModelIsDeletable(int32 index);
    static void SetMissionDoesntRequireModel(int32 index);
    static void RequestSpecialModel(int32 index, const char* pName, int32 flags);
    static void RequestFile(int32 index, int32 posn, int32 size, int32 image, int32 flags);
    static void MakeSpaceFor(int32 bytes);
    static void RequestBigBuildings(const CVector& posn);
    static void RemoveBuildingsNotInArea(int32 area);
    static void RequestModelStream(int32 ch);
    static void PurgeRequestList();
    static void DisableCopBikes(bool disable);
    static void LoadInitialPeds();
    static void RequestSpecialChar(int32 index, const char* pName, int32 flags);
    static bool HasSpecialCharLoaded(int32 index);
    static void SetMissionDoesntRequireSpecialChar(int32 index);
    static bool CarIsCandateForRemoval(int32 MI);
    static bool RemoveLoadedVehicle();
    static void RemoveCarModel(int32 modelId);
    static void SetLoadVehiclesInLoadScene(bool bLoad);
    static void LoadInitialWeapons();
    static void RequestTxd(int32 index, int32 flags);
    static void RemoveTxd(int32 index)
    {
        RemoveModel(index + RESOURCE_ID_TXD);
    }
    static void RequestCollisionModels(int32 index, int32 flags)
    {
        RequestModel(index + RESOURCE_ID_COL, flags);
    }
    static void RemoveCollisionModels(int32 index)
    {
        RemoveModel(index + RESOURCE_ID_COL);
    }
    static uint32 GetCollisionFlags(int32 index)
    {
        return GetModelFlags(index + RESOURCE_ID_COL);
    }
    static void RequestIpl(int32 index, int32 flags)
    {
        RequestModel(index + RESOURCE_ID_IPL, flags);
    }
    static void RemoveIpl(int32 index)
    {
        RemoveModel(index + RESOURCE_ID_IPL);
    }
    static uint32 GetIplFlags(int32 index)
    {
        return GetModelFlags(index + RESOURCE_ID_IPL);
    }
    static void RequestPathRegion(int32 index, int32 flags)
    {
        RequestModel(index + RESOURCE_ID_DAT, flags);
    }
    static void RemovePathRegion(int32 index)
    {
        0 ? RemoveScript(index) : RemoveModel(index + RESOURCE_ID_DAT);
    }
    static void RequestAnimations(int32 index, int32 flags)
    {
        RequestModel(index + RESOURCE_ID_IFP, flags);
    }
    static void RemoveAnimations(int32 index)
    {
        RemoveModel(index + RESOURCE_ID_IFP);
    }
    static void SetAnimationsAreDeletable(int32 index)
    {
        SetModelIsDeletable(index + RESOURCE_ID_IFP);
    }
    static void RemoveScript(int32 index)
    {
        RemoveModel(index + RESOURCE_ID_SCM);
    }
    static void RequestVehicleUpgrade(int32 modelId, int32 flags);
    static bool HasVehicleUpgradeLoaded(int32 modelId);
    static CLink<CEntity*>* AddEntity(CEntity* pEntity);
    static void RenderEntity(CLink<CEntity*>* pLink);
    static void StartRenderEntities();
    static void RenderEntitiesOfParts();            // what a worker drew is marked here, the list is the main thread's
    static void RemoveEntity(CLink<CEntity*>* pLink);
    static bool DeleteLeastUsedEntityRwObject(bool bVisibleOnly, uint32 ignoreFlags);
    // since the start, for the debug overlay's rates
    struct DebugStats
    {
        int32 numRwObjects;
        uint32 numRwObjectsAdded;
        uint32 numRwObjectsRemoved;
        uint32 numRwObjectsEvicted;
        uint64 numBytesLoaded;
    };
    static const DebugStats& GetDebugStats()
    {
        return ms_debugStats;
    }
    static uint32 ms_memoryAvailable;
    static void LoadCdDirectory();
    static void LoadCdDirectory(const char* pDirName, int32 imgIndex);
    static void ProcessEntitiesInSectorList(CPtrList& list, float CenterX, float CenterY, float MinX, float MinY, float MaxX, float MaxY, float radius, uint32 reqFlag);
    static void ProcessEntitiesInSectorList(CPtrList& list, uint32 reqFlag);
    static void InstanceLoadedModelsInSectorList(CPtrList& list);
    static bool RemoveLeastUsedModel(uint32 ignoreFlags);
    static void DeleteRwObjectsBehindCamera(int32 memory);
    static bool DeleteRwObjectsBehindCameraInSectorList(CPtrList& list, int32 memory);
    static bool DeleteRwObjectsNotInFrustumInSectorList(CPtrList& list, int32 memory);
    static bool AreAnimsUsedByRequestedModels(int32 index);
    static bool IsTxdUsedByRequestedModels(int32 txd);
    static bool RemoveLeastUsedTxds(int32 memory);
    static int32 GetNextFileOnCd(int32 cdPosn, bool bUsePriority);
    static int32 GetNextNeededFile(int32 cdPosn);            // as GetNextFileOnCd, drops the requested txds and anims no requested model needs now
    static bool HandleMissingFile(int32 index);
    static void ReadChannel(int32 ch);
    static void SyncChannel(int32 ch);
    static void WaitForChannel(int32 ch, uint64 nMostNs);            // for its reads to end, or for a file of its to be read, until the frame's time is up
    static int32 GetChannelStatus(int32 ch);
    static const uint64 TILL_DONE = ~0ULL;            // no time to stop at: what's off the disk is all put in, however long the streaming's thread takes with it
    // past nUntilNs it leaves the files that are left for the next call, the channel stays STATUS_CONVERTING.
    // true if something came off the disk or was put in
    static bool ProcessLoadingChannel(int32 ch, uint64 nUntilNs = TILL_DONE);
    static bool ConvertChannel(int32 ch, uint64 nUntilNs);
    static bool GiveFile(int32 ch, int32 i);            // to the streaming's thread. false if there's nothing to give it or what the file needs isn't in yet
    static void PutInFile(int32 ch, int32 i);
    static bool ConvertBufferToObject(char* pBuffer, int32 index);            // the paths', the animations' and the buildings', the game reads them itself
    static void FinishLoading(int32 index);
    static void RequestAgain(int32 index);
    static void RetryLoadFile(int32 ch);
    static void StreamVehiclesAndPeds();
    static bool AddToLoadedVehiclesList(int32 MI);

private:
    static bool ms_disableStreaming;
    static bool ms_bPlayerWaits;

public:
    static CStreamingInfo ms_aInfoForModel[NUM_RESOURCE_IDS];

private:
    static CStreamingInfo* ms_pStartLoadedList;
    static CStreamingInfo* ms_pEndLoadedList;
    static CStreamingInfo* ms_pStartRequestedList;
    static CStreamingInfo* ms_pEndRequestedList;
    static int32 ms_numModelsRequested;
    static uint32 ms_numReads;
    static bool ms_abUnreadable[NUM_RESOURCE_IDS];            // the model or txd its last read gave couldn't be made of it
    static int32 ms_memoryUsed;
    static bool ms_bEnableRequestListPurge;
    static int32 desiredNumVehiclesLoaded;
    static int32 ms_lastCullZone;
    static int32 ms_numPriorityRequests;
    static bool m_bHarvesterModelsRequested;
    static int32 ms_oldSectorX;
    static int32 ms_oldSectorY;
    static int32 ms_channelError;
    static int32 ms_bIsInitialised;
    static CStreaming::StreamChannel ms_channel[NUM_STREAMING_CHANNELS];
    static char* ms_pStreamingBuffer[NUM_STREAMING_CHANNELS];
    static int32 ms_streamingBufferSize;
    static bool ms_bLoadingBigModel;
    static CDirectory* ms_pExtraObjectsDir;
    static CLinkList<CEntity*> ms_rwObjectInstances;
    static DebugStats ms_debugStats;
    static CStreamingFile ms_files[STREAMING_MAX_IMAGES];

public:
    static bool m_bStreamHarvesterModelsThisFrame;
    static CLoadedCarGroup ms_vehiclesLoaded;
};
