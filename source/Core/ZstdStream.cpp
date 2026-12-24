#include "ZstdStream.h"

#include "FileMgr.h"
#include "_types.h"

#include <SDL3/SDL.h>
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

struct ZstdFrame
{
    uint64 posn; // in the unpacked data
    uint64 packedPosn;
    uint32 size;
    uint32 packedSize;
};

struct ZstdStream
{
    SDL_IOStream* pFile;
    ZSTD_DCtx* pContext;
    std::string path;
    std::vector<ZstdFrame> frames;
    std::vector<uint8> packed;
    // the last frame that was read in part: a large file is read in two halves
    std::vector<uint8> unpacked;
    const ZstdFrame* pUnpacked;
    Sint64 size;
    Sint64 posn;
};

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

static bool Unpack(ZstdStream* pStream, const ZstdFrame& frame, void* pDest)
{
    if (pStream->packed.size() < frame.packedSize)
        pStream->packed.resize(frame.packedSize);
    // the frame's checksum is checked too
    if (ReadAt(pStream->pFile, frame.packedPosn, pStream->packed.data(), frame.packedSize) &&
        ZSTD_decompressDCtx(pStream->pContext, pDest, frame.size, pStream->packed.data(), frame.packedSize) == frame.size)
        return true;
    CFileMgr::LogError("compressed image is broken at %llu: %s", (unsigned long long)frame.posn, pStream->path.c_str());
    return false;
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

    auto it = std::upper_bound(pStream->frames.begin(), pStream->frames.end(), (uint64)pStream->posn, [](uint64 posn, const ZstdFrame& frame) { return posn < frame.posn; });
    if (it != pStream->frames.begin())
        --it;
    for (; done < size && pStream->posn < pStream->size; ++it)
    {
        const ZstdFrame& frame = *it;
        size_t from = (size_t)(pStream->posn - frame.posn);
        size_t bytes = std::min(size - done, frame.size - from);

        if (pStream->pUnpacked != &frame && bytes == frame.size)
        {
            if (!Unpack(pStream, frame, &pDest[done]))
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
                if (!Unpack(pStream, frame, pStream->unpacked.data()))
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
    ZSTD_freeDCtx(pStream->pContext);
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
    pStream->pContext = ZSTD_createDCtx();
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
    return pResult;
}
