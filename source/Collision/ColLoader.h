#pragma once

#include "../Core/_types.h"
#include "ColModel.h"

#include <vector>

#define COL_FILE_TAG_COLL 0x4C4C4F43
#define COL_FILE_TAG_COL2 0x324C4F43
#define COL_FILE_TAG_COL3 0x334C4F43
#define COL_FILE_TAG_COL4 0x344C4F43

#define COL_NAME_LENGTH 22
#define COL_HEADER_SIZE_COUNTED 24            // the header's bytes that its size counts besides the model's: the name and the id

struct tColHeader
{
    uint32 tag;
    int32 size;
    char name[COL_NAME_LENGTH];
    uint16 modelId;
};
VALIDATE_SIZE(tColHeader, 32);

struct SColRecord
{
    uint16 modelId;
    char name[COL_NAME_LENGTH + 1];
    bool bRead;            // false for one too short for its version
    CColModel model;
};

class CColLoader
{
public:
    static bool IsColTag(uint32 tag);
    static bool LoadModel(uint32 tag, uint8* pData, uint32 size, CColModel& colModel);            // pData: the record past its header
    static void LoadFile(const char* pFilename, int32 slot);
    static std::vector<SColRecord> ReadFile(uint8* pBuffer, uint32 size);            // any thread may read them, the game gives them to the slot's models
    static void AddToModels(std::vector<SColRecord>& aRecords, int32 slot);
    static void AddToModelsFirstTime(std::vector<SColRecord>& aRecords, int32 slot);
};
