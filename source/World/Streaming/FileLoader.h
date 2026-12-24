#pragma once

#include "../../Core/_types.h"

class CEntity;

class CFileObjectInstance
{
public:
    float posx;
    float posy;
    float posz;
    float quatx;
    float quaty;
    float quatz;
    float quatw;
    int32 instanceIndex;
    // aaf.flags
    enum
    {
        FLAG_NONE,
        FLAG_LOWPRIORITY,
        FLAG_FULLMATRIX,
        FLAG_UNDERWATER = 4,
        FLAG_TUNNEL = 8,
        FLAG_TUNNELTRANSITION = 16,
    };
    union
    {
        int32 areaCodeAndFlags;
        struct
        {
            int32 areacode : 8;
            int32 flags : 24;
        } aaf;
    };
    int32 lodIndex;
};

struct CIPLFileBinaryHeader
{
    int16 iNumObjectInstance;
    int16 iNumMultiBuilding;
    int16 iNumZone;
    int16 iNumCullZone;
    int16 iNumOcclusionVolume;
    int16 iNumEntryExit;
    int16 iNumGarage;
    int16 iNumPickup;
    int16 iNumCarGenerator;
    int16 iNumStuntJump;
    int16 iNumTimeCyclesMod;
    int16 iNumPath;
    CFileObjectInstance* pObjectInstances;
    void* pMultiBuildings;
    void* pZones;
    void* pCullZones;
    void* pOcclusionVolumes;
    void* pEntryExits;
    void* pGarages;
    void* pPickups;
    void* pCarGenerators;
    void* pStuntJumps;
    void* pTimeCyclesMods;
    void* pPaths;
};

class CFileLoader
{
public:
    static void LoadObjectTypes(const char* pFilename);
    static void LoadScene(const char* pFilename);
    static void LoadLevel(const char* pDatFilename);
    static void LoadAtomicFile(const char* pFilename);
    static void LoadClumpFile(const char* pFilename);
    static rw::TexDictionary* LoadTexDictionary(const char* pFilename);
    static void AddTexDictionaries(rw::TexDictionary* pMasterTxd, rw::TexDictionary* pTxd);
    static bool LoadAtomicFile(rw::Stream* pStream, uint32 index);
    static bool LoadClumpFile(rw::Stream* pStream, uint32 index);

private:
    static rw::Atomic* FindRelatedModelInfoCB(rw::Atomic* pAtomic, void* data);
    static rw::Atomic* SetRelatedModelInfoCB(rw::Atomic* pAtomic, void* data);
    static int32 LoadObject(const char* pLine);
    static int32 LoadTimeObject(const char* pLine);
    static int32 LoadWeaponObject(const char* pLine);
    static int32 LoadAnimatedClumpObject(const char* pLine);
    static int32 LoadClumpObject(const char* pLine);
    static int32 LoadVehicleObject(const char* pLine);
    static int32 LoadPedObject(const char* pLine);
    static void LoadGarage(const char* pLine);
    static void LoadEntryExit(const char* pLine);
    static void Load2dEffect(const char* pLine);
    static void LoadTXDParent(const char* pLine);
    static void LoadCullZone(const char* pLine);
    static void LoadOcclusionVolume(const char* pLine, const char* pFilename);
    static void LoadAudioZone(const char* pLine);

public:
    static CEntity* LoadObjectInstance(const char* pLine);
    static CEntity* LoadObjectInstance(CFileObjectInstance* pObject, const char* pName);
    static void LoadZone(const char* pLine);
    static void LoadTimeCyclesModifier(const char* pLine);
};

// a frame name's object name, and whether it's a damage model
void GetNameAndDamage(const char* pName, char* pObjName, size_t objNameSize, bool& bIsDamageModel);
