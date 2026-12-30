#include "StreamingThread.h"

#include "../../Collision/CollisionPlugin.h"
#include "../../Core/CRC32.h"
#include "../../ModelInfo/ModelCheck.h"
#include "../../ModelInfo/VehicleModelInfo.h"
#include "../../Renderer/RwStuff/TxdStore.h"

#include <SDL3/SDL_timer.h>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>
#include <tracy/Tracy.hpp>

static std::thread s_thread;
static std::mutex s_lock;
static std::condition_variable s_given, s_done;
static std::deque<SStreamedFile*> s_aFiles;
static bool s_bStop;

static rw::Clump* ReadAtomics(rw::StreamMemory& stream, uint8* pData, uint32 nSize)
{
    rw::UVAnimDictionary* pUVDict = NULL;
    rw::ChunkHeaderInfo chunkHeader;
    rw::readChunkHeaderInfo(&stream, &chunkHeader);
    if (chunkHeader.type == rw::ID_UVANIMDICT)
        pUVDict = rw::UVAnimDictionary::streamRead(&stream);
    stream.close();
    stream.open(pData, nSize);

    rw::currentUVAnimDictionary = pUVDict;
    rw::Clump* pClump = rw::findChunk(&stream, rw::ID_CLUMP, NULL, NULL) ? rw::Clump::streamRead(&stream) : NULL;
    rw::currentUVAnimDictionary = NULL;
    if (pUVDict)
        pUVDict->destroy();
    return pClump;
}

static rw::Clump* ReadHierarchy(rw::StreamMemory& stream)
{
    rw::Clump* pRootClump = rw::Clump::create();
    rw::Frame* pRootFrame = rw::Frame::create();
    pRootClump->setFrame(pRootFrame);

    while (rw::findChunk(&stream, rw::ID_CLUMP, NULL, NULL))
    {
        rw::Clump* pClump = rw::Clump::streamRead(&stream);
        if (!pClump)
        {
            pRootClump->destroy();
            return NULL;
        }

        pRootFrame->addChild(pClump->getFrame()->cloneAndLink());
        FORLIST(lnk, pClump->atomics)
        {
            rw::Atomic* pAtomic = rw::Atomic::fromClump(lnk);
            rw::Atomic* pNewAtomic = pAtomic->clone();
            // the frame's clone
            pNewAtomic->setFrame(pAtomic->getFrame()->root);
            pRootClump->addAtomic(pNewAtomic);
        }
        pClump->destroy();
    }
    return pRootClump;
}

bool SStreamedFile::Check()
{
    if (CRC32::Get(pData, nSize) != nCrc)
    {
        szError = "it isn't what the server gave";
        return false;
    }
    ModelCheck::SCollision own = {0, 0};
    szError = kind == TXD ? ModelCheck::CheckTxd(pData, nSize) : kind == ATOMIC ? ModelCheck::CheckObject(pData, nSize, own) : ModelCheck::CheckPed(pData, nSize);
    if (szError)
        return false;
    if (own.nSize)
    {
        CColLoader::LoadModel(COL_FILE_TAG_COL3, pData + own.nOffset, own.nSize, collision.emplace());
        collision->MakeMultipleAlloc();
    }
    return true;
}

void SStreamedFile::Read()
{
    ZoneScopedN("SStreamedFile::Read");
    pClump = NULL;
    pTxd = NULL;
    collision.reset();
    aCols.clear();
    szError = NULL;

    if (bCustom && !Check())
    {
        bRead = false;
        return;
    }
    if (kind == COL)
    {
        aCols = CColLoader::ReadFile(pData, nSize);
        bRead = true;
        return;
    }

    rw::StreamMemory stream;
    stream.open(pData, nSize);
    if (kind == TXD)
    {
        pTxd = CTxdStore::ReadTxd(&stream);
        bRead = pTxd != NULL;
    }
    else
    {
        rw::TexDictionary::setCurrent(pTextures);
        if (bVehicleTextures)
            CVehicleModelInfo::UseCommonVehicleTexDicationary();
        CCollisionPlugin::ReadInto(bCustom ? NULL : &collision);

        if (kind == ATOMIC)
            pClump = ReadAtomics(stream, pData, nSize);
        else if (kind == HIERARCHY)
            pClump = ReadHierarchy(stream);
        else if (rw::findChunk(&stream, rw::ID_CLUMP, NULL, NULL))
            pClump = rw::Clump::streamRead(&stream);

        CCollisionPlugin::ReadInto(NULL);
        if (bVehicleTextures)
            CVehicleModelInfo::StopUsingCommonVehicleTexDicationary();
        bRead = pClump != NULL;
    }
    stream.close();
}

void SStreamedFile::Discard()
{
    if (pClump)
        pClump->destroy();
    if (pTxd)
        pTxd->destroy();
    pClump = NULL;
    pTxd = NULL;
    collision.reset();
    aCols.clear();
}

static void ThreadMain()
{
    tracy::SetThreadName("Streaming");
    // the list of frames to synchronise is the game's thread's
    rw::Frame::syncAtOnce(TRUE);
    std::unique_lock<std::mutex> lock(s_lock);
    for (;;)
    {
        s_given.wait(lock, [] { return s_bStop || !s_aFiles.empty(); });
        if (s_aFiles.empty())
            return;
        SStreamedFile* pFile = s_aFiles.front();
        s_aFiles.pop_front();
        lock.unlock();
        pFile->Read();
        lock.lock();
        CStreamingThread::SetDone(*pFile);
        s_done.notify_all();
    }
}

void CStreamingThread::Start()
{
    if (s_thread.joinable())
        return;
    s_bStop = false;
    s_thread = std::thread(ThreadMain);
}

void CStreamingThread::Stop()
{
    if (!s_thread.joinable())
        return;
    {
        std::lock_guard<std::mutex> lock(s_lock);
        s_bStop = true;
    }
    s_given.notify_one();
    s_thread.join();
}

void CStreamingThread::SetDone(SStreamedFile& file)
{
    file.m_bDone.store(true, std::memory_order_release);
}

void CStreamingThread::Give(SStreamedFile& file)
{
    file.m_bDone.store(false, std::memory_order_relaxed);
    if (!s_thread.joinable())
    {
        file.Read();
        SetDone(file);
        return;
    }
    {
        std::lock_guard<std::mutex> lock(s_lock);
        s_aFiles.push_back(&file);
    }
    s_given.notify_one();
}

void CStreamingThread::Wait(const SStreamedFile& file)
{
    if (IsDone(file))
        return;
    ZoneScopedN("CStreamingThread::Wait");
    std::unique_lock<std::mutex> lock(s_lock);
    s_done.wait(lock, [&file] { return IsDone(file); });
}

bool CStreamingThread::WaitFor(const SStreamedFile& file, uint64 nUntilNs)
{
    if (IsDone(file))
        return true;
    ZoneScopedN("CStreamingThread::WaitFor");
    const uint64 nNow = SDL_GetTicksNS();
    if (nNow >= nUntilNs)
        return false;
    std::unique_lock<std::mutex> lock(s_lock);
    return s_done.wait_for(lock, std::chrono::nanoseconds(nUntilNs - nNow), [&file] { return IsDone(file); });
}
