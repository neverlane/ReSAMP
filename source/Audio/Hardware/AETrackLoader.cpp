// stream track loader
#include "AETrackLoader.h"

#include "../../Core/Exceptions.h"
#include "../../Core/FileMgr.h"
#include "../../Core/MemoryMgr.h"
#include "../../Core/Platform/platform.h"
#include "AEDataStream.h"
#include "AEModFiles.h"

#include <tracy/Tracy.hpp>

#include <stdio.h>
#include <string.h>

// GetFileSize's for a file just opened
static uint32 GetConfigFileSize(FILE* file)
{
    fseek(file, 0, SEEK_END);
    long size = ftell(file);
    fseek(file, 0, SEEK_SET);
    return size < 0 ? 0 : (uint32)size;
}

CAETrackLoader::CAETrackLoader() : m_bInitialised(false) {}

CAETrackLoader::~CAETrackLoader()
{
    if (m_bInitialised)
    {
        CMemoryMgr::Free(m_pTrackLookupTable);
        CMemoryMgr::Free(m_pStreamPackTable);
    }
}

bool CAETrackLoader::Initialise()
{
    if (!LoadStreamPackTable())
        FatalError("AUDIO\\CONFIG\\STRMPAKS.DAT is missing or wrong");

    if (!LoadTrackLookupTable())
        FatalError("AUDIO\\CONFIG\\TRAKLKUP.DAT is missing or wrong");

    // fix: the original had no sound at all without the first pack, a missing one is only silent
    m_bInitialised = true;

    return true;
}

bool CAETrackLoader::LoadStreamPackTable()
{
    uint32 dwSize;
    FILE* file = GameFOpen(g_pAEModFiles->GetConfigPath("AUDIO\\CONFIG\\STRMPAKS.DAT"), "rb");

    if (!file)
    {
        CFileMgr::LogOpenError("AUDIO\\CONFIG\\STRMPAKS.DAT");
        return false;
    }

    dwSize = GetConfigFileSize(file);

    m_pStreamPackTable = (tStreamPackFile*)CMemoryMgr::Malloc(dwSize, 0);

    dwSize = (uint32)fread(m_pStreamPackTable, 1, dwSize, file);

    fclose(file);

    m_numPacks = dwSize / sizeof(tStreamPackFile);

    return true;
}

bool CAETrackLoader::LoadTrackLookupTable()
{
    FILE* file = GameFOpen(g_pAEModFiles->GetConfigPath("AUDIO\\CONFIG\\TRAKLKUP.DAT"), "rb");

    if (!file)
    {
        CFileMgr::LogOpenError("AUDIO\\CONFIG\\TRAKLKUP.DAT");
        return false;
    }

    uint32 dwSize = GetConfigFileSize(file);

    m_pTrackLookupTable = (tTrackLookup*)CMemoryMgr::Malloc(dwSize, 0);

    // a short read has fewer tracks
    size_t numRead = fread(m_pTrackLookupTable, 1, dwSize, file);

    m_numTracks = (unsigned int)(numRead / sizeof(tTrackLookup));

    fclose(file);

    return true;
}

CAEDataStream* CAETrackLoader::GetDataStream(unsigned int TrackID)
{
    ZoneScopedN("CAETrackLoader::GetDataStream");

    char* fileName;

    if (TrackID >= m_numTracks)
        return NULL;

    if (m_pTrackLookupTable[TrackID].PackFile >= m_numPacks)
        return NULL;

    // from the root by its full path: the stream thread can't rely on the current dir
    fileName = new char[strlen(CFileMgr::GetRootDirectory()) + strlen(m_pStreamPackTable[m_pTrackLookupTable[TrackID].PackFile].BaseFilename) + 21];
    strcpy(fileName, CFileMgr::GetRootDirectory());
    strcat(fileName, "AUDIO\\STREAMS\\");

    strcat(fileName, m_pStreamPackTable[m_pTrackLookupTable[TrackID].PackFile].BaseFilename);

    // mod loader: the pack from a mod that has it
    if (const char* pModPack = g_pAEModFiles->GetStreamPackPath(m_pStreamPackTable[m_pTrackLookupTable[TrackID].PackFile].BaseFilename))
    {
        delete[] fileName;
        fileName = new char[strlen(pModPack) + 1];
        strcpy(fileName, pModPack);
    }

    CAEDataStream* stream = new CAEDataStream(TrackID, fileName, m_pTrackLookupTable[TrackID].FileOffset + sizeof(tTrackHeader), m_pTrackLookupTable[TrackID].NumBytes, true);

    if (!stream->Initialise())
    {
        if (stream)
            delete stream;

        stream = NULL;
    }

    return stream;
}
