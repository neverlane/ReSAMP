#pragma once

#include <stdint.h>

#include <stddef.h>
#include <vector>

// a part of a .txd with dxt blocks of one mip level
struct RdoPart
{
    uint8_t* pData;
    size_t numBlocks;
    bool bDxt1;            // or the colour half of dxt3 and dxt5
};

// adds what's to be changed in the file, nothing if it isn't a .txd. parts don't go over cutSize, where zstd's frames are cut
void RdoFindParts(uint8_t* pFile, size_t size, size_t cutSize, std::vector<RdoPart>& parts);

// makes the blocks repeat what was shortly before them where the eye doesn't see it, so they're packed better.
// the higher the level the smaller and the worse, transparent pixels stay the same
void RdoProcess(const RdoPart& part, float level);
