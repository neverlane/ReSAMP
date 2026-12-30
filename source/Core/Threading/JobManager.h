// the frame's work on all the cores. A worker takes the newest of its own jobs, and the oldest of another's when it has
// none; who waits for jobs runs them meanwhile. Jobs are for what's done within the frame: a file or a socket to wait for
// needs a thread of its own.
//
// a job mustn't touch what another may write: no rand, no scripts, plugins or audio, no change to the world's lists.
// Results go to a place of the job's own, by its index, so they don't depend on who ran it and when. A debug build stops
// at ASSERT_NOT_IN_JOB when one does
#pragma once

#include "../Macro.h"
#include "../_types.h"

#include <atomic>
#include <type_traits>

#include <new>
#include <stddef.h>

class CJobManager;

// first in a function that changes what all share, or asks for what only the main thread may
#define ASSERT_NOT_IN_JOB() ASSERT(!CJobManager::IsInJob(), "a job mustn't call this")

// jobs to wait for together. Its thread waits before it goes
class CJobGroup
{
    friend class CJobManager;

public:
    CJobGroup() : m_nPending(0) {}
    ~CJobGroup()
    {
        Wait();
    }
    CJobGroup(const CJobGroup&) = delete;
    CJobGroup& operator=(const CJobGroup&) = delete;

    void Wait();            // runs jobs until the group's are done, others' too: a thread_local of the caller's may be another job's by then
    bool IsDone() const
    {
        return m_nPending.load(std::memory_order_acquire) == 0;
    }

private:
    std::atomic<int32> m_nPending;
};

class CJobManager
{
public:
    static void Initialise();
    static void Shutdown();

    static int32 GetNumThreads();            // the main thread and the workers, 1 before Initialise
    // 0 is the main thread, the workers follow, for something each has of its own. -1 on the other threads: what they
    // ask for they run themselves, at once
    static int32 GetThreadIndex();
    static void AttachRenderThread();            // this thread is the render's: it gives jobs and waits for them as the main one does
    static bool IsInJob();                       // the thread runs a job now. the main one does too, while it waits for others

    // function() is run some time before the group's Wait returns. It's copied, so it holds references or little else
    template <class F>
    static void RunJobLater(CJobGroup& group, const F& function)
    {
        static_assert(std::is_trivially_copyable<F>::value, "a job is copied as bytes, let it hold a reference");
        static_assert(sizeof(F) <= JOB_DATA_SIZE && alignof(F) <= alignof(void*), "too much for a job, let it hold a reference");

        SJob job;
        job.pProc = &RunFunction<F>;
        job.pGroup = &group;
        new (job.aData) F(function);
        Push(job, 1);
    }

    // function(first, last) for pieces of 0 to nCount, last not included, on all the threads. Returns when all are done.
    // A piece has at least nMinPiece: work of some ten microseconds, less costs more to hand out than it saves
    template <class F>
    static void ParallelFor(int32 nCount, int32 nMinPiece, const F& function)
    {
        RunPieces(nCount, nMinPiece, &RunPiece<F>, &function);
    }

private:
    friend class CJobGroup;
    friend struct CJobQueue;

    static constexpr size_t JOB_DATA_SIZE = 40;

    struct SJob
    {
        void (*pProc)(void* pData);
        CJobGroup* pGroup;
        alignas(void*) uint8 aData[JOB_DATA_SIZE];
    };
    struct SPieces;
    typedef void (*PieceProc)(const void* pFunction, int32 nFirst, int32 nLast);

    template <class F>
    static void RunFunction(void* pData)
    {
        (*(F*)pData)();
    }
    template <class F>
    static void RunPiece(const void* pFunction, int32 nFirst, int32 nLast)
    {
        (*(const F*)pFunction)(nFirst, nLast);
    }

    static void RunPieces(int32 nCount, int32 nMinPiece, PieceProc pProc, const void* pFunction);
    static void Push(const SJob& job, int32 nCopies);
    static bool HasJobs();
    static bool TakeJob(SJob& job, bool& bStolen);
    static void RunJob(SJob& job);
    static void WakeWorkers(int32 nWorkers);
    static void Sleep(int32 nThread);
    static int WorkerMain(void* pData);
};
