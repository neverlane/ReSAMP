#pragma once

#include "_types.h"

#include <stddef.h>

// the usual crc32, as zlib and sa-mp's custom models have it. not sse4.2's crc32c
namespace CRC32
{
uint32 Get(const void* pData, size_t size, uint32 crc = 0);            // in parts: the last part's result is the next one's crc
}
