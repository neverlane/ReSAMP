// the CD image streaming layer: a reader thread fed through semaphores
// on sdl, reads are always the thread's synchronous ones; the original opened the images overlapped and
// unbuffered and fell back to this when a test read failed
#include "CdStream.h"

#include "Archive/ArchiveFiles.h"
#include "Log.h"
#include "Platform/platform.h"
#include "ZstdStream.h"
#include "_types.h"

#include <SDL3/SDL.h>
#include <atomic>

#include <string.h>
#include <string>

// size, loading and error are read without the semaphores, atomic for arm's memory order
typedef struct
{
    unsigned int posn;
    std::atomic<unsigned int> size;
    void* pBuffer;
    char dmaToEE;
    SDL_AtomicInt sync; // a char in the original, see CdStream::Sync
    std::atomic<char> loading;
    std::atomic<int> error;
    SDL_Semaphore* semaphore;
    SDL_IOStream* hImgFile;
} CdStreamReadInfo;

// A ring buffer of channel ids waiting for the stream thread; one slot more than the channels, so first == last
// always means empty
typedef struct
{
    int* pMem;
    int first;
    int last;
    int size;
} Queue;

static int gNumChannels;
static SDL_IOStream* gImgHandleArray[MAX_CDIMAGES];
static SDL_Thread* cdThread;
static SDL_Semaphore* cdSemaphore;
static CdStreamReadInfo* gpReadInfo;
static Queue gChannelRequestQ;
static bool streamingInitialized; // the reader thread runs the reads
static int lastPosnRead = 0;

void CdStream::Shutdown()
{
    if (streamingInitialized)
    {
        // the original left the thread blocked on its semaphore, this tells it to stop and waits for it
        streamingInitialized = false;
        SDL_SignalSemaphore(cdSemaphore);
        SDL_WaitThread(cdThread, NULL);
        cdThread = NULL;

        SDL_free(gChannelRequestQ.pMem);
        SDL_DestroySemaphore(cdSemaphore);

        for (int32 i = 0; i < gNumChannels; i++)
            SDL_DestroySemaphore(gpReadInfo[i].semaphore);
    }

    SDL_free(gpReadInfo);
    gpReadInfo = NULL;
}

int CdStream::GetStatus(int cid)
{
    CdStreamReadInfo* pReadInfo = &gpReadInfo[cid];
    int error;

    if (streamingInitialized)
    {
        if (pReadInfo->loading)
            return CDSTREAM_STATUS_READING;

        if (pReadInfo->size)
            return CDSTREAM_STATUS_QUEUED;

        if (pReadInfo->error)
        {
            error = pReadInfo->error;
            pReadInfo->error = 0;
            return error;
        }
    }

    return 0;
}

int CdStream::GetLastPosn()
{
    return lastPosnRead;
}

int CdStream::Sync(int cid)
{
    CdStreamReadInfo* pReadInfo = &gpReadInfo[cid];

    if (streamingInitialized)
    {
        if (pReadInfo->size)
        {
            // original bug: it tested size and then set sync, so a read ending between the two never signalled and
            // this waited for good. here the flag is set first and whichever side takes it back answers for the signal
            SDL_AtomicInt* pSync = &pReadInfo->sync;
            SDL_SetAtomicInt(pSync, 1);
            if (pReadInfo->size || !SDL_CompareAndSwapAtomicInt(pSync, 1, 0))
                SDL_WaitSemaphore(pReadInfo->semaphore);
        }

        pReadInfo->loading = false;
        return pReadInfo->error;
    }

    return 0;
}

static void AddToQueue(Queue* pQ, int value)
{
    pQ->pMem[pQ->last] = value;
    pQ->last = (pQ->last + 1) % pQ->size;
}

static int GetFirstInQueue(Queue* pQ)
{
    int value;

    if (pQ->first == pQ->last)
        return -1;

    value = pQ->pMem[pQ->first];
    return value;
}

static void RemoveFirstInQueue(Queue* pQ)
{
    if (pQ->first == pQ->last)
        return;

    pQ->first = (pQ->first + 1) % pQ->size;
}

static bool ReadSectors(SDL_IOStream* hFile, void* pBuffer, unsigned int posn, unsigned int size)
{
    size_t bytes = (size_t)size * CDSTREAM_SECTOR_SIZE;
    if (!hFile || SDL_SeekIO(hFile, (Sint64)posn * CDSTREAM_SECTOR_SIZE, SDL_IO_SEEK_SET) < 0)
        return false;
    return SDL_ReadIO(hFile, pBuffer, bytes) == bytes;
}

static int SDLCALL ReaderThread(void* data)
{
    CdStreamReadInfo* pReadInfo;
    int32 i;

    while (true)
    {
        SDL_WaitSemaphore(cdSemaphore);
        if (!streamingInitialized)
            return 0;

        i = GetFirstInQueue(&gChannelRequestQ);
        pReadInfo = &gpReadInfo[i];
        gpReadInfo[i].loading = true;

        if (pReadInfo->error == 0)
            pReadInfo->error = ReadSectors(pReadInfo->hImgFile, pReadInfo->pBuffer, pReadInfo->posn, pReadInfo->size) ? 0 : CDSTREAM_STATUS_READ_ERROR;

        RemoveFirstInQueue(&gChannelRequestQ);

        pReadInfo->size = 0;
        if (SDL_CompareAndSwapAtomicInt(&pReadInfo->sync, 1, 0))
            SDL_SignalSemaphore(pReadInfo->semaphore);
        pReadInfo->loading = false;
    }
}

// fix: the original's count of open images was never raised, so nothing was closed
void CdStream::RemoveImages()
{
    for (int i = 0; i < gNumChannels; i++)
        Sync(i);

    for (int i = 0; i < MAX_CDIMAGES; i++)
    {
        if (gImgHandleArray[i])
            SDL_CloseIO(gImgHandleArray[i]);
        gImgHandleArray[i] = NULL;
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
        if (gImgHandleArray[i] == NULL)
        {
            gImgHandleArray[i] = pStream;
            // the handle is the image's index in the top 8 bits of a stream position
            return i << CDSTREAM_IMAGE_SHIFT;
        }
    }

    // fix: -1 with all MAX_CDIMAGES slots in use, the original wrote past the end of gImgHandleArray
    return -1;
}

int64 CdStream::GetImageSize(int handle)
{
    int i = handle >> CDSTREAM_IMAGE_SHIFT;
    if (i < 0 || i >= MAX_CDIMAGES || !gImgHandleArray[i])
        return 0;
    Sint64 size = SDL_GetIOSize(gImgHandleArray[i]);
    return size > 0 ? size : 0;
}

static bool InitThread()
{
    for (int i = 0; i < gNumChannels; i++)
    {
        gpReadInfo[i].semaphore = SDL_CreateSemaphore(0);
        if (gpReadInfo[i].semaphore == NULL)
        {
            CLog::Print("! cd stream: channel semaphore couldn't be created: %s", SDL_GetError());
            return false;
        }
    }

    gChannelRequestQ.pMem = (int*)SDL_calloc(gNumChannels + 1, sizeof(int));
    gChannelRequestQ.first = 0;
    gChannelRequestQ.last = 0;
    gChannelRequestQ.size = gNumChannels + 1;

    cdSemaphore = SDL_CreateSemaphore(0);
    if (cdSemaphore == NULL)
    {
        CLog::Print("! cd stream: thread semaphore couldn't be created: %s", SDL_GetError());
        return false;
    }

    SDL_PropertiesID props = SDL_CreateProperties();
    SDL_SetPointerProperty(props, SDL_PROP_THREAD_CREATE_ENTRY_FUNCTION_POINTER, (void*)ReaderThread);
    SDL_SetStringProperty(props, SDL_PROP_THREAD_CREATE_NAME_STRING, "CdStream");
    SDL_SetNumberProperty(props, SDL_PROP_THREAD_CREATE_STACKSIZE_NUMBER, 0x10000);
    cdThread = SDL_CreateThreadWithProperties(props);
    SDL_DestroyProperties(props);
    if (cdThread == NULL)
    {
        CLog::Print("! cd stream: thread couldn't be created: %s", SDL_GetError());
        return false;
    }
    return true;
}

int CdStream::Read(int cid, void* pBuffer, unsigned int posn, unsigned int size)
{
    CdStreamReadInfo* pReadInfo = &gpReadInfo[cid];

    lastPosnRead = posn + size;

    SDL_IOStream* hFile = gImgHandleArray[posn >> CDSTREAM_IMAGE_SHIFT];
    posn &= CDSTREAM_SECTOR_MASK;

    pReadInfo->hImgFile = hFile;

    if (streamingInitialized)
    {
        if (pReadInfo->size || pReadInfo->loading)
            return 0;

        pReadInfo->error = 0;
        pReadInfo->posn = posn;
        pReadInfo->size = size;
        pReadInfo->pBuffer = pBuffer;
        SDL_SetAtomicInt(&pReadInfo->sync, 0);

        AddToQueue(&gChannelRequestQ, cid);
        SDL_SignalSemaphore(cdSemaphore);

        return 1;
    }

    return ReadSectors(hFile, pBuffer, posn, size);
}

void CdStream::Init(int numChannels)
{
    for (int i = 0; i < MAX_CDIMAGES; i++)
        gImgHandleArray[i] = NULL;

    gNumChannels = numChannels;
    gpReadInfo = (CdStreamReadInfo*)SDL_calloc(numChannels, sizeof(CdStreamReadInfo));

    // the original's test read of models\gta3.img, which picked overlapped or plain reads, is gone
    // fix: without the thread the reads are synchronous, the original went on as if it ran
    streamingInitialized = InitThread();
}
