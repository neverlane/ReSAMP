#pragma once

#include "../../Collision/ColLoader.h"
#include "../../Collision/ColModel.h"
#include "../../Core/_types.h"

#include <atomic>
#include <optional>

#include <vector>

// a model, a txd or a slot's collision between the disk and the game: read from its bytes on any thread, it touches nothing
// of the game's. The game puts it in where it belongs, or discards it
struct SStreamedFile
{
    enum eKind
    {
        ATOMIC,
        CLUMP,
        HIERARCHY,            // clumps put together in one (CClumpModelInfo::GetHasComplexHierarchy)
        TXD,
        COL
    };

    // the bytes stay where they are until it's read
    eKind kind;
    uint8* pData;
    uint32 nSize;
    // where a model's textures are, and whether the vehicles' common ones come first
    rw::TexDictionary* pTextures;
    bool bVehicleTextures;
    // a server's file (CCustomModelSlots): it's checked before it's read, nSize is its own then and not the sectors'
    bool bCustom;
    uint32 nCrc;
    const char* szError;            // why it wasn't read

    bool bRead;            // what's read. false if it couldn't be
    rw::Clump* pClump;
    std::optional<CColModel> collision;            // a vehicle's or a custom object's, it's in the same file
    rw::TexDictionary* pTxd;
    std::vector<SColRecord> aCols;

    void Read();
    void Discard();

private:
    friend class CStreamingThread;
    bool Check();
    std::atomic<bool> m_bDone;
};

class CStreamingThread
{
public:
    static void Start();
    static void Stop();            // reads what it was given first

    static void Give(SStreamedFile& file);            // there and then without the thread
    static bool IsDone(const SStreamedFile& file)
    {
        return file.m_bDone.load(std::memory_order_acquire);
    }
    static void Wait(const SStreamedFile& file);
    static bool WaitFor(const SStreamedFile& file, uint64 nUntilNs);            // but gives up at that time of SDL_GetTicksNS: false then
    static void SetDone(SStreamedFile& file);                                   // the thread's
};
