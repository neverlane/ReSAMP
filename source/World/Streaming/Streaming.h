#pragma once

#include "../../Core/Templates/LinkList.h"
#include "../../Core/_types.h"

class CDirectory;
class CEntity;
class CPtrList;
// .img files streamed from; was 8, too few for sa-mp's extra images plus player.img
#define STREAMING_MAX_IMAGES 16
// entities with an rw object at once, past it the least recently drawn loses its own
#define MAX_RW_OBJECT_INSTANCES 15000 // silentpatch: 12000 -> 15000, the world flickered looking down with a high draw distance

struct CStreamingFile;
class CStreamingInfo;
class CVector;

// the loaded vehicle models, in the order they were loaded (was CPopulation's)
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

// CStreamingInfo's flags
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

#define RESOURCE_ID_TXD 20000
#define RESOURCE_ID_COL 25000
#define RESOURCE_ID_IPL 25255
#define RESOURCE_ID_DAT 25511
#define RESOURCE_ID_IFP 25575
#define RESOURCE_ID_RRR 25755
#define RESOURCE_ID_SCM 26230
#define RESOURCE_ID_LISTS 26312
#define NUM_RESOURCE_IDS 26316

// the streaming channels (CdStream's first two) and the models one channel's read can hold
#define NUM_STREAMING_CHANNELS 2
#define NUM_STREAMING_CHANNEL_MODELS 16

// CStreamingInfo::m_status
enum
{
    STRINFO_NOTLOADED,
    STRINFO_LOADED,
    STRINFO_LOADREQUESTED,
    STRINFO_LOADING,
    STRINFO_LOADING_LARGEFILE,
};

class CStreamingInfo
{
    int16 m_nextIndex;
    int16 m_prevIndex;
    int16 m_nextModelOnCd;
    uint8 m_flags;
    uint8 m_image;
    uint32 m_cdPosn;
    uint32 m_cdSize;
    uint8 m_status;
    static CStreamingInfo* ms_pArrayBase;
    friend class CStreaming;
    // mod loader: the mods' image sets and gives back entries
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
    int16 GetNextModelOnCd()
    {
        return m_nextModelOnCd;
    }
    void SetNextModelOnCd(int16 next)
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
    // mod loader: the mods' image goes in with the images' directories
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
        STATUS_LOADING_LARGEFILE,
        STATUS_ERROR,
    };
    struct StreamChannel
    {
        int32 currentLoading[NUM_STREAMING_CHANNEL_MODELS];
        int32 bufferOffset[NUM_STREAMING_CHANNEL_MODELS];
        CStreaming::Status status;
        int32 loadTime;
        int32 loadStart;
        int32 loadSize;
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
    static void DeleteAllRwObjects();
    static void AddModelsToRequestList(const CVector& posn, uint32 reqFlag);
    static void AddLodsToRequestList(const CVector& posn, uint32 reqFlag);
    static void InstanceLoadedModels(const CVector& posn);
    static void RequestModel(int32 index, int32 flags);
    static void RemoveModel(int32 index);
    static void RemoveAllUnusedModels();
    static void LoadAllRequestedModels(bool bPriorityRequestsOnly);
    static void LoadRequestedModels();
    static void FlushChannels();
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
    // the txd pair
    static void RequestTxd(int32 index, int32 flags); // named as the groups below
    static void RemoveTxd(int32 index)
    {
        RemoveModel(index + RESOURCE_ID_TXD);
    } // as RequestTxd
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
    // removes loaded txds from the least used until memory is free
    static bool RemoveLeastUsedTxds(int32 memory);
    static int32 GetNextFileOnCd(int32 cdPosn, bool bUsePriority);
    static bool HandleMissingFile(int32 index);
    static bool ProcessLoadingChannel(int32 ch);
    static bool ConvertBufferToObject(char* pBuffer, int32 index, int32 ch);
    static bool FinishLoadingLargeFile(char* pBuffer, int32 index);
    static void RetryLoadFile(int32 ch);
    static void StreamVehiclesAndPeds();
    static bool AddToLoadedVehiclesList(int32 MI);

private:
    static bool ms_disableStreaming;

public:
    static CStreamingInfo ms_aInfoForModel[NUM_RESOURCE_IDS];

private:
    static CStreamingInfo* ms_pStartLoadedList;
    static CStreamingInfo* ms_pEndLoadedList;
    static CStreamingInfo* ms_pStartRequestedList;
    static CStreamingInfo* ms_pEndRequestedList;
    static int32 ms_numModelsRequested;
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
