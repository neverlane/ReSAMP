#pragma once

#include <atomic>

#include <stddef.h>
#include <stdio.h>

// no IStream, and a stdio file in place of the Win32 one
class CAEDataStream
{
    FILE* m_File;
    char* m_pFileName;
    bool m_bInitialised;
    unsigned int m_cur;
    unsigned int m_start;
    unsigned int m_size;

public:
    // public: the decoders' GetStreamID read it directly
    int m_ID;

private:
    bool m_bEncrypted;
    std::atomic<long> m_cRefs;

public:
    CAEDataStream(int ID, char* pFileName, int start, int size, bool bEncrypted);
    ~CAEDataStream();
    size_t FillBuffer(void* dest, size_t destSize);
    long GetCurrentPosition();
    // whence is SEEK_SET, SEEK_CUR or SEEK_END (FILE_BEGIN, FILE_CURRENT and FILE_END's values)
    int Seek(long pos, int whence);
    void Close();
    bool Initialise();
    int GetID()
    {
        return m_ID;
    }

    // IUnknown's reference count, kept without the interface
    unsigned long AddRef();
    unsigned long Release();
};
