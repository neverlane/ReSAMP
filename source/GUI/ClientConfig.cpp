#include "ClientConfig.h"

#include "../App/Skeleton.h"
#include "../Core/Console.h"
#include "../Core/FileMgr.h"
#include "../Core/MemoryMgr.h"
#include "../Core/Platform/platform.h"
#include "../FrontEnd/MenuSettings.h"
#include "../Peds/IK/IKChain.h"
#include "../Peds/Player.h"
#include "../Peds/PlayerPed.h"
#include "../World/Camera/Camera.h"
#include "DXUT/GuiBase.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

CConfig* g_pConfig;
bool g_bHeadMove = true;
static char s_dataDirectory[GAME_MAX_PATH];

CConfig::CConfig(const char* file)
{
    memset(m_entries, 0, sizeof(m_entries));
    memset(m_occupied, 0, sizeof(m_occupied));
    m_filename[0] = 0;
    m_upperBound = 0;
    m_loading = m_saveDeferred = false;
    if (file && *file)
    {
        StrCopy(m_filename, file);
        Load();
    }
}

CConfig::~CConfig()
{
    for (int i = 0; i < MAX_ENTRIES; i++)
        if (m_occupied[i])
            CMemoryMgr::Free(m_entries[i].stringValue);
}

void CConfig::FindFirstFree()
{
    int last = 0;
    for (int i = 0; i < MAX_ENTRIES; i++)
        if (m_occupied[i])
            last = i;
    m_upperBound = last + 1;
}

int CConfig::GetIndex(const char* name)
{
    for (int i = 0; i < m_upperBound; i++)
        if (m_occupied[i] && !StrICmp(name, m_entries[i].name))
            return i;
    return -1;
}

int CConfig::CreateEntry(const char* name)
{
    int index = 0;
    while (index < MAX_ENTRIES && m_occupied[index])
        index++;
    if (index == MAX_ENTRIES || strlen(name) > MAX_ENTRY_NAME)
        return -1;
    ConfigEntry& entry = m_entries[index];
    StrCopy(entry.name, name);
    StrLower(entry.name);
    entry.readOnly = FALSE;
    entry.type = VALUE_TYPE_NONE;
    entry.stringValue = nullptr;
    m_occupied[index] = TRUE;
    FindFirstFree();
    return index;
}

int CConfig::GetIntValue(const char* name)
{
    int i = GetIndex(name);
    if (i < 0 || m_entries[i].type != VALUE_TYPE_INT)
        return 0;
    return m_entries[i].intValue;
}

const char* CConfig::GetStringValue(const char* name)
{
    int i = GetIndex(name);
    if (i < 0 || m_entries[i].type != VALUE_TYPE_STRING)
        return nullptr;
    return m_entries[i].stringValue;
}

int CConfig::GetType(const char* text)
{
    if (!text || !*text)
        return VALUE_TYPE_NONE;
    size_t length = strlen(text);
    if (length > 1 && text[0] == '"' && text[length - 1] == '"')
        return VALUE_TYPE_STRING;
    return strchr(text, '.') ? VALUE_TYPE_FLOAT : VALUE_TYPE_INT;
}

bool CConfig::Save()
{
    if (m_loading)
    {
        m_saveDeferred = true;
        return TRUE;
    }
    if (!m_filename[0])
        return FALSE;
    FILE* file = GameFOpen(m_filename, "w");
    if (!file)
        return FALSE;
    for (int i = 0; i < MAX_ENTRIES; i++)
    {
        if (!m_occupied[i])
            continue;
        ConfigEntry& entry = m_entries[i];
        switch (entry.type)
        {
            case VALUE_TYPE_INT:
                fprintf(file, "%s=%d\n", entry.name, entry.intValue);
                break;
            case VALUE_TYPE_STRING:
                if (entry.stringValue)
                    fprintf(file, "%s=\"%s\"\n", entry.name, entry.stringValue);
                break;
            case VALUE_TYPE_FLOAT:
                fprintf(file, "%s=%f\n", entry.name, (double)entry.floatValue);
                break;
        }
    }
    fclose(file);
    return TRUE;
}

// read-only entries refuse plain writes, a read-only write locks the entry
int CConfig::PrepareWrite(const char* name, bool readOnly)
{
    int i = GetIndex(name);
    if (i < 0)
        i = CreateEntry(name);
    if (i < 0)
        return -1;
    if (!readOnly && m_entries[i].readOnly)
        return -1;
    if (readOnly)
        m_entries[i].readOnly = TRUE;
    return i;
}

bool CConfig::Write(const char* name, int value, bool readOnly)
{
    int i = PrepareWrite(name, readOnly);
    if (i < 0)
        return FALSE;
    m_entries[i].intValue = value;
    m_entries[i].type = VALUE_TYPE_INT;
    Save();
    return TRUE;
}

bool CConfig::Write(const char* name, const char* value, bool readOnly)
{
    int i = PrepareWrite(name, readOnly);
    if (i < 0)
        return FALSE;
    if (!value)
        value = "";
    size_t size = strlen(value) + 1;
    char* copy = (char*)CMemoryMgr::Malloc(size, 0);
    if (!copy)
        return FALSE;
    memcpy(copy, value, size);
    CMemoryMgr::Free(m_entries[i].stringValue);
    m_entries[i].stringValue = copy;
    m_entries[i].type = VALUE_TYPE_STRING;
    Save();
    return TRUE;
}

bool CConfig::Write(const char* name, float value, bool readOnly)
{
    int i = PrepareWrite(name, readOnly);
    if (i < 0)
        return FALSE;
    m_entries[i].floatValue = value;
    m_entries[i].type = VALUE_TYPE_FLOAT;
    Save();
    return TRUE;
}

void CConfig::WriteRaw(const char* name, char* value)
{
    switch (GetType(value))
    {
        case VALUE_TYPE_FLOAT:
            Write(name, (float)atof(value));
            break;
        case VALUE_TYPE_STRING:
        {
            size_t length = strlen(value);
            memmove(value, value + 1, length - 1);
            value[length - 2] = 0;
            Write(name, value);
            break;
        }
        case VALUE_TYPE_INT:
            Write(name, atoi(value));
            break;
    }
}

bool CConfig::Load()
{
    FILE* file = GameFOpen(m_filename, "r");
    if (!file)
        return FALSE;
    m_loading = true;
    char line[260], name[260], value[260];
    while (fgets(line, 256, file))
    {
        char* p = line;
        int nameLength = 0, valueLength = 0;
        while (*p == ' ' || *p == '\t')
            p++;
        if (!*p || *p == ';' || *p == '\n' || *p == '[')
            continue;
        while (*p && *p != ' ' && *p != '=' && *p != '\n' && *p != '\t' && *p != ';')
            name[nameLength++] = (char)toupper((unsigned char)*p++);
        if (!nameLength)
            continue;
        name[nameLength] = 0;
        while (*p == ' ' || *p == '\t')
            p++;
        if (*p != '=')
            continue;
        do
            p++;
        while (*p == ' ' || *p == '\t');
        while (*p && *p != '\n')
            value[valueLength++] = *p++;
        if (!valueLength)
            continue;
        value[valueLength] = 0;
        p = value + valueLength - 1;
        while (p >= value && (*p == ' ' || *p == '\t' || *p == '\r'))
            *p-- = 0;
        WriteRaw(name, value);
    }
    fclose(file);
    m_loading = false;
    if (m_saveDeferred)
    {
        m_saveDeferred = false;
        Save();
    }
    return TRUE;
}

const char* ClientGetDataDirectory()
{
    return s_dataDirectory;
}

static void InitialisePaths()
{
    const char* userFiles = CFileMgr::GetUserDirectory();
    if (!userFiles || !*userFiles)
    {
        GetWorkingDirectory(s_dataDirectory, sizeof(s_dataDirectory));
        return;
    }
    snprintf(s_dataDirectory, sizeof(s_dataDirectory), "%s\\SAMP", userFiles);
    if (!PathExists(s_dataDirectory))
        MakeDirectory(s_dataDirectory);
    char screens[GAME_MAX_PATH];
    snprintf(screens, sizeof(screens), "%s\\screens", s_dataDirectory);
    if (!PathExists(screens))
        MakeDirectory(screens);
}

// samp only moves the engine's fps cap, the menu frame limiter still gates it. up to 1000 where sa-mp stops at 90
bool ClientSetFrameLimiter(int fps)
{
    if (fps < MIN_FPS_LIMIT || fps > 1000)
        return false;
    RsGlobal.maxFPS = fps;
    return true;
}

void ClientConfigInitialise()
{
    if (g_pConfig)
        return;
    InitialisePaths();
    char path[GAME_MAX_PATH];
    snprintf(path, sizeof(path), "%s\\sa-mp.cfg", s_dataDirectory);
    g_pConfig = new CConfig(path);

    g_guiSettings.fontSize = g_pConfig->GetIntValue("fontsize");
    g_guiSettings.fontWeight = g_pConfig->GetIntValue("fontweight");
    const char* face = g_pConfig->GetStringValue("fontface");
    if (face && *face)
        StrCopy(g_guiSettings.fontFace, face);
    g_guiSettings.timestamps = g_pConfig->GetIntValue("timestamp") != 0;
    int pageSize = g_pConfig->GetIntValue("pagesize");
    if (pageSize >= 10 && pageSize <= 20)
        g_guiSettings.pageSize = pageSize;
    g_guiSettings.directMode = g_pConfig->GetIntValue("directmode") != 0;

    int limit = g_pConfig->GetIntValue("fpslimit");
    if (!limit)
    {
        g_pConfig->Write("fpslimit", 48);
        limit = 48;
    }
    if (!CMenuSettings::HasFpsLimit())
        ClientSetFrameLimiter(limit);
    CConsole::SaveConfig();

    // deviation: sa-mp's multicore setting is gone, the game always runs on every core

    g_bHeadMove = g_pConfig->GetIntValue("disableheadmove") == 0;
}

void ClientConfigShutdown()
{
    delete g_pConfig;
    g_pConfig = nullptr;
}
