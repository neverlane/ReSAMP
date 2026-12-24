// the user track player (AEUserRadioTrackManager.cpp), which scans "User Tracks" in My Documents and makes a
// decoder for one of them
#pragma once

#include "../../Core/_types.h"

#include <mutex>

#include <vector>

class CAEStreamingDecoder;

// the types a track's extension gives. The original's 3 and 4 are Windows Media's and QuickTime's
enum
{
    USER_TRACK_NONE,
    USER_TRACK_OGG,
    USER_TRACK_WAV,
    USER_TRACK_MP3,
    USER_TRACK_FLAC,
    NUM_USER_TRACK_TYPES,
};

// m_nScanState's values
enum
{
    USER_TRACKS_SCAN_IDLE,
    USER_TRACKS_SCAN_RUNNING,
    USER_TRACKS_SCAN_DONE,
    USER_TRACKS_SCAN_FAILED,
};

// one of sa-utrax.dat's: where a track's path is in sa-ufiles.dat, and its type
struct tUserTrackInfo
{
    int32 m_nPathOffset;
    int32 m_nPathLength;
    int32 m_nType;
};

class CUserTracksStuff
{
public:
    tUserTrackInfo* m_pTrackInfo; // sa-utrax.dat
    bool m_bTracksLoaded;
    bool m_bInitialised;
    uint16 m_nNumTracks;
    bool m_bDecoderAvailable[NUM_USER_TRACK_TYPES];
    int32 m_nScanState;          // 1 while the scan runs, 2 when it worked and 3 when it failed
    std::mutex m_TrackInfoMutex; // the stream thread reads the table the main thread replaces after a scan

    // the scan's result, cleared once it's read as finished
    int32 GetScanResult()
    {
        int32 Result = m_nScanState;
        if (Result >= 2 && Result <= 3)
            m_nScanState = 0;
        return Result;
    }
    int32 GetNumTracks()
    {
        return m_nNumTracks;
    }
    bool HasTracks()
    {
        return GetNumTracks() > 0;
    }

    CUserTracksStuff();
    ~CUserTracksStuff();
    void Func4f2fb0();
    bool readSaUtraxDat();
    char* GetTrackPath(int32 TrackID);
    char* RetrievePathFromShortcutFile(const char* pShortcut);
    int32 getAudioFileTypeByName(const char* pName);
    // the next track by the play mode
    int32 GetNextTrackID();
    bool IsShortcutFile(const char* pName);
    // the front end's play mode
    int8 GetPlayMode();
    void SetLastTrackID(int32 TrackID);
    bool InitializeUtrax();
    // a decoder for one of the tracks
    CAEStreamingDecoder* CreateDecoder(int32 TrackID);
    int32 writeSaUtraxDat(char* pPath, std::vector<tUserTrackInfo*>* pTracks, FILE* file, int32* pOffset, int32 depth);
    bool startUtraxThread();
};

extern CUserTracksStuff userTracksStuff;
