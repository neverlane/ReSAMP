#include "AEDataStream.h"

#include "../../Core/FileMgr.h"
#include "../../Core/Maths/Maths.h"
#include "../../Core/Platform/platform.h"
#include "AEStreamTransformer.h"

CAEStreamTransformer AEStreamTransformer;

// what GetFileSize and SetFilePointer give on failure
#define INVALID_FILE_POSITION 0xffffffffu

// GetFileSize's: the file's size without moving it
static unsigned int GetStreamFileSize(FILE* file)
{
    if (!file)
        return INVALID_FILE_POSITION;
    long current = ftell(file);
    if (current < 0 || fseek(file, 0, SEEK_END) != 0)
        return INVALID_FILE_POSITION;
    long size = ftell(file);
    fseek(file, current, SEEK_SET);
    return size < 0 ? INVALID_FILE_POSITION : (unsigned int)size;
}

// SetFilePointer's: the new position, INVALID_FILE_POSITION when the move fails
static unsigned int SetStreamFilePointer(FILE* file, long pos, int whence)
{
    if (!file || fseek(file, pos, whence) != 0)
        return INVALID_FILE_POSITION;
    long position = ftell(file);
    return position < 0 ? INVALID_FILE_POSITION : (unsigned int)position;
}

CAEDataStream::CAEDataStream(int ID, char* file, int start, int size, bool encrypted) :
    m_File(NULL), m_bInitialised(false), m_pFileName(file), m_ID(ID), m_start(start), m_size(size), m_cur(0), m_cRefs(1), m_bEncrypted(encrypted)
{}

CAEDataStream::~CAEDataStream()
{
    if (m_bInitialised)
        Close();

    if (m_pFileName)
    {
        delete[] m_pFileName;
        m_pFileName = NULL;
    }
}

size_t CAEDataStream::FillBuffer(void* dest, size_t destSize)
{
    // what's left of the track: radio tracks are slices of one archive, a read past the end took the next one's data
    uint32 end = m_start + m_size;
    uint32 toRead = m_cur >= end ? 0 : MIN((uint32)destSize, end - m_cur);

    // ReadFile's on a handle that didn't open: nothing read
    size_t bytes = m_File ? fread(dest, 1, toRead, m_File) : 0;

    if (m_bEncrypted)
        AEStreamTransformer.TransformBuffer(dest, (uint32)bytes, m_cur);

    m_cur += (uint32)bytes;

    return bytes;
}

long CAEDataStream::GetCurrentPosition()
{
    return SetStreamFilePointer(m_File, 0, SEEK_CUR) - m_start;
}

int CAEDataStream::Seek(long pos, int whence)
{
    switch (whence)
    {
        case SEEK_SET:
            pos += m_start;
            break;
        case SEEK_END:
            pos = m_size + m_start - pos;
            whence = SEEK_SET;
            break;
    }

    m_cur = SetStreamFilePointer(m_File, pos, whence);

    return m_cur - m_start;
}

void CAEDataStream::Close()
{
    m_bInitialised = false;
    if (m_File)
        fclose(m_File);
    m_File = NULL;
}

bool CAEDataStream::Initialise()
{
    if (m_bInitialised)
        return true;

    bool ret = false;

    m_File = GameFOpen(m_pFileName, "rb");

    if (m_File)
    {
        Seek(0, SEEK_SET);
        ret = true;
        m_bInitialised = true;
    }
    else
        CFileMgr::LogOpenError(m_pFileName);

    if (m_File && m_size == 0)
        m_size = GetStreamFileSize(m_File);

    return ret;
}

unsigned long CAEDataStream::AddRef()
{
    return ++m_cRefs;
}

unsigned long CAEDataStream::Release()
{
    if (--m_cRefs == 0)
    {
        delete this;
        return 0;
    }

    return 0xbad;
}
