#pragma once

#include "JobManager.h"

#include <atomic>

#define JOB_QUEUE_SIZE 256            // jobs a thread can have waiting, a power of two. One more is run at once
static_assert((JOB_QUEUE_SIZE & (JOB_QUEUE_SIZE - 1)) == 0, "JOB_QUEUE_SIZE has to be a power of two");

// a thread's jobs, chase and lev's deque: its thread adds and takes at the bottom without a lock, the others take at the
// top. Everything the two sides decide by is sequentially consistent, which the published ones with weaker fences save
// little on (Le, Pop, Cohen, Zappa Nardelli, "Correct and efficient work-stealing for weak memory models"). Its size
// doesn't change
struct CJobQueue
{
    typedef CJobManager::SJob SJob;

    struct SSlot
    {
        SJob job;
        std::atomic<bool> bUsed{false};            // from the job's coming until who took it has its copy
    };

    alignas(64) std::atomic<int64> m_nTop{0};            // on cache lines of their own, the thieves write the first and the thread the second
    alignas(64) std::atomic<int64> m_nBottom{0};
    alignas(64) SSlot m_aSlots[JOB_QUEUE_SIZE];

    bool Push(const SJob& job)
    {
        int64 nBottom = m_nBottom.load(std::memory_order_relaxed);
        if (nBottom - m_nTop.load(std::memory_order_acquire) >= JOB_QUEUE_SIZE)
            return false;
        SSlot& slot = GetSlot(nBottom);
        if (slot.bUsed.load(std::memory_order_acquire))
            return false;

        slot.job = job;
        slot.bUsed.store(true, std::memory_order_relaxed);
        m_nBottom.store(nBottom + 1, std::memory_order_seq_cst);
        return true;
    }

    bool Pop(SJob& job)
    {
        int64 nBottom = m_nBottom.load(std::memory_order_relaxed) - 1;
        m_nBottom.store(nBottom, std::memory_order_seq_cst);
        int64 nTop = m_nTop.load(std::memory_order_seq_cst);
        if (nTop < nBottom)
        {
            TakeSlot(nBottom, job);
            return true;
        }

        // the last one may be a thief's too, or it was empty
        bool bTaken = nTop == nBottom && m_nTop.compare_exchange_strong(nTop, nTop + 1, std::memory_order_seq_cst);
        m_nBottom.store(nBottom + 1, std::memory_order_release);
        if (bTaken)
            TakeSlot(nBottom, job);
        return bTaken;
    }

    // any thread's. Another's taking the same one is a miss too
    bool Steal(SJob& job)
    {
        int64 nTop = m_nTop.load(std::memory_order_seq_cst);
        if (nTop >= m_nBottom.load(std::memory_order_seq_cst))
            return false;
        if (!m_nTop.compare_exchange_strong(nTop, nTop + 1, std::memory_order_seq_cst))
            return false;
        TakeSlot(nTop, job);
        return true;
    }

    bool IsEmpty() const
    {
        int64 nTop = m_nTop.load(std::memory_order_seq_cst);
        return nTop >= m_nBottom.load(std::memory_order_seq_cst);
    }

private:
    SSlot& GetSlot(int64 nPlace)
    {
        return m_aSlots[nPlace & (JOB_QUEUE_SIZE - 1)];
    }

    void TakeSlot(int64 nPlace, SJob& job)
    {
        SSlot& slot = GetSlot(nPlace);
        job = slot.job;
        slot.bUsed.store(false, std::memory_order_release);
    }
};
