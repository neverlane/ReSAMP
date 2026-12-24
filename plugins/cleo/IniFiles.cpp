// cleo's IniFiles plugin, behaves like GetPrivateProfileString/WritePrivateProfileString
#include "Cleo.h"

#include <Core/_crt_extensions.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

// the plugin's buffers
#define INI_VALUE_LENGTH 100

struct tIniFile
{
    std::vector<std::string> lines;
    std::string newline;
};

static std::string Trim(const std::string& s)
{
    size_t start = s.find_first_not_of(" \t\r\n");
    if (start == std::string::npos)
        return "";
    size_t end = s.find_last_not_of(" \t\r\n");
    return s.substr(start, end - start + 1);
}

static bool LoadIni(const char* pPath, tIniFile& ini)
{
#if defined(PLATFORM_WINDOWS)
    ini.newline = "\r\n";
#else
    ini.newline = "\n";
#endif
    FILE* fp = fopen(pPath, "rb");
    if (!fp)
        return false;
    std::string data;
    char buffer[4096];
    size_t read;
    while ((read = fread(buffer, 1, sizeof(buffer), fp)) > 0)
        data.append(buffer, read);
    fclose(fp);

    size_t start = 0;
    while (start < data.size())
    {
        size_t end = data.find('\n', start);
        if (end == std::string::npos)
            end = data.size();
        std::string line = data.substr(start, end - start);
        if (!line.empty() && line.back() == '\r')
        {
            line.pop_back();
            ini.newline = "\r\n";
        }
        else if (end < data.size())
            ini.newline = "\n";
        ini.lines.push_back(line);
        start = end + 1;
    }
    return true;
}

// a "[section]" line's name, false if it isn't one
static bool GetSectionName(const std::string& line, std::string& name)
{
    std::string trimmed = Trim(line);
    if (trimmed.size() < 2 || trimmed[0] != '[')
        return false;
    size_t close = trimmed.find(']');
    if (close == std::string::npos)
        return false;
    name = Trim(trimmed.substr(1, close - 1));
    return true;
}

// a "key=value" line's parts, false if it isn't one
static bool GetKeyValue(const std::string& line, std::string& key, std::string& value)
{
    size_t equals = line.find('=');
    if (equals == std::string::npos)
        return false;
    key = Trim(line.substr(0, equals));
    value = Trim(line.substr(equals + 1));
    return !key.empty();
}

// the key's line in the section, -1 if it isn't there; pSectionEnd gets the line after the section's last key
static int32 FindKey(const tIniFile& ini, const char* pSection, const char* pKey, int32* pSectionEnd)
{
    bool bInSection = false;
    if (pSectionEnd)
        *pSectionEnd = -1;
    for (size_t i = 0; i < ini.lines.size(); i++)
    {
        std::string name, key, value;
        if (GetSectionName(ini.lines[i], name))
        {
            bInSection = StrICmp(name.c_str(), pSection) == 0;
            if (bInSection && pSectionEnd)
                *pSectionEnd = (int32)i + 1;
            continue;
        }
        if (!bInSection || !GetKeyValue(ini.lines[i], key, value))
            continue;
        if (pSectionEnd)
            *pSectionEnd = (int32)i + 1;
        if (StrICmp(key.c_str(), pKey) == 0)
            return (int32)i;
    }
    return -1;
}

static bool ReadIniString(const char* pPath, const char* pSection, const char* pKey, std::string& value)
{
    tIniFile ini;
    if (!LoadIni(pPath, ini))
        return false;
    int32 line = FindKey(ini, pSection, pKey, NULL);
    if (line < 0)
        return false;
    std::string key;
    GetKeyValue(ini.lines[line], key, value);
    // GetPrivateProfileString drops a pair of quotes around it
    if (value.size() >= 2 && (value[0] == '"' || value[0] == '\'') && value.back() == value[0])
        value = value.substr(1, value.size() - 2);
    return true;
}

static bool WriteIniString(const char* pPath, const char* pSection, const char* pKey, const char* pValue)
{
    tIniFile ini;
    LoadIni(pPath, ini);
    int32 sectionEnd;
    int32 line = FindKey(ini, pSection, pKey, &sectionEnd);
    std::string entry = std::string(pKey) + "=" + pValue;
    if (line >= 0)
        ini.lines[line] = entry;
    else if (sectionEnd >= 0)
        ini.lines.insert(ini.lines.begin() + sectionEnd, entry);
    else
    {
        // a new section after the rest
        while (!ini.lines.empty() && Trim(ini.lines.back()).empty())
            ini.lines.pop_back();
        ini.lines.push_back(std::string("[") + pSection + "]");
        ini.lines.push_back(entry);
    }

    FILE* fp = fopen(pPath, "wb");
    if (!fp)
        return false;
    bool bResult = true;
    for (const std::string& text : ini.lines)
    {
        bResult &= fwrite(text.data(), 1, text.size(), fp) == text.size();
        bResult &= fwrite(ini.newline.data(), 1, ini.newline.size(), fp) == ini.newline.size();
    }
    fclose(fp);
    return bResult;
}

struct tIniArgs
{
    char path[MAX_RESOLVED_PATH];
    char section[INI_VALUE_LENGTH];
    char key[INI_VALUE_LENGTH];
};

// the file, the section and the key; a relative path is under cleo's folder (the plugin made it full so windows
// didn't look in its own)
static void ReadIniArgs(CScript* pScript, tIniArgs& args)
{
    char path[INI_VALUE_LENGTH];
    ReadStringArg(pScript, path, sizeof(path));
    ReadStringArg(pScript, args.section, sizeof(args.section));
    ReadStringArg(pScript, args.key, sizeof(args.key));
    ResolvePath(path, args.path, sizeof(args.path));
}

// 0AF0=4,%4d% = get_int_from_ini_file %1s% section %2s% key %3s%
static int8 CmdGetIntFromIni(CScript* pScript)
{
    tIniArgs args;
    ReadIniArgs(pScript, args);
    std::string value;
    bool bResult = ReadIniString(args.path, args.section, args.key, value);
    int32 result = 0;
    if (bResult)
    {
        const char* pValue = value.c_str();
        bool bHex = pValue[0] == '0' && (pValue[1] == 'x' || pValue[1] == 'X');
        result = bHex ? (int32)strtoul(pValue, NULL, 16) : (int32)strtol(pValue, NULL, 10);
    }
    // the plugin's default for a missing key, which also failed the condition
    WriteInt(pScript, bResult ? result : (int32)0x80000000);
    SetCondition(pScript, bResult);
    return 0;
}

// 0AF1=4,write_int %1d% to_ini_file %2s% section %3s% key %4s%
static int8 CmdWriteIntToIni(CScript* pScript)
{
    int32 value = ReadInt(pScript);
    tIniArgs args;
    ReadIniArgs(pScript, args);
    char text[INI_VALUE_LENGTH];
    snprintf(text, sizeof(text), "%d", value);
    SetCondition(pScript, WriteIniString(args.path, args.section, args.key, text));
    return 0;
}

// 0AF2=4,%4d% = get_float_from_ini_file %1s% section %2s% key %3s%
static int8 CmdGetFloatFromIni(CScript* pScript)
{
    tIniArgs args;
    ReadIniArgs(pScript, args);
    std::string value;
    bool bResult = ReadIniString(args.path, args.section, args.key, value) && !value.empty();
    if (bResult)
        WriteFloat(pScript, (float)atof(value.c_str()));
    else
        SkipArgs(pScript, 1);
    SetCondition(pScript, bResult);
    return 0;
}

// 0AF3=4,write_float %1d% to_ini_file %2s% section %3s% key %4s%
static int8 CmdWriteFloatToIni(CScript* pScript)
{
    float value = ReadFloat(pScript);
    tIniArgs args;
    ReadIniArgs(pScript, args);
    char text[INI_VALUE_LENGTH];
    snprintf(text, sizeof(text), "%g", value);
    SetCondition(pScript, WriteIniString(args.path, args.section, args.key, text));
    return 0;
}

// 0AF4=4,%4d% = read_string_from_ini_file %1s% section %2s% key %3s%
static int8 CmdReadStringFromIni(CScript* pScript)
{
    tIniArgs args;
    ReadIniArgs(pScript, args);
    std::string value;
    bool bResult = ReadIniString(args.path, args.section, args.key, value) && !value.empty();
    if (bResult)
    {
        if (value.size() >= INI_VALUE_LENGTH)
            value.resize(INI_VALUE_LENGTH - 1);
        WriteStringArg(pScript, value.c_str());
    }
    else
        SkipArgs(pScript, 1);
    SetCondition(pScript, bResult);
    return 0;
}

// 0AF5=4,write_string %1s% to_ini_file %2s% section %3s% key %4s%
static int8 CmdWriteStringToIni(CScript* pScript)
{
    char value[INI_VALUE_LENGTH];
    ReadStringArg(pScript, value, sizeof(value));
    tIniArgs args;
    ReadIniArgs(pScript, args);
    SetCondition(pScript, WriteIniString(args.path, args.section, args.key, value));
    return 0;
}

void RegisterIniFilesCommands()
{
    g_scripts->RegisterCommand(0x0AF0, CmdGetIntFromIni, false);
    g_scripts->RegisterCommand(0x0AF1, CmdWriteIntToIni, false);
    g_scripts->RegisterCommand(0x0AF2, CmdGetFloatFromIni, false);
    g_scripts->RegisterCommand(0x0AF3, CmdWriteFloatToIni, false);
    g_scripts->RegisterCommand(0x0AF4, CmdReadStringFromIni, false);
    g_scripts->RegisterCommand(0x0AF5, CmdWriteStringToIni, false);
}
