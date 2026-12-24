// sa-mp's samp.saa in the game's file opens: what samp.dll's dllmain.cpp (the load) and filehooks.cpp (the kernel32
// CreateFileA/ReadFile/... hooks) did, as direct calls at the game's file open choke points
#pragma once

#include "ArchiveFS.h"

#include <stdio.h>

struct SDL_IOStream;

// dllmain's load of samp.saa from the game's folder (the working directory): false if it isn't there or isn't an
// archive. sa-mp loads it whenever samp.dll is in, here for a network launch only
bool ArchiveLoad();
void ArchiveUnload();

// as Arch_CreateFileA: a path's file in the archive, matched by its file name alone (the folders don't count, a
// trailing space is dropped) and in any case. FS_INVALID_FILE when there's no archive or no such file
AFS_FILE_INDEX ArchiveFindFile(const char* path);
// a file's data and size, NULL if it isn't in the archive. The data stays until the archive is unloaded
const uint8* ArchiveGetFile(const char* path, uint32* pdwSize);
const uint8* ArchiveGetFile(uint32 dwFileHash, uint32* pdwSize);

// gives another file to open in place of path, ahead of the archive and the disk, or NULL (the mod loader's)
typedef const char* (*FileReplaceFunc)(const char* path, const char* mode);
void ArchiveSetFileReplace(FileReplaceFunc pFunc);

// the game's stdio open: the archive's file first, as the hooked CreateFileA served it, the disk (GameFOpen) after.
// only a read opens from the archive, the hook served writes from it too
FILE* ArchiveFOpen(const char* path, const char* mode);
// the same for sdl's streams (the cd stream's images)
SDL_IOStream* ArchiveIOFromFile(const char* path, const char* mode);
