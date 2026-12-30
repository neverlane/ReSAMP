// the compressed images: a .img.zst in place of a .img (tools/imgzst makes them)
#pragma once

#include "_types.h"

#include <stddef.h>

struct SDL_IOStream;
struct ZstdStream;

// a zstd file with a seek table (zstd's seekable format) as a stream of its unpacked bytes, for one thread at a time.
// a read unpacks the frames it falls into, imgzst cuts them at the image's files and the large files into more.
// NULL if it can't be opened (nothing is logged for a file that isn't there)
SDL_IOStream* ZstdIOFromFile(const char* path);

ZstdStream* ZstdFromIO(SDL_IOStream* pStream);            // what's behind ZstdIOFromFile's stream, to read it from many threads at once. NULL for any other stream
// where the frame with posn in it ends: a read is best shared out there. The stream's size past its end
uint64 ZstdGetFrameEnd(const ZstdStream* pStream, uint64 posn);
bool ZstdReadAt(ZstdStream* pStream, uint64 posn, void* pDest, size_t size);            // the stream's own position isn't touched. false if it couldn't be read whole
