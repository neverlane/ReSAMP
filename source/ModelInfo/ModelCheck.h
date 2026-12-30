// whether a dff or a txd from a server can go to the game's readers, which take whatever the file says: counts, lengths
// and indices. the walk follows the readers' own, chunk by chunk, and stops at the first thing they'd trip over
#pragma once

#include "../Core/_types.h"

namespace ModelCheck
{
// the collision in the model's own file: past its header, as CColLoader::LoadModel takes it. none with a size of 0
struct SCollision
{
    uint32 nOffset;
    uint32 nSize;
};

// what's wrong with it, NULL if nothing is
const char* CheckObject(const uint8* pData, uint32 nSize, SCollision& collision);
const char* CheckPed(const uint8* pData, uint32 nSize);
const char* CheckTxd(const uint8* pData, uint32 nSize);
}
