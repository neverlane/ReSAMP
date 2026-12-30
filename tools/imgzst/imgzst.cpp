// packs .img archives into .img.zst, which the game reads when the .img isn't there, and back.
// the format is zstd's seekable one, with frames of its own for each of the image's files, so "zstd -d" unpacks it as well
#include "rdo.h"

#include <atomic>
#include <filesystem>
#include <fstream>
#include <stdint.h>
#include <thread>
#include <zstd.h>

#include <algorithm>
#include <functional>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

namespace fs = std::filesystem;

static const uint64_t SECTOR_SIZE = 2048;
static const uint32_t SEEK_TABLE_FRAME_MAGIC = 0x184D2A5E;
static const uint32_t SEEK_TABLE_MAGIC = 0x8F92EAB1;
// what the files on their way take at once
static const uint64_t BATCH_SIZE = 64 << 20;
// a larger file is cut into frames of that size, the game unpacks them on several cores at once
static const uint64_t MAX_FRAME_SIZE = 128 << 10;

struct DirEntry
{
    uint32_t posn;
    uint16_t size;
    uint16_t realSize;
    char name[24];
};

struct Frame
{
    uint64_t posn, packedPosn;
    uint32_t size, packedSize;
    bool bContinued = false;            // the frame before is of the same file
};

typedef std::vector<char> Buffer;

static bool ReadAt(std::ifstream& file, uint64_t posn, void* pDest, size_t size)
{
    file.clear();
    file.seekg((std::streamoff)posn);
    file.read((char*)pDest, (std::streamsize)size);
    return (size_t)file.gcount() == size;
}

static void ForEach(size_t count, int numThreads, const std::function<void(size_t)>& func)
{
    std::atomic<size_t> next{0};
    auto run = [&] {
        for (size_t i; (i = next++) < count;)
            func(i);
    };
    std::vector<std::thread> threads;
    for (int i = 1; i < numThreads; i++)
        threads.emplace_back(run);
    run();
    for (std::thread& thread : threads)
        thread.join();
}

// the frames from first on that go in one batch
static size_t GetBatchEnd(const std::vector<Frame>& frames, size_t first)
{
    size_t end = first;
    for (uint64_t size = 0; end < frames.size() && size < BATCH_SIZE; end++)
        size += frames[end].size;
    // with a file as a whole
    while (end < frames.size() && frames[end].bContinued)
        end++;
    return end;
}

// where the image is cut: at each file's start and end, what's between them (the directory, the gaps) is kept
static bool GetFrames(std::ifstream& file, uint64_t fileSize, std::vector<Frame>& frames)
{
    char tag[4];
    uint32_t numEntries;
    if (!ReadAt(file, 0, tag, 4) || memcmp(tag, "VER2", 4) != 0 || !ReadAt(file, 4, &numEntries, 4) || 8 + (uint64_t)numEntries * sizeof(DirEntry) > fileSize)
        return false;
    std::vector<DirEntry> entries(numEntries);
    if (numEntries && !ReadAt(file, 8, entries.data(), numEntries * sizeof(DirEntry)))
        return false;

    std::vector<uint64_t> cuts = {0, fileSize};
    for (const DirEntry& entry : entries)
    {
        cuts.push_back(std::min(entry.posn * SECTOR_SIZE, fileSize));
        cuts.push_back(std::min((entry.posn + (uint64_t)entry.size) * SECTOR_SIZE, fileSize));
    }
    std::sort(cuts.begin(), cuts.end());
    for (size_t i = 1; i < cuts.size(); i++)
    {
        for (uint64_t posn = cuts[i - 1]; posn < cuts[i];)
        {
            uint32_t size = (uint32_t)std::min(cuts[i] - posn, MAX_FRAME_SIZE);
            frames.push_back({posn, 0, size, 0, posn != cuts[i - 1]});
            posn += size;
        }
    }
    return true;
}

static void WriteLE32(std::ofstream& out, uint32_t value)
{
    char bytes[4] = {(char)value, (char)(value >> 8), (char)(value >> 16), (char)(value >> 24)};
    out.write(bytes, 4);
}

static uint32_t ReadLE32(const char* pData)
{
    const uint8_t* p = (const uint8_t*)pData;
    return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24;
}

static bool Pack(std::ifstream& in, uint64_t fileSize, const fs::path& outPath, int level, float rdoLevel, int numThreads)
{
    std::vector<Frame> frames;
    if (!GetFrames(in, fileSize, frames))
    {
        printf("  it isn't a VER2 archive\n");
        return false;
    }

    std::ofstream out(outPath, std::ios::binary | std::ios::trunc);
    for (size_t first = 0; first < frames.size();)
    {
        size_t end = GetBatchEnd(frames, first);
        std::vector<Buffer> packed(end - first);
        // the frames go one after another
        const uint64_t batchPosn = frames[first].posn;
        Buffer data((size_t)(frames[end - 1].posn + frames[end - 1].size - batchPosn));
        if (!ReadAt(in, batchPosn, data.data(), data.size()))
        {
            printf("\n  it couldn't be read\n");
            return false;
        }
        if (rdoLevel > 0.0f)
        {
            std::vector<RdoPart> parts;
            for (size_t i = first; i < end;)
            {
                uint8_t* pFile = (uint8_t*)&data[(size_t)(frames[i].posn - batchPosn)];
                size_t size = frames[i].size;
                while (++i < end && frames[i].bContinued)
                    size += frames[i].size;
                RdoFindParts(pFile, size, MAX_FRAME_SIZE, parts);
            }
            ForEach(parts.size(), numThreads, [&](size_t i) { RdoProcess(parts[i], rdoLevel); });
        }
        std::atomic<bool> bOk{true};
        ForEach(packed.size(), numThreads, [&](size_t i) {
            const Frame& frame = frames[first + i];
            ZSTD_CCtx* pContext = ZSTD_createCCtx();
            ZSTD_CCtx_setParameter(pContext, ZSTD_c_compressionLevel, level);
            ZSTD_CCtx_setParameter(pContext, ZSTD_c_checksumFlag, 1);
            packed[i].resize(ZSTD_compressBound(frame.size));
            size_t size = ZSTD_compress2(pContext, packed[i].data(), packed[i].size(), &data[(size_t)(frame.posn - batchPosn)], frame.size);
            if (ZSTD_isError(size))
                bOk = false;
            else
                packed[i].resize(size);
            ZSTD_freeCCtx(pContext);
        });
        if (!bOk)
        {
            printf("\n  it couldn't be packed\n");
            return false;
        }
        for (size_t i = 0; i < packed.size(); i++)
        {
            frames[first + i].packedSize = (uint32_t)packed[i].size();
            out.write(packed[i].data(), (std::streamsize)packed[i].size());
        }
        first = end;
        printf("\r  packed %zu of %zu frames", first, frames.size());
        fflush(stdout);
    }

    WriteLE32(out, SEEK_TABLE_FRAME_MAGIC);
    WriteLE32(out, (uint32_t)(frames.size() * 8 + 9));
    for (const Frame& frame : frames)
    {
        WriteLE32(out, frame.packedSize);
        WriteLE32(out, frame.size);
    }
    WriteLE32(out, (uint32_t)frames.size());
    out.put(0);
    WriteLE32(out, SEEK_TABLE_MAGIC);
    out.close();
    printf("\n");
    if (!out)
        printf("  it couldn't be written, is the disk full?\n");
    return (bool)out;
}

static bool ReadSeekTable(std::ifstream& in, uint64_t fileSize, std::vector<Frame>& frames)
{
    char footer[9];
    if (fileSize < 17 || !ReadAt(in, fileSize - 9, footer, 9) || ReadLE32(&footer[5]) != SEEK_TABLE_MAGIC || footer[4] != 0)
        return false;
    uint32_t numFrames = ReadLE32(footer);
    uint64_t tableSize = 8 + numFrames * (uint64_t)8 + 9;
    if (tableSize > fileSize)
        return false;
    Buffer table((size_t)tableSize);
    if (!ReadAt(in, fileSize - tableSize, table.data(), table.size()) || ReadLE32(table.data()) != SEEK_TABLE_FRAME_MAGIC)
        return false;
    uint64_t posn = 0, packedPosn = 0;
    for (uint32_t i = 0; i < numFrames; i++)
    {
        Frame frame = {posn, packedPosn, ReadLE32(&table[8 + i * (size_t)8 + 4]), ReadLE32(&table[8 + i * (size_t)8])};
        frames.push_back(frame);
        posn += frame.size;
        packedPosn += frame.packedSize;
    }
    return packedPosn == fileSize - tableSize;
}

// unpacks the whole file and gives it out in order, false when it's broken or func says so
static bool Unpack(const fs::path& path, int numThreads, uint64_t& size, const std::function<bool(const Frame&, const Buffer&)>& func)
{
    std::ifstream in(path, std::ios::binary);
    std::vector<Frame> frames;
    if (!in || !ReadSeekTable(in, fs::file_size(path), frames))
        return false;
    size = frames.empty() ? 0 : frames.back().posn + frames.back().size;
    for (size_t first = 0; first < frames.size();)
    {
        size_t end = GetBatchEnd(frames, first);
        std::vector<Buffer> data(end - first), packed(end - first);
        for (size_t i = 0; i < data.size(); i++)
        {
            packed[i].resize(frames[first + i].packedSize);
            if (!ReadAt(in, frames[first + i].packedPosn, packed[i].data(), packed[i].size()))
                return false;
        }
        std::atomic<bool> bOk{true};
        ForEach(data.size(), numThreads, [&](size_t i) {
            data[i].resize(frames[first + i].size);
            if (ZSTD_decompress(data[i].data(), data[i].size(), packed[i].data(), packed[i].size()) != data[i].size())
                bOk = false;
        });
        if (!bOk)
            return false;
        for (size_t i = 0; i < data.size(); i++)
        {
            if (!func(frames[first + i], data[i]))
                return false;
        }
        first = end;
    }
    return true;
}

// with rdo it isn't the original anymore, then only zstd's checksums are checked
static bool Verify(std::ifstream& original, uint64_t originalSize, const fs::path& path, bool bRdo, int numThreads)
{
    uint64_t size = 0;
    Buffer expected;
    return Unpack(path, numThreads, size,
                  [&](const Frame& frame, const Buffer& data) {
                      if (bRdo)
                          return true;
                      expected.resize(data.size());
                      return ReadAt(original, frame.posn, expected.data(), expected.size()) && expected == data;
                  }) &&
           size == originalSize;
}

static bool ProcessFile(const fs::path& path, bool bUnpack, int level, float rdoLevel, int numThreads)
{
    printf("%s\n", path.string().c_str());

    std::ifstream in(path, std::ios::binary);
    if (!in)
    {
        printf("  it couldn't be opened\n");
        return false;
    }

    fs::path outPath = path;
    if (bUnpack)
    {
        if (path.extension() != ".zst")
        {
            printf("  it isn't a .zst\n");
            return false;
        }
        outPath.replace_extension();
    }
    else
        outPath += ".zst";
    if (fs::exists(outPath))
    {
        printf("  %s is there already\n", outPath.string().c_str());
        return false;
    }

    // under another name until it's whole
    fs::path tempPath = outPath;
    tempPath += ".tmp";
    uint64_t size = fs::file_size(path);
    bool bOk;
    if (bUnpack)
    {
        in.close();
        std::ofstream out(tempPath, std::ios::binary | std::ios::trunc);
        uint64_t unpackedSize;
        bOk = Unpack(path, numThreads, unpackedSize, [&](const Frame&, const Buffer& data) { return (bool)out.write(data.data(), (std::streamsize)data.size()); });
        out.close();
        if (!bOk || !out)
        {
            printf("  it's broken, or the disk is full\n");
            bOk = false;
        }
    }
    else
    {
        bOk = Pack(in, size, tempPath, level, rdoLevel, numThreads);
        if (bOk && !Verify(in, size, tempPath, rdoLevel > 0.0f, numThreads))
        {
            printf("  what was packed isn't the same as the original\n");
            bOk = false;
        }
    }

    std::error_code error;
    if (!bOk)
    {
        fs::remove(tempPath, error);
        return false;
    }
    fs::rename(tempPath, outPath, error);
    if (error)
    {
        printf("  %s couldn't be written\n", outPath.string().c_str());
        return false;
    }
    printf("  %.1f -> %.1f mb%s\n", size / 1048576.0, fs::file_size(outPath) / 1048576.0, bUnpack ? "" : rdoLevel > 0.0f ? ", checked" : ", checked against the original");
    return true;
}

int main(int argc, char** argv)
{
    bool bUnpack = false;
    int level = 19;
    float rdoLevel = 0.0f;
    int numThreads = std::max(1, (int)std::thread::hardware_concurrency());
    std::vector<fs::path> paths;
    for (int i = 1; i < argc; i++)
    {
        if (!strcmp(argv[i], "-d"))
            bUnpack = true;
        else if (!strcmp(argv[i], "-l") && i + 1 < argc)
            level = std::clamp(atoi(argv[++i]), 1, ZSTD_maxCLevel());
        else if (!strcmp(argv[i], "--rdo") && i + 1 < argc)
            rdoLevel = (float)atof(argv[++i]);
        else if (!strcmp(argv[i], "-t") && i + 1 < argc)
            numThreads = std::max(1, atoi(argv[++i]));
        else
            paths.push_back(argv[i]);
    }
    if (paths.empty())
    {
        printf("imgzst [-l level] [--rdo level] [-t threads] file.img...   packs into file.img.zst\n"
               "imgzst -d [-t threads] file.img.zst...                     unpacks back into file.img\n\n"
               "the game reads a .img.zst when the .img isn't there. nothing is deleted, remove the .img yourself\n"
               "level is 1 to %d, 19 by default\n"
               "--rdo changes dxt textures a bit so they pack better, it can't be undone. 1 isn't seen, 2 almost, from 3 on it is\n",
               ZSTD_maxCLevel());
        return 1;
    }

    int failed = 0;
    for (const fs::path& path : paths)
        failed += !ProcessFile(path, bUnpack, level, rdoLevel, numThreads);
    return failed ? 1 : 0;
}
