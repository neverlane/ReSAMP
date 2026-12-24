// the compressed images: a .img.zst in place of a .img (tools/imgzst makes them)
#pragma once

struct SDL_IOStream;

// a zstd file with a seek table (zstd's seekable format) as a stream of its unpacked bytes, for one thread at a time.
// a read unpacks the frames it falls into, imgzst makes one for each of the image's files.
// NULL if it can't be opened (nothing is logged for a file that isn't there)
SDL_IOStream* ZstdIOFromFile(const char* path);
