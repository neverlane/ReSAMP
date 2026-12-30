#pragma once

#include "Transport/Synchronization.h"

// the console's syncrecord: everyone's sync, ours too, into a new folder of the user files' SAMP/syncrecord as the .rec
// files a server's npcs play (RecordPlayerData's). a file is of one player on foot or in one vehicle, the next is
// name_2.rec, and their times are all from the recording's start: played together they go as they went
class CSyncRecord
{
public:
    static void Init();
    static void Start();
    static void Stop();
    static void Add(uint16 nPlayer, const ONFOOT_SYNC_DATA& sync);            // INVALID_PLAYER_ID is us
    static void Add(uint16 nPlayer, const INCAR_SYNC_DATA& sync);
};
