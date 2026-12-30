// 0.3.DL's custom models in the game: each has a model info past the game's own (NUM_STOCK_MODEL_INFOS on), a copy of its
// base's, and is streamed from the cache as the others are from their images. The server's ids are another range: -1000 to
// -30000 for objects and 20001 to 30000 for skins, a slot has nothing to do with them
#pragma once

#include "../Core/_types.h"

struct SCustomModelFile
{
    const char* szPath;            // as the game takes it
    uint32 nSize;
    uint32 nCrc;
};

class CCustomModelSlots
{
public:
    // the slot, -1 if there's no room or the base is of a kind sa-mp has no custom models of
    static int32 Add(int32 nServerId, int32 nBaseModel, bool bPed, const SCustomModelFile& dff, const SCustomModelFile& txd);
    static void Remove(int32 nServerId);            // it can't be asked for any more, the slot is free once nothing in the game uses it
    static void RemoveAll();
    static void Process();            // frees those that wait for it

    static int32 Find(int32 nServerId);                // -1 for one that isn't here or whose dff was no good
    static int32 GetServerId(int32 nModel);            // of a slot, any other model is itself
    static bool IsCustomModel(int32 nModel);

    // the streaming's
    static bool IsCustom(int32 nResource);
    static bool GetFile(int32 nResource, uint32& nSize, uint32& nCrc);            // false for the game's own, nothing's changed then
    static void OnFileFailed(int32 nResource, const char* szError);               // it isn't asked for again
    static void Shutdown();
};
