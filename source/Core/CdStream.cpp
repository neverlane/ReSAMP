// the CD image streaming layer: the channels' reads, done by a few reader threads. Of a compressed image nearly all the
// time goes to the unpacking, so its frames are shared out between them
// on sdl, reads are always the threads' synchronous ones; the original had one thread fed through semaphores, opened the
// images overlapped and unbuffered and fell back to it when a test read failed
#include "CdStream.h"

#include "Archive/ArchiveFiles.h"
#include "Log.h"
#include "Platform/platform.h"
#include "ZstdStream.h"
#include "_types.h"

#include <SDL3/SDL.h>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>

#include <algorithm>
#include <string.h>
#include <string>

// more win little: the thread that waits for a read helps, and the largest frame takes its time anyway
#define MAX_READERS 3
// a reader takes a compressed image's frames until they come to that much: some 0.1 ms of unpacking, less isn't worth
// waking another for
#define MIN_PIECE_SIZE 0x10000
#define READER_STACK_SIZE 0x10000

struct CdStreamImage
{
    SDL_IOStream* pStream;
    ZstdStream* pZstd;            // pStream's, if it's a compressed image
    std::mutex lock;              // for pStream's position, a compressed image has its own
};

struct CdStreamReadInfo
{
    unsigned int size;            // in sectors, 0 without a read
    uint8* pBuffer;
    int image;
    uint64 posn, end;            // in the image, in bytes
    uint64 next;                 // where the part starts that no reader has taken
    int numPieces;               // being read now
    unsigned int order;
    std::atomic<int> status;            // CDSTREAM_STATUS_READING or _QUEUED, 0 once size is
    int error;
};

static int gNumChannels;
static CdStreamImage gImages[MAX_CDIMAGES];
static SDL_Thread* gReaders[MAX_READERS];
static bool streamingInitialized;
static int lastPosnRead = 0;

static std::mutex gLock;
static std::condition_variable gWork;
static std::condition_variable gDone;
static CdStreamReadInfo* gpReadInfo;
static unsigned int gNumReads;
static bool gStop;

static bool ReadImage(CdStreamImage& image, uint64 posn, void* pBuffer, size_t size)
{
    if (!image.pStream)
        return false;
    if (image.pZstd)
        return ZstdReadAt(image.pZstd, posn, pBuffer, size);
    std::lock_guard<std::mutex> lock(image.lock);
    return SDL_SeekIO(image.pStream, (Sint64)posn, SDL_IO_SEEK_SET) >= 0 && SDL_ReadIO(image.pStream, pBuffer, size) == size;
}

// takes the read's next piece and reads it, with the lock let go meanwhile. Who ends the last piece ends the read
static void ReadPiece(CdStreamReadInfo& info, std::unique_lock<std::mutex>& lock)
{
    CdStreamImage& image = gImages[info.image];
    uint64 posn = info.next;
    uint64 end = image.pZstd ? std::min(ZstdGetFrameEnd(image.pZstd, posn + MIN_PIECE_SIZE - 1), info.end) : info.end;
    // past the image's end the rest fails as one
    if (end <= posn)
        end = info.end;
    info.next = end;
    info.numPieces++;
    info.status = CDSTREAM_STATUS_READING;
    bool bMore = info.next < info.end;

    lock.unlock();
    if (bMore)
        gWork.notify_one();
    bool bRead = ReadImage(image, posn, info.pBuffer + (posn - info.posn), (size_t)(end - posn));
    lock.lock();

    if (!bRead)
    {
        info.error = CDSTREAM_STATUS_READ_ERROR;
        info.next = info.end;
    }
    info.numPieces--;
    if (info.numPieces == 0 && info.next == info.end)
    {
        info.size = 0;
        info.status = 0;
        gDone.notify_all();
    }
}

static CdStreamReadInfo* FindRead()
{
    CdStreamReadInfo* pOldest = NULL;
    for (int i = 0; i < gNumChannels; i++)
    {
        CdStreamReadInfo& info = gpReadInfo[i];
        if (info.size && info.next < info.end && (!pOldest || (int)(info.order - pOldest->order) < 0))
            pOldest = &info;
    }
    return pOldest;
}

static int SDLCALL ReaderThread(void* data)
{
    std::unique_lock<std::mutex> lock(gLock);
    while (!gStop)
    {
        CdStreamReadInfo* pReadInfo = FindRead();
        if (pReadInfo)
            ReadPiece(*pReadInfo, lock);
        else
            gWork.wait(lock);
    }
    return 0;
}

void CdStream::Shutdown()
{
    // the original left the thread blocked on its semaphore, this stops them and waits for them
    {
        std::lock_guard<std::mutex> lock(gLock);
        gStop = true;
    }
    gWork.notify_all();
    for (SDL_Thread*& pReader : gReaders)
    {
        if (pReader)
            SDL_WaitThread(pReader, NULL);
        pReader = NULL;
    }
    streamingInitialized = false;

    SDL_free(gpReadInfo);
    gpReadInfo = NULL;
}

int CdStream::GetStatus(int cid)
{
    if (!streamingInitialized)
        return 0;

    // without the lock while the read goes on: asked over and over it would keep the readers from it
    CdStreamReadInfo& info = gpReadInfo[cid];
    int status = info.status;
    if (status)
        return status;

    std::lock_guard<std::mutex> lock(gLock);
    int error = info.error;
    info.error = 0;
    return error;
}

int CdStream::GetLastPosn()
{
    return lastPosnRead;
}

int CdStream::Sync(int cid)
{
    if (!streamingInitialized)
        return 0;

    std::unique_lock<std::mutex> lock(gLock);
    CdStreamReadInfo& info = gpReadInfo[cid];
    // who waits reads too, it's there already and a reader takes time to wake
    while (info.size)
    {
        if (info.next < info.end)
            ReadPiece(info, lock);
        else
            gDone.wait(lock);
    }
    return info.error;
}

bool CdStream::SyncFor(int cid, uint64 nUntilNs)
{
    if (!streamingInitialized)
        return true;

    // it doesn't read itself, a large frame would take longer than it has
    std::unique_lock<std::mutex> lock(gLock);
    const uint64 nNow = SDL_GetTicksNS();
    return gDone.wait_for(lock, std::chrono::nanoseconds(nUntilNs > nNow ? nUntilNs - nNow : 0), [cid] { return gpReadInfo[cid].size == 0; });
}

// fix: the original's count of open images was never raised, so nothing was closed
void CdStream::RemoveImages()
{
    for (int i = 0; i < gNumChannels; i++)
        Sync(i);

    for (CdStreamImage& image : gImages)
    {
        if (image.pStream)
            SDL_CloseIO(image.pStream);
        image.pStream = NULL;
        image.pZstd = NULL;
    }
}

SDL_IOStream* CdStream::OpenImage(const char* pFilename)
{
    // sa-mp: samp.saa's file first (script.img), as its hooked CreateFileA served the image opens
    SDL_IOStream* pStream = ArchiveIOFromFile(pFilename, "rb");
    const char* extension = strrchr(pFilename, '.');
    if (pStream || !extension || StrICmp(extension, ".img"))
        return pStream;
    char resolved[MAX_RESOLVED_PATH];
    return ZstdIOFromFile(ResolveGamePath((std::string(pFilename) + ".zst").c_str(), resolved, sizeof(resolved)));
}

int CdStream::Open(const char* pFilename)
{
    SDL_IOStream* pStream = OpenImage(pFilename);

    // fix: -1, the original's 0 was the first image's handle
    if (pStream == NULL)
        return -1;

    int handle = OpenStream(pStream);
    if (handle == -1)
        SDL_CloseIO(pStream);
    return handle;
}

int CdStream::OpenStream(SDL_IOStream* pStream)
{
    for (int i = 0; i < MAX_CDIMAGES; i++)
    {
        if (gImages[i].pStream == NULL)
        {
            gImages[i].pStream = pStream;
            gImages[i].pZstd = ZstdFromIO(pStream);
            // the handle is the image's index in the top 8 bits of a stream position
            return i << CDSTREAM_IMAGE_SHIFT;
        }
    }

    // fix: -1 with all MAX_CDIMAGES slots in use, the original wrote past the end of its handles
    return -1;
}

int64 CdStream::GetImageSize(int handle)
{
    int i = handle >> CDSTREAM_IMAGE_SHIFT;
    if (i < 0 || i >= MAX_CDIMAGES || !gImages[i].pStream)
        return 0;
    Sint64 size = SDL_GetIOSize(gImages[i].pStream);
    return size > 0 ? size : 0;
}

static bool InitReaders()
{
    gStop = false;
    // the main thread has a core of its own
    int numReaders = std::clamp(GetNumPhysicalCores() - 1, 1, MAX_READERS);
    for (int i = 0; i < numReaders; i++)
    {
        SDL_PropertiesID props = SDL_CreateProperties();
        SDL_SetPointerProperty(props, SDL_PROP_THREAD_CREATE_ENTRY_FUNCTION_POINTER, (void*)ReaderThread);
        SDL_SetStringProperty(props, SDL_PROP_THREAD_CREATE_NAME_STRING, ("CdStream " + std::to_string(i + 1)).c_str());
        SDL_SetNumberProperty(props, SDL_PROP_THREAD_CREATE_STACKSIZE_NUMBER, READER_STACK_SIZE);
        gReaders[i] = SDL_CreateThreadWithProperties(props);
        SDL_DestroyProperties(props);
        if (!gReaders[i])
        {
            CLog::Print("! cd stream: thread %d couldn't be created: %s", i + 1, SDL_GetError());
            return i > 0;
        }
    }
    return true;
}

int CdStream::Read(int cid, void* pBuffer, unsigned int posn, unsigned int size)
{
    lastPosnRead = posn + size;

    int image = posn >> CDSTREAM_IMAGE_SHIFT;
    uint64 start = (uint64)(posn & CDSTREAM_SECTOR_MASK) * CDSTREAM_SECTOR_SIZE;
    uint64 bytes = (uint64)size * CDSTREAM_SECTOR_SIZE;

    if (!streamingInitialized)
        return ReadImage(gImages[image], start, pBuffer, (size_t)bytes);

    {
        std::lock_guard<std::mutex> lock(gLock);
        CdStreamReadInfo& info = gpReadInfo[cid];
        if (info.size)
            return 0;

        info.size = size;
        info.pBuffer = (uint8*)pBuffer;
        info.image = image;
        info.posn = info.next = start;
        info.end = start + bytes;
        info.order = gNumReads++;
        info.error = 0;
        // nothing asked for is read already
        info.status = size ? CDSTREAM_STATUS_QUEUED : 0;
    }
    gWork.notify_one();
    return 1;
}

void CdStream::Init(int numChannels)
{
    gNumChannels = numChannels;
    gpReadInfo = (CdStreamReadInfo*)SDL_calloc(numChannels, sizeof(CdStreamReadInfo));

    // the original's test read of models\gta3.img, which picked overlapped or plain reads, is gone
    // fix: without the threads the reads are synchronous, the original went on as if it ran
    streamingInitialized = InitReaders();
}
