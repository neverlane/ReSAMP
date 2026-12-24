#pragma once

#include "_types.h"

#include <vector>

class CDirectory
{
public:
    struct DirectoryInfo
    {
        uint32 posn;
        uint16 size;
        uint16 realSize;
        char name[24];
    };

private:
    CDirectory::DirectoryInfo* m_pDirInfo;
    int32 m_size;
    int32 m_number;
    bool m_bOwnBuffer;

public:
    CDirectory();
    CDirectory(int32);
    ~CDirectory();
    void Init(int32 size, void* pBuffer);
    void AddItem(const CDirectory::DirectoryInfo& dirInfo);
    void ReadDirFile(const char* pFilename);
    // an image's directory, false if it can't be opened
    static bool ReadEntries(const char* pFilename, std::vector<DirectoryInfo>& entries);
    bool FindItem(const char* pFilename, uint32& posn, uint32& size);
    bool FindItem(uint32 key, uint32& posn, uint32& size);
    // the largest entry's size in sectors
    uint32 GetLargestItemSize() const;
    CDirectory::DirectoryInfo* FindItem(const char* pFilename);
    void Empty()
    {
        m_number = 0;
    }
    bool IsEmpty()
    {
        return m_number == 0;
    }
};
