#pragma once

#include "_types.h"

#define MAX_CDIMAGES 32                      // image files open at once
#define CDSTREAM_AUDIO_CHANNEL 32            // the sound banks', those before are CStreaming's: NUM_STREAMING_CHANNEL_MODELS for each of its own
#define CDSTREAM_SECTOR_SIZE 2048            // the unit of a stream position and size

// a stream position holds the image in its top 8 bits and the sector in the rest
#define CDSTREAM_IMAGE_SHIFT 24
#define CDSTREAM_SECTOR_MASK 0xffffff

// CdStream::GetStatus's codes, besides 0 (idle)
#define CDSTREAM_STATUS_READING 255
#define CDSTREAM_STATUS_QUEUED 250
#define CDSTREAM_STATUS_READ_ERROR 254

struct SDL_IOStream;

namespace CdStream
{
void Init(int numChannels);
void Shutdown();
// an image's file: samp.saa's or the disk's, a .img that isn't there is looked for as .img.zst. NULL if there's none
SDL_IOStream* OpenImage(const char* pFilename);
int Open(const char* pFilename);            // the image's handle (a stream position's top bits), -1 if it can't be opened or no slot is left
// mod loader: an image that isn't a file (the mods' streamed files), the stream stays open until RemoveImages.
// -1 if no slot is left
int OpenStream(SDL_IOStream* pStream);
int64 GetImageSize(int handle);            // an image's size in bytes, 0 for a handle that isn't open
int Read(int cid, void* pBuffer, unsigned int posn, unsigned int size);
int GetStatus(int cid);
int GetLastPosn();
int Sync(int cid);
bool SyncFor(int cid, uint64 nUntilNs);            // the same, but gives up at that time of SDL_GetTicksNS: false then
void RemoveImages();
}
