#include "JobManager.h"

#include "../Log.h"
#include "../Macro.h"
#include "../Platform/platform.h"
#include "JobQueue.h"

#include <SDL3/SDL.h>
#include <thread>

#include <algorithm>

#if defined(ARCH_X64)
#include <immintrin.h>
#endif

// more than a frame has work for: the cores beyond slow each other down over the memory and the power
#define MAX_WORKERS 8
// the main thread's, and one for the driver's, the audio's and the system's threads
#define NUM_CORES_KEPT 2
// pieces a thread gets of a ParallelFor on average: a slow core takes fewer of them, and the last is short
#define PIECES_PER_THREAD 8
// how long a worker looks for a job before it sleeps: a frame's jobs come close together, and waking takes about as long
#define IDLE_SPIN_NS 30000
#define SPIN_PAUSES 16
// looks without a job after which one who waits lets others have its core
#define WAIT_LOOKS_BEFORE_YIELD 256

static ICF void Pause()
{
#if defined(ARCH_X64)
    _mm_pause();
#elif defined(ARCH_ARM64) && !defined(COMPILER_MSVC)
    __asm__ __volatile__("yield");
#endif
}

static void SpinPause()
{
    for (int32 i = 0; i < SPIN_PAUSES; i++)
        Pause();
}

static_assert(MAX_WORKERS <= 32, "s_nSleeping has a bit for each worker");

// the main thread's is the first, the render thread's comes after the workers'
static CJobQueue s_aQueues[MAX_WORKERS + 2];
static SDL_Thread* s_apThreads[MAX_WORKERS + 1];
static SDL_Semaphore* s_apWake[MAX_WORKERS + 1];
static int32 s_nThreads = 1;
static thread_local int32 s_nThreadIndex = -1;
// a job that waits for its own runs others inside it
static thread_local int32 s_nJobDepth = 0;

// a bit for each worker that sleeps or is about to. Who clears it signals its semaphore, once
static std::atomic<uint32> s_nSleeping{0};
static std::atomic<bool> s_bStop{false};

struct CJobManager::SPieces
{
    std::atomic<int32> nNext;
    int32 nCount;
    int32 nPiece;
    PieceProc pProc;
    const void* pFunction;

    void Run()
    {
        for (;;)
        {
            int32 nFirst = nNext.fetch_add(nPiece, std::memory_order_relaxed);
            if (nFirst >= nCount)
                return;
            pProc(pFunction, nFirst, nFirst + std::min(nPiece, nCount - nFirst));
        }
    }
};

void CJobManager::Initialise()
{
    int32 nCores = GetNumPhysicalCores();
    int32 nWorkers = std::min(nCores - NUM_CORES_KEPT, MAX_WORKERS);
    // two cores still have one
    if (nWorkers < 1)
        nWorkers = nCores > 1 ? 1 : 0;

    s_nThreadIndex = 0;
    s_bStop.store(false);

    // all semaphores before the first worker, it wakes the others
    for (int32 i = 1; i <= nWorkers; i++)
    {
        s_apWake[i] = SDL_CreateSemaphore(0);
        if (!s_apWake[i])
            nWorkers = i - 1;
    }

    // the count before them too, they look through all the queues. One without its thread stays empty
    s_nThreads = nWorkers + 1;
    for (int32 i = 1; i <= nWorkers; i++)
    {
        char name[32];
        snprintf(name, sizeof(name), "Worker %d", i);
        s_apThreads[i] = SDL_CreateThread(WorkerMain, name, (void*)(intptr_t)i);
        if (!s_apThreads[i])
            CLog::Print("! worker %d didn't start: %s", i, SDL_GetError());
    }
}

void CJobManager::Shutdown()
{
    ASSERT(!HasJobs());
    s_bStop.store(true, std::memory_order_seq_cst);
    WakeWorkers(MAX_WORKERS);

    for (int32 i = 1; i < s_nThreads; i++)
    {
        if (s_apThreads[i])
            SDL_WaitThread(s_apThreads[i], NULL);
        s_apThreads[i] = NULL;
    }
    // the workers wake each other, so none goes before all have stopped
    for (int32 i = 1; i <= MAX_WORKERS; i++)
    {
        if (s_apWake[i])
            SDL_DestroySemaphore(s_apWake[i]);
        s_apWake[i] = NULL;
    }
    s_nSleeping.store(0);
    s_nThreads = 1;
}

int32 CJobManager::GetNumThreads()
{
    return s_nThreads;
}

int32 CJobManager::GetThreadIndex()
{
    return s_nThreadIndex;
}

void CJobManager::AttachRenderThread()
{
    s_nThreadIndex = s_nThreads;
}

bool CJobManager::IsInJob()
{
    return s_nJobDepth > 0;
}

void CJobManager::RunPieces(int32 nCount, int32 nMinPiece, PieceProc pProc, const void* pFunction)
{
    if (nCount <= 0)
        return;

    int32 nPiece = std::max(std::max(nMinPiece, 1), nCount / (s_nThreads * PIECES_PER_THREAD));
    if (nCount <= nPiece || s_nThreads == 1 || s_nThreadIndex < 0)
    {
        // the same rules when there's nobody to share it with
        s_nJobDepth++;
        pProc(pFunction, 0, nCount);
        s_nJobDepth--;
        return;
    }

    // each thread takes the next piece until there are none, and it's here until the last helper has seen that
    SPieces pieces;
    pieces.nNext.store(0, std::memory_order_relaxed);
    pieces.nCount = nCount;
    pieces.nPiece = nPiece;
    pieces.pProc = pProc;
    pieces.pFunction = pFunction;

    CJobGroup group;
    SPieces* pPieces = &pieces;
    auto help = [pPieces] { pPieces->Run(); };
    SJob job;
    job.pProc = &RunFunction<decltype(help)>;
    job.pGroup = &group;
    new (job.aData) decltype(help)(help);

    int32 nPieces = (nCount - 1) / nPiece + 1;
    Push(job, std::min(nPieces, s_nThreads) - 1);
    s_nJobDepth++;
    pieces.Run();
    s_nJobDepth--;
    group.Wait();
}

void CJobManager::Push(const SJob& job, int32 nCopies)
{
    job.pGroup->m_nPending.fetch_add(nCopies, std::memory_order_relaxed);

    int32 nPushed = 0;
    if (s_nThreads > 1 && s_nThreadIndex >= 0)
    {
        while (nPushed < nCopies && s_aQueues[s_nThreadIndex].Push(job))
            nPushed++;
    }
    // two, who wake two each: waking one takes microseconds, and here they'd be the main thread's
    if (nPushed > 0)
        WakeWorkers(std::min(nPushed, 2));

    for (int32 i = nPushed; i < nCopies; i++)
    {
        SJob copy = job;
        RunJob(copy);
    }
}

bool CJobManager::HasJobs()
{
    for (int32 i = 0; i <= s_nThreads; i++)
    {
        if (!s_aQueues[i].IsEmpty())
            return true;
    }
    return false;
}

bool CJobManager::TakeJob(SJob& job, bool& bStolen)
{
    bStolen = false;
    if (s_nThreadIndex < 0)
        return false;
    if (s_aQueues[s_nThreadIndex].Pop(job))
        return true;

    // from the next one on, so they don't all go for the same
    bStolen = true;
    for (int32 i = 1; i <= s_nThreads; i++)
    {
        if (s_aQueues[(s_nThreadIndex + i) % (s_nThreads + 1)].Steal(job))
            return true;
    }
    return false;
}

void CJobManager::RunJob(SJob& job)
{
    s_nJobDepth++;
    job.pProc(job.aData);
    s_nJobDepth--;
    // the group may be gone right after
    job.pGroup->m_nPending.fetch_sub(1, std::memory_order_release);
}

void CJobManager::WakeWorkers(int32 nWorkers)
{
    // the lowest first, so with little to do the same ones work and the other cores rest
    uint32 nSleeping = s_nSleeping.load(std::memory_order_seq_cst);
    while (nWorkers > 0 && nSleeping)
    {
        uint32 nBit = nSleeping & (~nSleeping + 1);
        uint32 nBefore = s_nSleeping.fetch_and(~nBit, std::memory_order_seq_cst);
        if (nBefore & nBit)
        {
            int32 nWorker = 0;
            while (!(nBit & (1u << nWorker)))
                nWorker++;
            SDL_SignalSemaphore(s_apWake[nWorker + 1]);
            nWorkers--;
        }
        nSleeping = nBefore & ~nBit;
    }
}

void CJobManager::Sleep(int32 nThread)
{
    // the bit, then the queues: who adds a job does it the other way round, so one of the two sees the other
    uint32 nBit = 1u << (nThread - 1);
    s_nSleeping.fetch_or(nBit, std::memory_order_seq_cst);
    if (HasJobs() || s_bStop.load(std::memory_order_seq_cst))
    {
        // cleared by another already, its signal is on the way and has to be taken
        if (s_nSleeping.fetch_and(~nBit, std::memory_order_seq_cst) & nBit)
            return;
    }
    SDL_WaitSemaphore(s_apWake[nThread]);
}

int CJobManager::WorkerMain(void* pData)
{
    s_nThreadIndex = (int32)(intptr_t)pData;

    uint64 nIdleSince = 0;
    while (!s_bStop.load(std::memory_order_seq_cst))
    {
        SJob job;
        bool bStolen;
        if (TakeJob(job, bStolen))
        {
            if (bStolen && HasJobs())
                WakeWorkers(2);
            RunJob(job);
            nIdleSince = 0;
            continue;
        }

        uint64 nNow = SDL_GetTicksNS();
        if (nIdleSince == 0)
            nIdleSince = nNow;
        if (nNow - nIdleSince < IDLE_SPIN_NS)
        {
            SpinPause();
            continue;
        }
        Sleep(s_nThreadIndex);
        nIdleSince = 0;
    }
    return 0;
}

void CJobGroup::Wait()
{
    int32 nLooks = 0;
    while (!IsDone())
    {
        CJobManager::SJob job;
        bool bStolen;
        if (CJobManager::TakeJob(job, bStolen))
        {
            CJobManager::RunJob(job);
            nLooks = 0;
        }
        else if (++nLooks < WAIT_LOOKS_BEFORE_YIELD)
            SpinPause();
        else
            // the system may have taken the core of the one that has the last job
            std::this_thread::yield();
    }
}
