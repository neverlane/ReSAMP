// the plugin itself: cleo's CScriptEngine and CTextManager, without the saving and the version checks
#include "Cleo.h"

#include <Core/_crt_extensions.h>

#include <algorithm>
#include <ctype.h>
#include <string.h>
#include <string>
#include <vector>

#define CLEO_DIRECTORY "cleo"
// the last keys typed, as the cheat string kept them
#define CHEAT_STRING_LENGTH 30

int32 g_aVariables[NUM_CLEO_VARIABLES];

static std::vector<tCleoScript> s_Scripts;
static char s_szCheat[CHEAT_STRING_LENGTH + 1];
static std::string s_Directory;

static std::string JoinPath(const std::string& dir, const char* pName)
{
    if (dir.empty())
        return pName;
    char last = dir.back();
    if (last == '\\' || last == '/')
        return dir + pName;
    return dir + PATH_SEPARATOR_STRING + pName;
}

static bool IsAbsolutePath(const char* pPath)
{
    return pPath[0] == '\\' || pPath[0] == '/' || (pPath[0] && pPath[1] == ':');
}

static bool HasExtension(const char* pName, const char* pExtension)
{
    const char* pDot = strrchr(pName, '.');
    return pDot && StrICmp(pDot + 1, pExtension) == 0;
}

static std::string GetCleoDirectory()
{
    return JoinPath(g_resamp->GetGameDirectory(), CLEO_DIRECTORY);
}

static FILE* OpenGameFile(const std::string& path, const char* pMode)
{
    char resolved[MAX_RESOLVED_PATH];
    return g_resamp->GetFiles()->ResolvePath(path.c_str(), resolved, sizeof(resolved)) ? fopen(resolved, pMode) : NULL;
}

// the folder's files with one of the extensions, sorted as windows lists them
static std::vector<std::string> ListFiles(const std::string& dir, const char* const* ppExtensions, int numExtensions)
{
    std::vector<std::string> names;
    IFiles* pFiles = g_resamp->GetFiles();
    char resolved[MAX_RESOLVED_PATH];
    void* pDir = pFiles->ResolvePath(dir.c_str(), resolved, sizeof(resolved)) ? pFiles->OpenDirectory(resolved) : NULL;
    if (!pDir)
        return names;
    char name[MAX_RESOLVED_PATH];
    bool bDirectory;
    while (pFiles->ReadDirectory(pDir, name, sizeof(name), &bDirectory))
    {
        if (bDirectory)
            continue;
        for (int i = 0; i < numExtensions; i++)
        {
            if (HasExtension(name, ppExtensions[i]))
            {
                names.push_back(name);
                break;
            }
        }
    }
    pFiles->CloseDirectory(pDir);
    std::sort(names.begin(), names.end(), [](const std::string& a, const std::string& b) { return StrICmp(a.c_str(), b.c_str()) < 0; });
    return names;
}

// fxt: "KEY text" lines, '#' starts a comment
static void LoadFxt(const std::string& path)
{
    FILE* fp = OpenGameFile(path, "r");
    if (!fp)
        return;
    char line[1024];
    while (fgets(line, sizeof(line), fp))
    {
        char* pComment = strchr(line, '#');
        if (pComment)
            *pComment = '\0';
        char* pKey = line;
        while (*pKey && isspace((uint8)*pKey))
            pKey++;
        char* pText = pKey;
        while (*pText && !isspace((uint8)*pText))
            pText++;
        if (*pText == '\0' || pText == pKey)
            continue;
        *pText++ = '\0';
        while (*pText && isspace((uint8)*pText))
            pText++;
        char* pEnd = pText + strlen(pText);
        while (pEnd > pText && isspace((uint8)pEnd[-1]))
            pEnd--;
        *pEnd = '\0';
        g_resamp->GetText()->SetGameText(pKey, pText);
    }
    fclose(fp);
}

CScript* StartScript(const char* pFileName, bool bMission)
{
    std::string path = IsAbsolutePath(pFileName) ? std::string(pFileName) : JoinPath(GetCleoDirectory(), pFileName);
    FILE* fp = OpenGameFile(path, "rb");
    if (!fp)
        return NULL;
    fseek(fp, 0, SEEK_END);
    long size = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    std::vector<uint8> code(size > 0 ? size : 0);
    bool bRead = size > 0 && fread(code.data(), 1, size, fp) == (size_t)size;
    fclose(fp);
    if (!bRead)
        return NULL;

    const char* pName = pFileName;
    for (const char* p = pFileName; *p; p++)
    {
        if (*p == '\\' || *p == '/')
            pName = p + 1;
    }
    CScript* pScript = g_scripts->CreateScript(pName, code.data(), (uint32)code.size(), 0, bMission);
    if (pScript)
        s_Scripts.push_back({pScript, 0, 0, 0});
    return pScript;
}

tCleoScript* FindScript(CScript* pScript)
{
    for (tCleoScript& script : s_Scripts)
    {
        if (script.pScript == pScript)
            return &script;
    }
    return NULL;
}

CScript* FindNamedScript(const char* pName)
{
    // the mission goes first
    CScript* pFound = NULL;
    for (tCleoScript& script : s_Scripts)
    {
        if (StrNICmp(script.pScript->name, pName, SCRIPT_NAME_LENGTH) == 0 && (!pFound || script.pScript->mission))
            pFound = script.pScript;
    }
    // sampfuncs' started ones too
    for (CScript* pScript = g_scripts->GetFirst(); pScript && !pFound; pScript = pScript->next)
    {
        if (pScript->custom && StrNICmp(pScript->name, pName, SCRIPT_NAME_LENGTH) == 0)
            pFound = pScript;
    }
    return pFound;
}

// keys just pressed, the newest last
static void UpdateCheatString()
{
    IInput* pInput = g_resamp->GetInput();
    for (int32 key = '0'; key <= 'z'; key++)
    {
        if (!isalnum(key) || !pInput->IsCharPressed(key))
            continue;
        size_t len = strlen(s_szCheat);
        if (len == CHEAT_STRING_LENGTH)
        {
            memmove(s_szCheat, s_szCheat + 1, CHEAT_STRING_LENGTH - 1);
            len--;
        }
        s_szCheat[len] = (char)toupper(key);
        s_szCheat[len + 1] = '\0';
    }
}

bool TestCheat(const char* pCheat)
{
    size_t len = strlen(pCheat);
    size_t typed = strlen(s_szCheat);
    if (len == 0 || len > typed || StrICmp(s_szCheat + typed - len, pCheat) != 0)
        return false;
    s_szCheat[0] = '\0';
    return true;
}

const char* ResolvePath(const char* pPath, char* pBuffer, size_t size)
{
    std::string path = IsAbsolutePath(pPath) ? std::string(pPath) : JoinPath(s_Directory, pPath);
    g_resamp->GetFiles()->ResolvePath(path.c_str(), pBuffer, (uint32)size);
    return pBuffer;
}

void SetDirectory(const char* pPath)
{
    s_Directory = IsAbsolutePath(pPath) ? std::string(pPath) : JoinPath(s_Directory, pPath);
}

void SetDirectoryToGame()
{
    s_Directory = g_resamp->GetGameDirectory();
}

void SetDirectoryToUser()
{
    s_Directory = g_resamp->GetFiles()->GetUserDirectory();
}

class CCleoPlugin final : public IPlugin
{
public:
    const char* GetName() override
    {
        return "CLEO 4.4.4";
    }

    bool OnLoad(IReSAMP* resamp) override
    {
        InitScriptArgs(resamp);
        RegisterCleoCommands();
        RegisterIniFilesCommands();
        RegisterFileSystemOperationsCommands();
        RegisterIntOperationsCommands();
        return true;
    }

    void OnScriptsStart() override
    {
        memset(g_aVariables, 0, sizeof(g_aVariables));
        s_szCheat[0] = '\0';
        SetDirectoryToGame();

        std::string cleoDir = GetCleoDirectory();
        static const char* const s_apTextExtensions[] = {"fxt"};
        std::string textDir = JoinPath(cleoDir, "cleo_text");
        for (const std::string& name : ListFiles(textDir, s_apTextExtensions, 1))
            LoadFxt(JoinPath(textDir, name.c_str()));

        // cs4 and cs3 are cleo 4's and 3's compatibility modes, which only differ in what this port leaves out
        static const char* const s_apScriptExtensions[] = {"cs", "cs4", "cs3"};
        std::vector<std::string> names = ListFiles(cleoDir, s_apScriptExtensions, 3);
        for (const std::string& name : names)
        {
            if (!StartScript(name.c_str(), false))
                Print("! cleo: %s didn't load", name.c_str());
        }
        if (!names.empty())
            Print("* cleo: %d scripts loaded", (int)s_Scripts.size());
    }

    void OnScriptsStop() override
    {
        s_Scripts.clear();
        CommandsShutdown();
    }

    void OnScriptsProcessed() override
    {
        UpdateCheatString();
    }

    void OnScriptEnded(ReSAMPScript* script) override
    {
        s_Scripts.erase(std::remove_if(s_Scripts.begin(), s_Scripts.end(), [=](const tCleoScript& other) { return other.pScript == script; }), s_Scripts.end());
        CommandsScriptEnded(script);
    }
};

RESAMP_PLUGIN(CCleoPlugin)
