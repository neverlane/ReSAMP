#include "ColLoader.h"

#include "../Core/FileMgr.h"
#include "../Core/KeyGen.h"
#include "../Core/MemoryMgr.h"
#include "../ModLoader/ModStreaming.h"
#include "../ModelInfo/AtomicModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include "../World/Plants/PC_PlantsMgr.h"
#include "ColModel.h"
#include "ColStore.h"
#include "ColTriangle.h"

#include <optional>

#include <stddef.h>
#include <string.h>
#include <vector>

#define COLFILE_MAX_MODEL_SIZE 32768

static uint32 GetNumOfShadTriangleVerts(const CCollisionData& cCol)
{
    uint32 nCompressedEntries = 0;

    if (cCol.m_nNoOfShadTriangles != 0)
    {
        for (int32 i = 0; i < cCol.m_nNoOfShadTriangles; i++)
        {
            if (cCol.m_pShadTriangleArray[i].m_nIndex1 > nCompressedEntries)
                nCompressedEntries = cCol.m_pShadTriangleArray[i].m_nIndex1;
            if (cCol.m_pShadTriangleArray[i].m_nIndex2 > nCompressedEntries)
                nCompressedEntries = cCol.m_pShadTriangleArray[i].m_nIndex2;
            if (cCol.m_pShadTriangleArray[i].m_nIndex3 > nCompressedEntries)
                nCompressedEntries = cCol.m_pShadTriangleArray[i].m_nIndex3;
        }
        nCompressedEntries++;
    }

    return nCompressedEntries;
}

// COL2-COL4's model structure. A pointer is an offset from the record's size field, 32 bits on every platform.
// An older version's structure is the start of a newer one's
struct tColModelFile
{
    CBoundingBox m_box;
    int16 m_nNoOfSpheres;
    int16 m_nNoOfBoxes;
    int16 m_nNoOfTriangles;
    int8 m_nNoOfLines;
    uint8 m_level;
    uint8 m_useDisksNotLines : 1;
    uint8 m_hasCollisionVolumes : 1;
    uint8 m_useSingleAlloc : 1;
    uint8 m_useColModelSections : 1;
    uint8 m_hasShadowTris : 1;
    uint32 m_sphereOffset;
    uint32 m_boxOffset;
    uint32 m_lineOffset;
    uint32 m_triVertOffset;
    uint32 m_triangleOffset;
    uint32 m_trianglePlaneOffset;
    // from COL3 on
    int32 m_nNoOfShadTriangles;
    uint32 m_shadVertOffset;
    uint32 m_shadTriangleOffset;
    // COL4
    uint32 m_shadEdgeOffset;
    tColModelFile() {}
};

#define COL2_MODEL_SIZE 76
#define COL3_MODEL_SIZE 88
#define COL4_MODEL_SIZE 92
VALIDATE_OFFSET(tColModelFile, m_nNoOfShadTriangles, COL2_MODEL_SIZE);
VALIDATE_OFFSET(tColModelFile, m_shadEdgeOffset, COL3_MODEL_SIZE);
VALIDATE_SIZE(tColModelFile, COL4_MODEL_SIZE);

template <class T>
static T* FromFileOffset(uintptr_t base, uint32 offset)
{
    return offset ? (T*)(base + offset) : NULL;
}

// the data is kept as the file has it, in one allocation after its CCollisionData
static bool LoadModelVer2(uint8* pData, uint32 size, uint32 modelSize, CColModel& colModel)
{
    if (size < modelSize)
        return false;

    tColModelFile file;
    memset((void*)&file, 0, sizeof(file));
    memcpy((void*)&file, pData, modelSize);
    pData += modelSize;
    size -= modelSize;

    colModel.GetBoundSphere() = file.m_box.GetBoundSphere();
    colModel.GetBoundBox() = file.m_box.GetBoundBox();
    colModel.m_hasCollisionVolumes = file.m_hasCollisionVolumes;

    if (size == 0)
        return true;

    CCollisionData* pColData = (CCollisionData*)CMemoryMgr::Malloc(size + sizeof(CCollisionData), 0);
    uint8* pFileData = (uint8*)pColData + sizeof(CCollisionData);
    memcpy(pFileData, pData, size);
    // the offsets count the size field, the name, the model's id and the structure too
    uintptr_t base = (uintptr_t)pFileData - modelSize - (sizeof(tColHeader) - offsetof(tColHeader, size));

    pColData->m_nNoOfSpheres = file.m_nNoOfSpheres;
    pColData->m_nNoOfBoxes = file.m_nNoOfBoxes;
    pColData->m_nNoOfLines = file.m_nNoOfLines;
    pColData->m_nNoOfTriangles = file.m_nNoOfTriangles;
    pColData->m_useDisksNotLines = false;
    pColData->m_useColModelSections = file.m_useColModelSections;

    pColData->m_pSphereArray = FromFileOffset<CColSphere>(base, file.m_sphereOffset);
    pColData->m_pBoxArray = FromFileOffset<CColBox>(base, file.m_boxOffset);
    pColData->m_pLineArray = FromFileOffset<CColLine>(base, file.m_lineOffset);
    pColData->m_pTriCompressedVectorArray = FromFileOffset<CollisionVector>(base, file.m_triVertOffset);
    pColData->m_pTriangleArray = FromFileOffset<CColTriangle>(base, file.m_triangleOffset);
    pColData->m_pTrianglePlaneArray = NULL;

    pColData->m_nNoOfShadTriangles = file.m_nNoOfShadTriangles;
    pColData->m_pTriCompressedShadVectorArray = FromFileOffset<CollisionVector>(base, file.m_shadVertOffset);
    pColData->m_pShadTriangleArray = FromFileOffset<CColTriangle>(base, file.m_shadTriangleOffset);
    pColData->m_hasShadowTris = file.m_shadTriangleOffset && file.m_shadVertOffset && file.m_nNoOfShadTriangles > 0;
    pColData->m_nNoOfShadTriangleVerts = pColData->m_hasShadowTris ? GetNumOfShadTriangleVerts(*pColData) : 0;

    colModel.m_pColData = pColData;
    colModel.m_useSingleAlloc = true;
    return true;
}

// "COLL": counts followed by uncompressed records
static void LoadModelVer1(uint8* p, CColModel& colModel)
{
    typedef struct
    {
        float radius;
        CVector centre;
        uint8 surfaceType;
        uint8 pieceType;
        uint8 audioType;
        uint8 lighting;
    } FileColSphere;

    typedef struct
    {
        CVector min;
        CVector max;
        uint8 surfaceType;
        uint8 pieceType;
        uint8 audioType;
        uint8 lighting;
    } FileColBox;

    typedef struct
    {
        int32 indices[3];
        uint8 surfaceType;
        uint8 pieceType;
        uint8 audioType;
        uint8 lighting;
    } FileColTriangle;

    int32 i;

    colModel.GetBoundSphere().m_fRadius = *(float*)p;
    p += sizeof(float);
    colModel.GetBoundSphere().m_vecCentre = *(CVector*)p;
    p += sizeof(CVector);
    colModel.GetBoundBox().m_vecMin = *(CVector*)p;
    p += sizeof(CVector);
    colModel.GetBoundBox().m_vecMax = *(CVector*)p;
    p += sizeof(CVector);

    CCollisionData* pColData = new CCollisionData;
    colModel.m_pColData = pColData;

    pColData->m_nNoOfSpheres = *(int32*)p;
    p += sizeof(int32);
    if (pColData->m_nNoOfSpheres > 0)
    {
        pColData->m_pSphereArray = (CColSphere*)CMemoryMgr::Malloc(pColData->m_nNoOfSpheres * sizeof(CColSphere), 0);

        for (i = 0; i < pColData->m_nNoOfSpheres; i++)
        {
            FileColSphere* pSphere = (FileColSphere*)p;
            pColData->m_pSphereArray[i].Set(pSphere->radius, pSphere->centre, pSphere->surfaceType, pSphere->pieceType, pSphere->lighting);
            p += sizeof(FileColSphere);
        }
    }
    else
        pColData->m_pSphereArray = NULL;

    pColData->m_nNoOfLines = *(int32*)p;
    p += sizeof(int32);
    // the lines (two CVectors each) are skipped: the game keeps none
    if (pColData->m_nNoOfLines > 0)
        p += pColData->m_nNoOfLines * 2 * sizeof(CVector);
    pColData->m_nNoOfLines = 0;
    pColData->m_pLineArray = NULL;

    pColData->m_nNoOfBoxes = *(int32*)p;
    p += sizeof(int32);
    if (pColData->m_nNoOfBoxes > 0)
    {
        pColData->m_pBoxArray = (CColBox*)CMemoryMgr::Malloc(pColData->m_nNoOfBoxes * sizeof(CColBox), 0);

        for (i = 0; i < pColData->m_nNoOfBoxes; i++)
        {
            FileColBox* pBox = (FileColBox*)p;
            pColData->m_pBoxArray[i].Set(pBox->min, pBox->max, pBox->surfaceType, pBox->pieceType, pBox->lighting);
            p += sizeof(FileColBox);
        }
    }
    else
        pColData->m_pBoxArray = NULL;

    int32 nNoOfTriangleVectors = *(int32*)p;
    p += sizeof(int32);
    if (nNoOfTriangleVectors > 0)
    {
        pColData->m_pTriCompressedVectorArray = (CollisionVector*)CMemoryMgr::Malloc(nNoOfTriangleVectors * sizeof(CompressedVector), 0);

        for (i = 0; i < nNoOfTriangleVectors; i++)
        {
            CompressTranslationVector(pColData->m_pTriCompressedVectorArray[i], *(CVector*)p);
            p += sizeof(CVector);
        }
    }
    else
        pColData->m_pTriCompressedVectorArray = NULL;

    pColData->m_nNoOfTriangles = *(int32*)p;
    p += sizeof(int32);
    if (pColData->m_nNoOfTriangles > 0)
    {
        pColData->m_pTriangleArray = (CColTriangle*)CMemoryMgr::Malloc(pColData->m_nNoOfTriangles * sizeof(CColTriangle), 0);

        for (i = 0; i < pColData->m_nNoOfTriangles; i++)
        {
            FileColTriangle* pTri = (FileColTriangle*)p;
            pColData->m_pTriangleArray[i].Set(pTri->indices[0], pTri->indices[1], pTri->indices[2], pTri->surfaceType, pTri->lighting);
            p += sizeof(FileColTriangle);
        }
    }
    else
        pColData->m_pTriangleArray = NULL;

    pColData->m_hasShadowTris = false;
    pColData->m_pShadTriangleArray = NULL;
    pColData->m_pTriCompressedShadVectorArray = NULL;
    pColData->m_nNoOfShadTriangleVerts = 0;

    if (pColData->m_nNoOfSpheres != 0 || pColData->m_nNoOfBoxes != 0 || pColData->m_nNoOfTriangles != 0)
        colModel.m_hasCollisionVolumes = true;
}

bool CColLoader::IsColTag(uint32 tag)
{
    return tag == COL_FILE_TAG_COLL || tag == COL_FILE_TAG_COL2 || tag == COL_FILE_TAG_COL3 || tag == COL_FILE_TAG_COL4;
}

bool CColLoader::LoadModel(uint32 tag, uint8* pData, uint32 size, CColModel& colModel)
{
    switch (tag)
    {
        case COL_FILE_TAG_COLL:
            LoadModelVer1(pData, colModel);
            return true;
        case COL_FILE_TAG_COL2:
            return LoadModelVer2(pData, size, COL2_MODEL_SIZE, colModel);
        case COL_FILE_TAG_COL3:
            return LoadModelVer2(pData, size, COL3_MODEL_SIZE, colModel);
        case COL_FILE_TAG_COL4:
            return LoadModelVer2(pData, size, COL4_MODEL_SIZE, colModel);
    }
    return false;
}

struct tColRecord
{
    tColHeader header;
    char name[COL_NAME_LENGTH + 1];
    uint8* pData;
    uint32 dataSize;
};

// an unknown or broken record ends the file
static bool SetRecordHeader(tColRecord& record)
{
    if (!CColLoader::IsColTag(record.header.tag) || record.header.size < COL_HEADER_SIZE_COUNTED)
        return false;

    memcpy(record.name, record.header.name, COL_NAME_LENGTH);
    record.name[COL_NAME_LENGTH] = '\0';
    record.dataSize = record.header.size - COL_HEADER_SIZE_COUNTED;
    return true;
}

static bool ReadRecord(uint8*& pBuffer, uint32& size, tColRecord& record)
{
    if (size < sizeof(tColHeader))
        return false;

    memcpy(&record.header, pBuffer, sizeof(tColHeader));
    pBuffer += sizeof(tColHeader);
    size -= sizeof(tColHeader);

    if (!SetRecordHeader(record) || record.dataSize > size)
        return false;

    record.pData = pBuffer;
    pBuffer += record.dataSize;
    size -= record.dataSize;
    return true;
}

static CBaseModelInfo* GetModelById(const SColRecord& record)
{
    if (record.modelId >= NUM_STOCK_MODEL_INFOS)
        return NULL;

    CBaseModelInfo* pModel = CModelInfo::GetModelInfo(record.modelId);
    return pModel && pModel->GetHashKey() == CKeyGen::GetUppercaseKey(record.name) ? pModel : NULL;
}

static void LoadRecord(const tColRecord& record, CColModel& colModel, int32 slot)
{
    CColLoader::LoadModel(record.header.tag, record.pData, record.dataSize, colModel);
    colModel.SetLevel(slot);
}

static CColModel& GetOrAddColModel(CBaseModelInfo* pModel)
{
    if (!pModel->HasColModel())
        pModel->SetColModel(new CColModel, true);
    return pModel->GetColModel();
}

// optimisation: a slot's models by their names' keys. sa-mp's collision file has no ids of its own, and its models' go from
// 3781 to 19999: looking through them for each of the 1457 records took 10 ms
class CModelsByName
{
public:
    CModelsByName(int32 first, int32 last) : m_nFirst(first), m_aHeads(NUM_CHAINS, -1), m_aNext(MAX(last - first + 1, 0), -1)
    {
        // from the last one, so of those with the same name the first is found
        for (int32 i = last; i >= first; i--)
        {
            CBaseModelInfo* pModel = CModelInfo::GetModelInfo(i);
            if (!pModel)
                continue;

            int32& head = m_aHeads[pModel->GetHashKey() % NUM_CHAINS];
            m_aNext[i - first] = head;
            head = i;
        }
    }

    CBaseModelInfo* Find(const char* pName) const
    {
        uint32 hashKey = CKeyGen::GetUppercaseKey(pName);
        for (int32 i = m_aHeads[hashKey % NUM_CHAINS]; i != -1; i = m_aNext[i - m_nFirst])
        {
            CBaseModelInfo* pModel = CModelInfo::GetModelInfo(i);
            if (pModel->GetHashKey() == hashKey)
                return pModel;
        }
        return NULL;
    }

private:
    static constexpr int32 NUM_CHAINS = 4096;

    int32 m_nFirst;
    std::vector<int32> m_aHeads;
    std::vector<int32> m_aNext;
};

std::vector<SColRecord> CColLoader::ReadFile(uint8* pBuffer, uint32 size)
{
    std::vector<SColRecord> aRecords;
    tColRecord record;
    while (ReadRecord(pBuffer, size, record))
    {
        SColRecord read;
        read.modelId = record.header.modelId;
        StrCopy(read.name, record.name);
        read.bRead = LoadModel(record.header.tag, record.pData, record.dataSize, read.model);
        aRecords.push_back(std::move(read));
    }
    return aRecords;
}

static void SetRecord(SColRecord& record, CColModel& colModel, int32 slot)
{
    if (record.bRead)
        colModel.Take(record.model);
    colModel.SetLevel(slot);
}

void CColLoader::AddToModels(std::vector<SColRecord>& aRecords, int32 slot)
{
    std::optional<CModelsByName> models;
    for (SColRecord& record : aRecords)
    {
        CBaseModelInfo* pModel = GetModelById(record);
        if (!pModel)
        {
            if (!models)
                models.emplace(CColStore::GetFirstModel(slot), CColStore::GetLastModel(slot));
            pModel = models->Find(record.name);
        }

        if (!pModel || !pModel->DoesItOwnTheColModel())
            continue;

        SetRecord(record, GetOrAddColModel(pModel), slot);

        if (pModel->GetModelType() == MI_TYPE_ATOMIC)
            CPlantMgr::SetPlantFriendlyFlagInAtomicMI((CAtomicModelInfo*)pModel);
    }
}

void CColLoader::AddToModelsFirstTime(std::vector<SColRecord>& aRecords, int32 slot)
{
    for (SColRecord& record : aRecords)
    {
        int32 modelId = record.modelId;
        CBaseModelInfo* pModel = GetModelById(record);
        if (!pModel)
            pModel = CModelInfo::GetModelInfo(record.name, &modelId);

        if (!pModel)
            continue;

        CColStore::IncludeModelIndex(slot, modelId);

        if (!pModel->DoesItOwnTheColModel())
            continue;

        CColModel* pColModel = new CColModel;
        SetRecord(record, *pColModel, slot);
        pModel->SetColModel(pColModel, true);
    }
}

void CColLoader::LoadFile(const char* pFilename, int32 slot)
{
    static uint8 tempBuffer[COLFILE_MAX_MODEL_SIZE];

    // mod loader: a mod's file of that name
    FILE* fileId = CFileMgr::OpenFile(CModStreaming::FindLevelFile(pFilename), "rb");
    if (!fileId)
        return;

    tColRecord record;
    record.pData = tempBuffer;
    while (CFileMgr::Read(fileId, (char*)&record.header, sizeof(tColHeader)) == sizeof(tColHeader))
    {
        if (!SetRecordHeader(record) || record.dataSize > sizeof(tempBuffer))
            break;

        CFileMgr::Read(fileId, (char*)tempBuffer, record.dataSize);

        CBaseModelInfo* pModel = CModelInfo::GetModelInfo(record.name, NULL);
        if (pModel && pModel->DoesItOwnTheColModel())
            LoadRecord(record, GetOrAddColModel(pModel), slot);
    }

    CFileMgr::CloseFile(fileId);
}
