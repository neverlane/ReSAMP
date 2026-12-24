// inicfg: built into moonloader, boost's property_tree ini under it. A file's [section] key=value as a table of
// tables, read into the default given and written from one
#include "LuaNatives.h"
#include "LuaScript.h"
#include "MoonLoader.h"

#include <stdio.h>
#include <string.h>
#include <string>
#include <utility>
#include <vector>

namespace
{
// a section's keys or the file's sections, in the order they came
template <typename T>
struct Ordered
{
    std::vector<std::pair<std::string, T>> items;

    T* Find(const std::string& name)
    {
        for (auto& item : items)
            if (item.first == name)
                return &item.second;
        return nullptr;
    }
    // a name that's there again takes the old place
    T& Put(const std::string& name)
    {
        if (T* found = Find(name))
            return *found = T();
        items.emplace_back(name, T());
        return items.back().second;
    }
};

typedef Ordered<std::string> Section;
typedef Ordered<Section> Ini;

std::string Trim(const std::string& s)
{
    size_t begin = s.find_first_not_of(" \t\r\n\v\f");
    if (begin == std::string::npos)
        return std::string();
    size_t end = s.find_last_not_of(" \t\r\n\v\f");
    return s.substr(begin, end - begin + 1);
}

std::string FileError(const std::string& path, int line, const char* message)
{
    std::string error = path;
    if (line > 0)
        error += "(" + std::to_string(line) + ")";
    return error + ": " + message;
}

// read_ini's rules: ; and # comment lines, keys before a section are the top's (load has no use for them)
bool ReadIni(const std::string& path, Ini& ini, std::string& error)
{
    FILE* file = GameFOpen(path.c_str(), "rb");
    if (!file)
    {
        error = FileError(path, 0, "cannot open file");
        return false;
    }
    std::string text;
    char buffer[4096];
    size_t size;
    while ((size = fread(buffer, 1, sizeof(buffer), file)) > 0)
        text.append(buffer, size);
    fclose(file);
    if (text.compare(0, 3, "\xEF\xBB\xBF") == 0)
        text.erase(0, 3);

    Section top;
    Section* section = nullptr;
    int lineNumber = 0;
    size_t pos = 0;
    while (pos < text.size())
    {
        size_t eol = text.find('\n', pos);
        if (eol == std::string::npos)
            eol = text.size();
        std::string line = Trim(text.substr(pos, eol - pos));
        pos = eol + 1;
        lineNumber++;
        if (line.empty() || line[0] == ';' || line[0] == '#')
            continue;
        if (line[0] == '[')
        {
            size_t end = line.find(']');
            if (end == std::string::npos)
            {
                error = FileError(path, lineNumber, "unmatched '['");
                return false;
            }
            std::string name = Trim(line.substr(1, end - 1));
            if (ini.Find(name))
            {
                error = FileError(path, lineNumber, "duplicate section name");
                return false;
            }
            section = &ini.Put(name);
            continue;
        }
        size_t eq = line.find('=');
        if (eq == std::string::npos)
        {
            error = FileError(path, lineNumber, "'=' character not found in line");
            return false;
        }
        if (eq == 0)
        {
            error = FileError(path, lineNumber, "key expected");
            return false;
        }
        std::string key = Trim(line.substr(0, eq));
        Section& container = section ? *section : top;
        if (container.Find(key))
        {
            error = FileError(path, lineNumber, "duplicate key name");
            return false;
        }
        container.Put(key) = Trim(line.substr(eq + 1));
    }
    return true;
}

// write_ini's: empty sections aren't written
bool WriteIni(const std::string& path, const Ini& ini, std::string& error)
{
    FILE* file = GameFOpen(path.c_str(), "w");
    if (!file)
    {
        error = FileError(path, 0, "cannot open file");
        return false;
    }
    for (const auto& section : ini.items)
    {
        if (section.second.items.empty())
            continue;
        fprintf(file, "[%s]\n", section.first.c_str());
        for (const auto& key : section.second.items)
            fprintf(file, "%s=%s\n", key.first.c_str(), key.second.c_str());
    }
    bool bFailed = ferror(file) != 0;
    if (fclose(file) != 0 || bFailed)
    {
        error = FileError(path, 0, "write error");
        return false;
    }
    return true;
}

void ReplaceAll(std::string& s, const std::string& what, const std::string& with)
{
    for (size_t pos = 0; (pos = s.find(what, pos)) != std::string::npos; pos += with.size())
        s.replace(pos, what.size(), with);
}

// the first of *\config\?.ini, *\config\? and ? that's a file, * the moonloader folder
bool FindIni(const std::string& name, std::string& found)
{
    std::string paths = "*" PATH_SEPARATOR_STRING "config" PATH_SEPARATOR_STRING "?.ini;*" PATH_SEPARATOR_STRING "config" PATH_SEPARATOR_STRING "?;?";
    ReplaceAll(paths, "?", name);
    ReplaceAll(paths, "*", CMoonLoader::GetDirectory());
    size_t begin = 0;
    while (begin <= paths.size())
    {
        size_t end = paths.find(';', begin);
        if (end == std::string::npos)
            end = paths.size();
        std::string path = paths.substr(begin, end - begin);
        if (!path.empty() && g_resamp->GetFiles()->GetPathType(path.c_str()) == RESAMP_PATH_FILE)
        {
            found = path;
            return true;
        }
        begin = end + 1;
    }
    return false;
}

// the file argument, the script's own file name without one
std::string IniName(lua_State* L, int index)
{
    if (!lua_isnoneornil(L, index))
        return luaL_checkstring(L, index);
    CLuaScript* pScript = CLuaScript::FromState(L);
    if (!pScript)
        luaL_argerror(L, index, "file name expected");
    return pScript->m_filename;
}

// exactly true and false are booleans, what tonumber takes a number, the rest a string
void PushIniValue(lua_State* L, const std::string& value)
{
    if (value == "true")
    {
        lua_pushboolean(L, 1);
        return;
    }
    if (value == "false")
    {
        lua_pushboolean(L, 0);
        return;
    }
    lua_getglobal(L, "tonumber");
    lua_pushlstring(L, value.data(), value.size());
    lua_call(L, 1, 1);
    if (lua_isnil(L, -1))
    {
        lua_pop(L, 1);
        lua_pushlstring(L, value.data(), value.size());
    }
}

// inicfg.load(default, file): the sections go into default itself (a new table without one), a section that isn't a
// table there replaced. Default as it was if there's no such file or nothing in it, nil without one
int IniLoad(lua_State* L)
{
    bool bDefault = !lua_isnoneornil(L, 1);
    if (bDefault)
        luaL_checktype(L, 1, LUA_TTABLE);
    std::string name = IniName(L, 2);
    std::string path;
    Ini ini;
    if (!name.empty() && FindIni(name, path))
    {
        std::string error;
        if (!ReadIni(path, ini, error))
        {
            CMoonLoader::Log(MOON_LOG_EXCEPTION, CLuaScript::FromState(L), "error reading ini file: %s", error.c_str());
            ini.items.clear();
        }
    }
    if (ini.items.empty())
    {
        if (bDefault)
            lua_pushvalue(L, 1);
        else
            lua_pushnil(L);
        return 1;
    }

    if (bDefault)
        lua_pushvalue(L, 1);
    else
        lua_newtable(L);
    int result = lua_gettop(L);
    for (const auto& section : ini.items)
    {
        PushIniValue(L, section.first);
        lua_pushvalue(L, -1);
        lua_gettable(L, result);
        if (!lua_istable(L, -1) && !lua_isuserdata(L, -1))
        {
            lua_pop(L, 1);
            lua_newtable(L);
            lua_pushvalue(L, -2);
            lua_pushvalue(L, -2);
            lua_settable(L, result);
        }
        for (const auto& key : section.second.items)
        {
            PushIniValue(L, key.first);
            PushIniValue(L, key.second);
            lua_settable(L, -3);
        }
        lua_pop(L, 2);
    }
    return 1;
}

std::string ToString(lua_State* L, int index)
{
    if (index < 0)
        index = lua_gettop(L) + index + 1;
    lua_getglobal(L, "tostring");
    lua_pushvalue(L, index);
    lua_call(L, 1, 1);
    size_t size = 0;
    const char* s = lua_tolstring(L, -1, &size);
    std::string result = s ? std::string(s, size) : std::string();
    lua_pop(L, 1);
    return result;
}

std::string ParentPath(const std::string& path)
{
    size_t slash = path.find_last_of("\\/");
    return slash == std::string::npos ? std::string() : path.substr(0, slash);
}

// every folder of the path made
void MakeDirectories(const std::string& path)
{
    for (size_t i = 1; i <= path.size(); i++)
    {
        if (i < path.size() && path[i] != '\\' && path[i] != '/')
            continue;
        std::string part = path.substr(0, i);
        if (g_resamp->GetFiles()->GetPathType(part.c_str()) == RESAMP_PATH_NONE)
            g_resamp->GetFiles()->MakeDirectory(part.c_str());
    }
}

// inicfg.save(data, file): the file found as load finds it, else config\file with .ini added unless it has it. The
// table's tables are the sections, everything through tostring. False if there were no sections or it failed
int IniSave(lua_State* L)
{
    luaL_checktype(L, 1, LUA_TTABLE);
    std::string name = IniName(L, 2);
    if (name.empty())
    {
        lua_pushboolean(L, 0);
        return 1;
    }
    std::string path;
    if (!FindIni(name, path))
    {
        path = std::string(CMoonLoader::GetDirectory()) + PATH_SEPARATOR_STRING "config" PATH_SEPARATOR_STRING + name;
        size_t start = path.find_last_of("\\/") + 1;
        size_t dot = path.rfind('.');
        bool bIni = dot != std::string::npos && dot > start && path.compare(dot, std::string::npos, ".ini") == 0;
        if (!bIni)
            path += ".ini";
    }

    Ini ini;
    lua_pushnil(L);
    while (lua_next(L, 1))
    {
        if (lua_istable(L, -1))
        {
            Section& section = ini.Put(ToString(L, -2));
            int sectionIndex = lua_gettop(L);
            lua_pushnil(L);
            while (lua_next(L, sectionIndex))
            {
                std::string key = ToString(L, -2);
                section.Put(key) = ToString(L, -1);
                lua_pop(L, 1);
            }
        }
        lua_pop(L, 1);
    }
    if (ini.items.empty())
    {
        lua_pushboolean(L, 0);
        return 1;
    }

    std::string parent = ParentPath(path);
    if (!parent.empty())
        MakeDirectories(parent);
    std::string error;
    if (!WriteIni(path, ini, error))
    {
        CMoonLoader::Log(MOON_LOG_EXCEPTION, CLuaScript::FromState(L), "error saving ini file: %s", error.c_str());
        lua_pushboolean(L, 0);
        return 1;
    }
    lua_pushboolean(L, 1);
    return 1;
}
} // namespace

int luaopen_inicfg(lua_State* L)
{
    static const luaL_Reg functions[] = {
        {"load", IniLoad},
        {"save", IniSave},
        {nullptr, nullptr},
    };
    lua_newtable(L);
    luaL_register(L, nullptr, functions);
    return 1;
}
