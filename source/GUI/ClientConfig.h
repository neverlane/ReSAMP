#pragma once

// samp's sa-mp.cfg, key=value lines in <user files>\SAMP

#include "../Core/Platform/platform.h"

class CConfig
{
public:
    enum
    {
        MAX_ENTRIES = 512,
        MAX_ENTRY_NAME = 40
    };
    enum ValueType
    {
        VALUE_TYPE_NONE,
        VALUE_TYPE_INT,
        VALUE_TYPE_STRING,
        VALUE_TYPE_FLOAT
    };
    struct ConfigEntry
    {
        char name[MAX_ENTRY_NAME + 1];
        bool readOnly;
        int type;
        int intValue;
        float floatValue;
        char* stringValue;
    };

    CConfig(const char* file);
    ~CConfig();

    int GetIndex(const char* name);
    int GetIntValue(const char* name);
    const char* GetStringValue(const char* name);

    bool Write(const char* name, int value, bool readOnly = false);
    bool Write(const char* name, const char* value, bool readOnly = false);
    bool Write(const char* name, float value, bool readOnly = false);

    bool Save();
    bool Load();

private:
    ConfigEntry m_entries[MAX_ENTRIES];
    bool m_occupied[MAX_ENTRIES];
    char m_filename[GAME_MAX_PATH];
    int m_upperBound;
    bool m_loading, m_saveDeferred;

    void FindFirstFree();
    int CreateEntry(const char* name);
    int PrepareWrite(const char* name, bool readOnly);
    static int GetType(const char* text);
    void WriteRaw(const char* name, char* value);
};

extern CConfig* g_pConfig;

const char* ClientGetDataDirectory();            // <user files>\SAMP, falls back to the working dir

void ClientConfigInitialise();            // creates the data dir and g_pConfig, copies the gui keys into g_guiSettings
void ClientConfigShutdown();

#define MIN_FPS_LIMIT 20

bool ClientSetFrameLimiter(int fps);            // MIN_FPS_LIMIT to 1000, false when out of range

extern bool g_bHeadMove;            // head follows the camera, sa-mp.cfg disableheadmove
