#include "ZstdStream.h"

#include "FileMgr.h"
#include "_types.h"

#include <SDL3/SDL.h>
#include <mutex>
#include <zstd.h>

#include <algorithm>
#include <string.h>
#include <string>
#include <vector>

// the table is a skippable frame at the file's end: its header, an entry per frame, then the footer
static constexpr uint32 SEEK_TABLE_FRAME_MAGIC = 0x184D2A5E;
static constexpr uint32 SEEK_TABLE_MAGIC = 0x8F92EAB1;
static constexpr uint32 SEEK_TABLE_HEADER_SIZE = 8;
static constexpr uint32 SEEK_TABLE_FOOTER_SIZE = 9;
static constexpr uint8 SEEK_TABLE_HAS_CHECKSUMS = 0x80;
// an image's largest file: its size is 16 bits of sectors
static constexpr uint32 MAX_FRAME_SIZE = 0x10000 * 2048;
static constexpr char STREAM_PROPERTY[] = "resamp.zstd";

struct ZstdFrame
{
    uint64 posn;            // in the unpacked data
    uint64 packedPosn;
    uint32 size;
    uint32 packedSize;
};

struct ZstdStream
{
    SDL_IOStream* pFile;
    std::mutex fileLock;
    std::string path;
    std::vector<ZstdFrame> frames;
    // the last frame that was read in part: a large file is read in two halves
    std::vector<uint8> unpacked;
    const ZstdFrame* pUnpacked;
    Sint64 size;
    Sint64 posn;
};

struct ZstdUnpacker
{
    ZSTD_DCtx* pContext;
    std::vector<uint8> packed;
    std::vector<uint8> unpacked;

    ZstdUnpacker() : pContext(ZSTD_createDCtx()) {}
    ~ZstdUnpacker()
    {
        ZSTD_freeDCtx(pContext);
    }
};

static thread_local ZstdUnpacker s_unpacker;

static uint32 ReadLE32(const uint8* p)
{
    return p[0] | p[1] << 8 | p[2] << 16 | (uint32)p[3] << 24;
}

static bool ReadAt(SDL_IOStream* pFile, uint64 posn, void* pDest, size_t size)
{
    return SDL_SeekIO(pFile, (Sint64)posn, SDL_IO_SEEK_SET) >= 0 && SDL_ReadIO(pFile, pDest, size) == size;
}

static bool ReadSeekTable(ZstdStream* pStream)
{
    Sint64 fileSize = SDL_GetIOSize(pStream->pFile);
    uint8 footer[SEEK_TABLE_FOOTER_SIZE];
    if (fileSize < SEEK_TABLE_HEADER_SIZE + SEEK_TABLE_FOOTER_SIZE || !ReadAt(pStream->pFile, fileSize - sizeof(footer), footer, sizeof(footer)) ||
        ReadLE32(&footer[5]) != SEEK_TABLE_MAGIC)
        return false;

    uint32 numFrames = ReadLE32(footer);
    uint32 entrySize = footer[4] & SEEK_TABLE_HAS_CHECKSUMS ? 12 : 8;
    uint64 tableSize = SEEK_TABLE_HEADER_SIZE + (uint64)numFrames * entrySize + SEEK_TABLE_FOOTER_SIZE;
    if (tableSize > (uint64)fileSize)
        return false;

    std::vector<uint8> table((size_t)tableSize);
    if (!ReadAt(pStream->pFile, fileSize - tableSize, table.data(), table.size()) || ReadLE32(table.data()) != SEEK_TABLE_FRAME_MAGIC ||
        ReadLE32(&table[4]) != tableSize - SEEK_TABLE_HEADER_SIZE)
        return false;

    uint64 posn = 0, packedPosn = 0;
    pStream->frames.reserve(numFrames);
    for (uint32 i = 0; i < numFrames; i++)
    {
        const uint8* pEntry = &table[SEEK_TABLE_HEADER_SIZE + (size_t)i * entrySize];
        ZstdFrame frame = {posn, packedPosn, ReadLE32(&pEntry[4]), ReadLE32(pEntry)};
        if (frame.size > MAX_FRAME_SIZE)
            return false;
        posn += frame.size;
        packedPosn += frame.packedSize;
        if (frame.size)
            pStream->frames.push_back(frame);
    }
    pStream->size = (Sint64)posn;
    return packedPosn == fileSize - tableSize;
}

static size_t FindFrame(const ZstdStream* pStream, uint64 posn)
{
    auto it = std::upper_bound(pStream->frames.begin(), pStream->frames.end(), posn, [](uint64 posn, const ZstdFrame& frame) { return posn < frame.posn; });
    return it == pStream->frames.begin() ? 0 : it - pStream->frames.begin() - 1;
}

// the frames from first to last, packed, into the thread's buffer: in one read, they follow each other
static bool ReadPacked(ZstdStream* pStream, const ZstdFrame& first, const ZstdFrame& last)
{
    size_t size = (size_t)(last.packedPosn + last.packedSize - first.packedPosn);
    if (s_unpacker.packed.size() < size)
        s_unpacker.packed.resize(size);

    bool bRead;
    {
        std::lock_guard<std::mutex> lock(pStream->fileLock);
        bRead = ReadAt(pStream->pFile, first.packedPosn, s_unpacker.packed.data(), size);
    }
    if (!bRead)
        CFileMgr::LogError("compressed image couldn't be read at %llu: %s", (unsigned long long)first.packedPosn, pStream->path.c_str());
    return bRead;
}

static bool Unpack(ZstdStream* pStream, const ZstdFrame& frame, const uint8* pPacked, void* pDest)
{
    // the frame's checksum is checked too
    if (ZSTD_decompressDCtx(s_unpacker.pContext, pDest, frame.size, pPacked, frame.packedSize) == frame.size)
        return true;
    CFileMgr::LogError("compressed image is broken at %llu: %s", (unsigned long long)frame.posn, pStream->path.c_str());
    return false;
}

static bool ReadFrame(ZstdStream* pStream, const ZstdFrame& frame, void* pDest)
{
    return ReadPacked(pStream, frame, frame) && Unpack(pStream, frame, s_unpacker.packed.data(), pDest);
}

uint64 ZstdGetFrameEnd(const ZstdStream* pStream, uint64 posn)
{
    if (posn >= (uint64)pStream->size)
        return (uint64)pStream->size;
    const ZstdFrame& frame = pStream->frames[FindFrame(pStream, posn)];
    return frame.posn + frame.size;
}

bool ZstdReadAt(ZstdStream* pStream, uint64 posn, void* pDest, size_t size)
{
    uint64 end = posn + size;
    if (end > (uint64)pStream->size)
        return false;
    if (size == 0)
        return true;

    size_t first = FindFrame(pStream, posn), last = FindFrame(pStream, end - 1);
    if (!ReadPacked(pStream, pStream->frames[first], pStream->frames[last]))
        return false;

    for (size_t i = first; i <= last; i++)
    {
        const ZstdFrame& frame = pStream->frames[i];
        const uint8* pPacked = &s_unpacker.packed[(size_t)(frame.packedPosn - pStream->frames[first].packedPosn)];
        uint64 from = std::max(frame.posn, posn), to = std::min(frame.posn + frame.size, end);
        uint8* pOut = (uint8*)pDest + (from - posn);
        if (to - from == frame.size)
        {
            if (!Unpack(pStream, frame, pPacked, pOut))
                return false;
            continue;
        }
        if (s_unpacker.unpacked.size() < frame.size)
            s_unpacker.unpacked.resize(frame.size);
        if (!Unpack(pStream, frame, pPacked, s_unpacker.unpacked.data()))
            return false;
        memcpy(pOut, &s_unpacker.unpacked[(size_t)(from - frame.posn)], (size_t)(to - from));
    }
    return true;
}

static Sint64 SDLCALL StreamSize(void* userdata)
{
    return ((ZstdStream*)userdata)->size;
}

static Sint64 SDLCALL StreamSeek(void* userdata, Sint64 offset, SDL_IOWhence whence)
{
    ZstdStream* pStream = (ZstdStream*)userdata;
    if (whence == SDL_IO_SEEK_CUR)
        offset += pStream->posn;
    else if (whence == SDL_IO_SEEK_END)
        offset += pStream->size;
    if (offset < 0)
        return -1;
    pStream->posn = offset;
    return offset;
}

static size_t SDLCALL StreamRead(void* userdata, void* ptr, size_t size, SDL_IOStatus* status)
{
    ZstdStream* pStream = (ZstdStream*)userdata;
    uint8* pDest = (uint8*)ptr;
    size_t done = 0;

    for (size_t i = FindFrame(pStream, (uint64)pStream->posn); done < size && pStream->posn < pStream->size; i++)
    {
        const ZstdFrame& frame = pStream->frames[i];
        size_t from = (size_t)(pStream->posn - frame.posn);
        size_t bytes = std::min(size - done, frame.size - from);

        if (pStream->pUnpacked != &frame && bytes == frame.size)
        {
            if (!ReadFrame(pStream, frame, &pDest[done]))
            {
                *status = SDL_IO_STATUS_ERROR;
                break;
            }
        }
        else
        {
            if (pStream->pUnpacked != &frame)
            {
                pStream->pUnpacked = NULL;
                if (pStream->unpacked.size() < frame.size)
                    pStream->unpacked.resize(frame.size);
                if (!ReadFrame(pStream, frame, pStream->unpacked.data()))
                {
                    *status = SDL_IO_STATUS_ERROR;
                    break;
                }
                pStream->pUnpacked = &frame;
            }
            memcpy(&pDest[done], &pStream->unpacked[from], bytes);
        }
        done += bytes;
        pStream->posn += bytes;
    }

    if (done < size && *status != SDL_IO_STATUS_ERROR)
        *status = SDL_IO_STATUS_EOF;
    return done;
}

static bool SDLCALL StreamClose(void* userdata)
{
    ZstdStream* pStream = (ZstdStream*)userdata;
    SDL_CloseIO(pStream->pFile);
    delete pStream;
    return true;
}

SDL_IOStream* ZstdIOFromFile(const char* path)
{
    SDL_IOStream* pFile = SDL_IOFromFile(path, "rb");
    if (!pFile)
        return NULL;

    ZstdStream* pStream = new ZstdStream();
    pStream->pFile = pFile;
    pStream->path = path;
    if (!ReadSeekTable(pStream))
    {
        CFileMgr::LogError("compressed image has no seek table or is cut short, imgzst makes them: %s", path);
        StreamClose(pStream);
        return NULL;
    }

    SDL_IOStreamInterface iface;
    SDL_INIT_INTERFACE(&iface);
    iface.size = StreamSize;
    iface.seek = StreamSeek;
    iface.read = StreamRead;
    iface.close = StreamClose;
    SDL_IOStream* pResult = SDL_OpenIO(&iface, pStream);
    if (!pResult)
        StreamClose(pStream);
    else
        SDL_SetPointerProperty(SDL_GetIOProperties(pResult), STREAM_PROPERTY, pStream);
    return pResult;
}

ZstdStream* ZstdFromIO(SDL_IOStream* pStream)
{
    return (ZstdStream*)SDL_GetPointerProperty(SDL_GetIOProperties(pStream), STREAM_PROPERTY, NULL);
}
