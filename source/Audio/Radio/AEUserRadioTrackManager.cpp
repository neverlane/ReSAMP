// the user track player: scans "User Tracks" in My Documents into sa-ufiles.dat (the paths) and sa-utrax.dat (where
// each one is in it), and makes a decoder for one
#include "../../FrontEnd/Frontend.h"

#include <thread>
// shell links are windows'
#if defined(PLATFORM_WINDOWS)
#include <windows.h>

#include <initguid.h>
#include <shlguid.h>
#include <shlobj.h>
#endif
#include "../../Core/MemoryMgr.h"
#include "../../Core/Platform/platform.h"
#include "../../World/Camera/Camera.h"
#include "../Hardware/AEAudioUtility.h"
#include "../Hardware/AEDataStream.h"
#include "../Hardware/AEStreamingDecoder.h"
#include "../Hardware/AEUserTrackDecoder.h"
#include "../Hardware/AEVorbisDecoder.h"
#include "AEUserRadioTrackManager.h"

#include <stdio.h>
#include <string.h>
#include <vector>

struct tUserTrackFileType
{
    char m_Extension[8];
    int32 m_nType;
};

// the original's are .ogg, .mp3, .wav, .wma, .wmv, .aac, .m4a and .mov, through QuickTime and Windows Media:
// only what the portable decoders read is scanned
tUserTrackFileType audioFileTypes[4] = {
    {".ogg", USER_TRACK_OGG},
    {".mp3", USER_TRACK_MP3},
    {".wav", USER_TRACK_WAV},
    {".flac", USER_TRACK_FLAC},
};

#include "../../Core/FileMgr.h"

#include <tracy/Tracy.hpp>

// a file in the user files folder
static void GetUserFilePath(char* pPath, size_t size, const char* pName)
{
    snprintf(pPath, size, "%s" PATH_SEPARATOR_STRING "%s", CFileMgr::GetUserDirectory(), pName);
}

CUserTracksStuff::CUserTracksStuff()
{
    m_pTrackInfo = NULL;
    m_bTracksLoaded = false;
    m_bInitialised = false;
    m_nNumTracks = 0;
    m_nScanState = USER_TRACKS_SCAN_IDLE;
}

CUserTracksStuff userTracksStuff;

CUserTracksStuff::~CUserTracksStuff() {}

// AudioEngine's Shutdown calls it
void CUserTracksStuff::Func4f2fb0()
{
    std::lock_guard<std::mutex> lock(m_TrackInfoMutex);
    if (m_pTrackInfo)
        CMemoryMgr::Free(m_pTrackInfo);
    m_pTrackInfo = NULL;
    m_nNumTracks = 0;
}

bool CUserTracksStuff::InitializeUtrax()
{
    m_bTracksLoaded = m_bInitialised = readSaUtraxDat();
    for (int32 i = 0; i < NUM_USER_TRACK_TYPES; i++)
        m_bDecoderAvailable[i] = false;
    m_bDecoderAvailable[USER_TRACK_OGG] = true;
    m_bDecoderAvailable[USER_TRACK_WAV] = true;
    m_bDecoderAvailable[USER_TRACK_MP3] = true;
    m_bDecoderAvailable[USER_TRACK_FLAC] = true;
    return true;
}

bool CUserTracksStuff::readSaUtraxDat()
{
    ZoneScopedN("CUserTracksStuff::readSaUtraxDat");

    char path[512];
    GetUserFilePath(path, sizeof(path), "sa-utrax.dat");
    FILE* file = CFileMgr::OpenFile(path, "rb", true);
    tUserTrackInfo* pTrackInfo = NULL;
    uint16 numTracks = 0;

    if (file)
    {
        int32 size = CFileMgr::GetTotalSize(file);

        numTracks = (uint16)((uint32)size / sizeof(tUserTrackInfo));
        if (numTracks)
        {
            pTrackInfo = (tUserTrackInfo*)CMemoryMgr::Malloc(numTracks * sizeof(tUserTrackInfo), 0);
            CFileMgr::Read(file, (char*)pTrackInfo, numTracks * sizeof(tUserTrackInfo));
        }
        CFileMgr::CloseFile(file);
    }

    std::lock_guard<std::mutex> lock(m_TrackInfoMutex);
    if (m_pTrackInfo)
        CMemoryMgr::Free(m_pTrackInfo);
    m_pTrackInfo = pTrackInfo;
    m_nNumTracks = numTracks;
    return pTrackInfo != NULL;
}

// a new[] copy of the track's path, or NULL
char* CUserTracksStuff::GetTrackPath(int32 TrackID)
{
    tUserTrackInfo info;
    {
        std::lock_guard<std::mutex> lock(m_TrackInfoMutex);
        if (TrackID < 0 || TrackID >= m_nNumTracks || !m_pTrackInfo)
            return NULL;
        info = m_pTrackInfo[TrackID];
    }
    if (info.m_nPathLength <= 0 || info.m_nPathOffset < 0)
        return NULL;

    char path[512];
    GetUserFilePath(path, sizeof(path), "sa-ufiles.dat");
    FILE* file = CFileMgr::OpenFile(path, "rb", true);
    if (!file) // as in readSaUtraxDat
        return NULL;

    char* pPath = new char[info.m_nPathLength + 1];

    CFileMgr::Seek(file, info.m_nPathOffset, SEEK_SET);
    int32 numRead = CFileMgr::Read(file, pPath, info.m_nPathLength);
    CFileMgr::CloseFile(file);
    pPath[numRead > 0 ? numRead : 0] = '\0';
    return pPath;
}

// where a shortcut goes, a new[] copy, or NULL
char* CUserTracksStuff::RetrievePathFromShortcutFile(const char* pShortcut)
{
#if !defined(PLATFORM_WINDOWS)
    // no shell links off windows, a symbolic link in "User Tracks" stands for a shortcut and the scan
    // follows it as a file or folder (ReadDirectory and GetPathType see through it)
    (void)pShortcut;
    return NULL;
#else
    IShellLinkA* pShellLink;
    IPersistFile* pPersistFile;
    WIN32_FIND_DATAA FindData;
    WCHAR WidePath[MAX_PATH];

    if (FAILED(CoCreateInstance(CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, IID_IShellLinkA, (void**)&pShellLink)))
        return NULL;
    if (FAILED(pShellLink->QueryInterface(IID_IPersistFile, (void**)&pPersistFile)))
    {
        pShellLink->Release();
        return NULL;
    }
    MultiByteToWideChar(CP_ACP, 0, pShortcut, -1, WidePath, MAX_PATH);
    if (FAILED(pPersistFile->Load(WidePath, STGM_READ)))
    {
        pPersistFile->Release();
        pShellLink->Release();
        return NULL;
    }

    char* pPath = new char[MAX_PATH];
    HRESULT Result = pShellLink->GetPath(pPath, MAX_PATH, &FindData, SLGP_SHORTPATH);

    pPersistFile->Release();
    pShellLink->Release();
    return SUCCEEDED(Result) ? pPath : NULL;
#endif
}

int32 CUserTracksStuff::getAudioFileTypeByName(const char* pName)
{
    const char* pExtension = strrchr(pName, '.');

    if (!pExtension)
        return USER_TRACK_NONE;
    for (uint32 i = 0; i < sizeof(audioFileTypes) / sizeof(audioFileTypes[0]); i++)
    {
        if (!StrICmp(audioFileTypes[i].m_Extension, pExtension))
            return audioFileTypes[i].m_nType;
    }
    return USER_TRACK_NONE;
}

// the next track by the play mode, or -1
int32 CUserTracksStuff::GetNextTrackID()
{
    if (m_nNumTracks == 0)
        return -1;

    switch (FrontEndMenuManager.m_PrefsPlayMode)
    {
        case AE_PLAY_MODE_RADIO:
        case AE_PLAY_MODE_RANDOM:
        {
            int32 TrackID;

            do
                TrackID = CAEAudioUtility::GetRandomNumberInRange(0, m_nNumTracks - 1);
            while (m_nNumTracks > 1 && TrackID == FrontEndMenuManager.m_PrefsLastUserTrackID);
            FrontEndMenuManager.m_PrefsLastUserTrackID = TrackID;
            return TrackID;
        }
        case AE_PLAY_MODE_SEQUENTIAL:
            FrontEndMenuManager.m_PrefsLastUserTrackID = (FrontEndMenuManager.m_PrefsLastUserTrackID + 1) % m_nNumTracks;
            return FrontEndMenuManager.m_PrefsLastUserTrackID;
    }
    return -1;
}

bool CUserTracksStuff::IsShortcutFile(const char* pName)
{
    const char* pExtension = strrchr(pName, '.');

    if (pExtension && !StrICmp(pExtension, ".lnk"))
        return true;
    return false;
}

int8 CUserTracksStuff::GetPlayMode()
{
    return FrontEndMenuManager.m_PrefsPlayMode;
}

void CUserTracksStuff::SetLastTrackID(int32 TrackID)
{
    if (TrackID != -1)
        FrontEndMenuManager.m_PrefsLastUserTrackID = TrackID;
}

// a decoder for one of the tracks, or NULL. The type is the path's: an sa-utrax.dat from before the portable decoders
// has the old types' numbers
CAEStreamingDecoder* CUserTracksStuff::CreateDecoder(int32 TrackID)
{
    ZoneScopedN("CUserTracksStuff::CreateDecoder");

    if (!m_bTracksLoaded)
        return NULL;

    // the bounds are checked under the table's lock
    char* pPath = GetTrackPath(TrackID);

    if (!pPath)
        return NULL;

    int32 type = getAudioFileTypeByName(pPath);

    if (type == USER_TRACK_NONE || !m_bDecoderAvailable[type])
    {
        delete[] pPath;
        return NULL;
    }

    CAEStreamingDecoder* pDecoder = NULL;
    CAEDataStream* pStream = new CAEDataStream(TrackID, pPath, 0, 0, false);

    if (!pStream)
        return NULL;

    if (!pStream->Initialise())
    {
        delete pStream;
        return NULL;
    }

    switch (type)
    {
        case USER_TRACK_OGG:
            pDecoder = new CAEVorbisDecoder(pStream, true);
            break;
        case USER_TRACK_WAV:
            pDecoder = new CAEUserTrackDecoder(pStream, CAEUserTrackDecoder::FORMAT_WAV);
            break;
        case USER_TRACK_MP3:
            pDecoder = new CAEUserTrackDecoder(pStream, CAEUserTrackDecoder::FORMAT_MP3);
            break;
        case USER_TRACK_FLAC:
            pDecoder = new CAEUserTrackDecoder(pStream, CAEUserTrackDecoder::FORMAT_FLAC);
            break;
    }
    if (!pDecoder)
        delete pStream;
    return pDecoder;
}

// writes the paths of the tracks in a folder, and in the folders in it, to sa-ufiles.dat, and adds a
// tUserTrackInfo for each one to pTracks; the shortcuts in "User Tracks" itself are followed. The number of tracks
int32 CUserTracksStuff::writeSaUtraxDat(char* pPath, std::vector<tUserTrackInfo*>* pTracks, FILE* file, int32* pOffset, int32 depth)
{
    DirectoryEntry FindData;

    if (depth >= 15)
        return 0;

    int32 numTracks = 0;
    Directory* pFind = OpenDirectory(pPath);
    if (pFind)
    {
        while (ReadDirectory(pFind, &FindData))
        {
            if (FindData.name[0] == '.')
                continue;
            if (FindData.isDirectory)
            {
                char* pFolder = new char[strlen(pPath) + strlen(FindData.name) + 2];

                strcpy(pFolder, pPath);
                strcat(pFolder, PATH_SEPARATOR_STRING);
                strcat(pFolder, FindData.name);
                numTracks += writeSaUtraxDat(pFolder, pTracks, file, pOffset, depth + 1);
                delete[] pFolder;
            }
            else if (depth == 0 && IsShortcutFile(FindData.name))
            {
                char* pShortcut = new char[strlen(pPath) + strlen(FindData.name) + 2];

                strcpy(pShortcut, pPath);
                strcat(pShortcut, PATH_SEPARATOR_STRING);
                strcat(pShortcut, FindData.name);
                char* pTarget = RetrievePathFromShortcutFile(pShortcut);
                delete[] pShortcut;
                if (!pTarget)
                    continue;

                ePathType type = GetPathType(pTarget);

                if (type != PATH_NONE)
                {
                    if (type == PATH_DIRECTORY)
                    {
                        numTracks += writeSaUtraxDat(pTarget, pTracks, file, pOffset, 1);
                    }
                    else if (getAudioFileTypeByName(pTarget))
                    {
                        uint16 length = (uint16)strlen(pTarget);
                        tUserTrackInfo* pInfo = new tUserTrackInfo;

                        pInfo->m_nPathOffset = *pOffset;
                        pInfo->m_nPathLength = length;
                        pInfo->m_nType = getAudioFileTypeByName(pTarget);
                        CFileMgr::Write(file, pTarget, length);
                        pTracks->push_back(pInfo);
                        numTracks++;
                        *pOffset += length;
                    }
                }
                delete[] pTarget;
            }
            else if (getAudioFileTypeByName(FindData.name))
            {
                char* pFile = new char[strlen(pPath) + strlen(FindData.name) + 2];

                strcpy(pFile, pPath);
                strcat(pFile, PATH_SEPARATOR_STRING);
                strcat(pFile, FindData.name);
                uint16 length = (uint16)strlen(pFile);
                tUserTrackInfo* pInfo = new tUserTrackInfo;

                pInfo->m_nPathOffset = *pOffset;
                pInfo->m_nPathLength = length;
                pInfo->m_nType = getAudioFileTypeByName(pFile);
                CFileMgr::Write(file, pFile, length);
                delete[] pFile;
                pTracks->push_back(pInfo);
                numTracks++;
                *pOffset += length;
            }
        }
        CloseDirectory(pFind);
    }
    return numTracks;
}

// startUtraxThread's thread: the scan of My Documents' "User Tracks"
static void writeUtraxThread(void* pParam)
{
    CUserTracksStuff* pUserTracks = (CUserTracksStuff*)pParam;
    int32 offset = 0;

#if defined(PLATFORM_WINDOWS)
    // for the shell links' com objects
    CoInitialize(NULL);
#endif
    std::vector<tUserTrackInfo*> tracks;

    char filesPath[512];
    char tracksPath[512];
    GetUserFilePath(filesPath, sizeof(filesPath), "sa-ufiles.dat");
    GetUserFilePath(tracksPath, sizeof(tracksPath), "sa-utrax.dat");
    FILE* file = CFileMgr::OpenFile(filesPath, "wb");

    if (!file)
    {
        pUserTracks->m_nScanState = USER_TRACKS_SCAN_FAILED;
#if defined(PLATFORM_WINDOWS)
        CoUninitialize();
#endif
        return;
    }

    char path[512];
    GetUserFilePath(path, sizeof(path), "User Tracks" PATH_SEPARATOR_STRING);
    pUserTracks->writeSaUtraxDat(path, &tracks, file, &offset, 0);
    CFileMgr::CloseFile(file);
    file = CFileMgr::OpenFile(tracksPath, "wb");
    for (uint32 i = 0; i < tracks.size(); i++)
    {
        if (file)
            CFileMgr::Write(file, (char*)tracks[i], sizeof(tUserTrackInfo));
        delete tracks[i];
    }
    if (file)
        CFileMgr::CloseFile(file);
    FrontEndMenuManager.m_PrefsLastUserTrackID = 0;
    pUserTracks->m_nScanState = file ? USER_TRACKS_SCAN_DONE : USER_TRACKS_SCAN_FAILED;
#if defined(PLATFORM_WINDOWS)
    CoUninitialize();
#endif
}

// true when the scan has finished, either way; the first call starts it
bool CUserTracksStuff::startUtraxThread()
{
    bool bFinished = false;

    switch (m_nScanState)
    {
        case USER_TRACKS_SCAN_IDLE:
            m_nScanState = USER_TRACKS_SCAN_RUNNING;
            std::thread(writeUtraxThread, this).detach();
            return false;
        case USER_TRACKS_SCAN_RUNNING:
            return false;
        case USER_TRACKS_SCAN_DONE:
        case USER_TRACKS_SCAN_FAILED:
            bFinished = true;
            break;
    }
    return bFinished;
}
