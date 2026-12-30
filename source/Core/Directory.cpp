#include "Directory.h"

#include "CdStream.h"
#include "FileMgr.h"
#include "KeyGen.h"
#include "Maths/Maths.h"

#include <SDL3/SDL_iostream.h>

#include <stdio.h>
#include <string.h>

CDirectory::CDirectory()
{
    m_number = 0;
    m_size = 0;
    m_pDirInfo = NULL;
}

CDirectory::CDirectory(int32 size)
{
    m_size = size;
    m_number = 0;
    m_pDirInfo = new DirectoryInfo[size];
    m_bOwnBuffer = true;
}

CDirectory::~CDirectory()
{
    if (m_pDirInfo && m_bOwnBuffer)
        delete[] m_pDirInfo;
}

void CDirectory::Init(int32 size, void* pBuffer)
{
    m_number = 0;
    m_size = size;
    m_pDirInfo = (DirectoryInfo*)pBuffer;
    m_bOwnBuffer = false;
}

void CDirectory::AddItem(const CDirectory::DirectoryInfo& dirInfo)
{
    if (m_number < m_size)
        m_pDirInfo[m_number++] = dirInfo;
    else
        CFileMgr::LogError("directory is full (%d entries), the rest are left out", m_size);
}

// A .dir/.img directory: a 4-byte tag, the entry count, then the entries
bool CDirectory::ReadEntries(const char* pFilename, std::vector<DirectoryInfo>& entries)
{
    entries.clear();
    SDL_IOStream* pStream = CdStream::OpenImage(pFilename);
    if (!pStream)
    {
        CFileMgr::LogOpenError(pFilename);
        return false;
    }

    char tag[5] = "";
    int32 numEntries = 0;
    SDL_ReadIO(pStream, tag, 4);
    SDL_ReadIO(pStream, &numEntries, sizeof(numEntries));
    if (strcmp(tag, "VER2") != 0)
    {
        CFileMgr::LogError("image isn't a VER2 archive: %s", pFilename);
        numEntries = 0;
    }

    // no more than the file can hold
    int64 maxEntries = MAX((int64)SDL_GetIOSize(pStream) - 8, (int64)0) / (int64)sizeof(DirectoryInfo);
    if (numEntries > 0)
    {
        entries.resize((size_t)MIN((int64)numEntries, maxEntries));
        size_t numRead = entries.empty() ? 0 : SDL_ReadIO(pStream, entries.data(), entries.size() * sizeof(DirectoryInfo)) / sizeof(DirectoryInfo);
        entries.resize(numRead);
        if (numRead != (size_t)numEntries)
            CFileMgr::LogError("image's directory is cut short: %s", pFilename);
    }
    SDL_CloseIO(pStream);
    return true;
}

void CDirectory::ReadDirFile(const char* pFilename)
{
    std::vector<DirectoryInfo> entries;
    ReadEntries(pFilename, entries);
    for (const DirectoryInfo& entry : entries)
        AddItem(entry);
}

CDirectory::DirectoryInfo* CDirectory::FindItem(const char* pFilename)
{
    int32 i;
    for (i = 0; i < m_number; i++)
    {
        if (!StrICmp(m_pDirInfo[i].name, pFilename))
            return &m_pDirInfo[i];
    }
    return NULL;
}

bool CDirectory::FindItem(const char* pFilename, uint32& posn, uint32& size)
{
    DirectoryInfo* pDirInfo = FindItem(pFilename);
    if (pDirInfo)
    {
        size = pDirInfo->size;
        posn = pDirInfo->posn;
        return true;
    }
    return false;
}

uint32 CDirectory::GetLargestItemSize() const
{
    uint32 largest = 0;
    for (int32 i = 0; i < m_number; i++)
        largest = MAX(largest, (uint32)m_pDirInfo[i].size);
    return largest;
}

bool CDirectory::FindItem(uint32 key, uint32& posn, uint32& size)
{
    int32 i;
    for (i = 0; i < m_number; i++)
    {
        uint32 key2 = CKeyGen::GetUppercaseKey(m_pDirInfo[i].name);
        if (key == key2)
        {
            size = m_pDirInfo[i].size;
            posn = m_pDirInfo[i].posn;
            return true;
        }
    }
    return false;
}
