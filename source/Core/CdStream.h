// the CD image streaming layer's interface (CdStream.cpp)
#pragma once

#include "_types.h"

struct SDL_IOStream;

#define MAX_CDIMAGES 32           // image files open at once
#define CDSTREAM_SECTOR_SIZE 2048 // the unit of a stream position and size
// a stream position holds the image in its top 8 bits and the sector in the rest
#define CDSTREAM_IMAGE_SHIFT 24
#define CDSTREAM_SECTOR_MASK 0xffffff
// CdStream::GetStatus's codes, besides 0 (idle)
#define CDSTREAM_STATUS_READING 255
#define CDSTREAM_STATUS_QUEUED 250
#define CDSTREAM_STATUS_READ_ERROR 254

namespace CdStream
{
void Init(int numChannels);
void Shutdown();
// an image's file: samp.saa's or the disk's, a .img that isn't there is looked for as .img.zst. NULL if there's none
SDL_IOStream* OpenImage(const char* pFilename);
// the image's handle (a stream position's top bits), -1 if it can't be opened or no slot is left
int Open(const char* pFilename);
// mod loader: an image that isn't a file (the mods' streamed files), the stream stays open until RemoveImages.
// -1 if no slot is left
int OpenStream(SDL_IOStream* pStream);
// an image's size in bytes, 0 for a handle that isn't open
int64 GetImageSize(int handle);
int Read(int cid, void* pBuffer, unsigned int posn, unsigned int size);
int GetStatus(int cid);
int GetLastPosn();
int Sync(int cid);
void RemoveImages();
} // namespace CdStream
