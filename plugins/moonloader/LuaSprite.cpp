// loadTextureDictionary and loadSprite: a dictionary of the script's own and its sprites
#include "LuaNatives.h"
#include "LuaScript.h"
#include "MoonLoader.h"

#include <unordered_map>

#include <string>
#include <vector>

struct SScriptTextures
{
    int32 dictionary = -1;
    std::vector<int32> sprites;
};

static std::unordered_map<CLuaScript*, SScriptTextures> ms_textures;

static void FreeTextures(SScriptTextures& textures)
{
    for (int32 sprite : textures.sprites)
        g_resamp->GetRender()->ReleaseSprite(sprite);
    textures.sprites.clear();
    g_resamp->GetRender()->ReleaseDictionary(textures.dictionary);
    textures.dictionary = -1;
}

// moonloader's resource\txd, then the game's models\txd and models
static bool FindTxd(const char* name, std::string& path)
{
    std::string candidates[] = {
        std::string(CMoonLoader::GetDirectory()) + "/resource/txd/" + name + ".txd",
        std::string("models/txd/") + name + ".txd",
        std::string("models/") + name + ".txd",
    };
    for (const std::string& candidate : candidates)
    {
        if (g_resamp->GetFiles()->GetPathType(candidate.c_str()) == RESAMP_PATH_FILE)
        {
            path = candidate;
            return true;
        }
    }
    return false;
}

static int loadTextureDictionary(lua_State* L)
{
    const char* name = luaL_checkstring(L, 1);
    CLuaScript* pScript = CLuaScript::FromState(L);
    std::string path;
    if (!pScript || !FindTxd(name, path))
    {
        lua_pushboolean(L, false);
        return 1;
    }
    SScriptTextures& textures = ms_textures[pScript];
    // the sprites of the last one stay
    g_resamp->GetRender()->ReleaseDictionary(textures.dictionary);
    textures.dictionary = g_resamp->GetRender()->LoadDictionary(("moon" + std::to_string(pScript->m_id)).c_str(), path.c_str());
    lua_pushboolean(L, textures.dictionary != -1);
    return 1;
}

// the sprite's id for drawSprite, 0 if there's no dictionary or no free sprite
static int loadSprite(lua_State* L)
{
    const char* name = luaL_checkstring(L, 1);
    CLuaScript* pScript = CLuaScript::FromState(L);
    auto it = pScript ? ms_textures.find(pScript) : ms_textures.end();
    int32 sprite = it != ms_textures.end() ? g_resamp->GetRender()->LoadSprite(it->second.dictionary, name) : 0;
    if (sprite)
        it->second.sprites.push_back(sprite);
    lua_pushinteger(L, sprite);
    return 1;
}

static int freeTextures(lua_State* L)
{
    auto it = ms_textures.find(CLuaScript::FromState(L));
    if (it != ms_textures.end())
    {
        FreeTextures(it->second);
        ms_textures.erase(it);
    }
    return 0;
}

// a text's width through sampfuncs' (renderGetFontDrawTextLength)
static int32 TextWidth(lua_State* L, int fontIndex, const char* text, size_t length)
{
    lua_getglobal(L, "renderGetFontDrawTextLength");
    lua_pushvalue(L, fontIndex);
    lua_pushlstring(L, text, length);
    lua_call(L, 2, 1);
    int32 width = (int32)lua_tointeger(L, -1);
    lua_pop(L, 1);
    return width;
}

static int renderGetFontCharWidth(lua_State* L)
{
    char c;
    if (lua_type(L, 2) == LUA_TSTRING)
        c = luaL_checkstring(L, 2)[0];
    else
        c = (char)luaL_checkinteger(L, 2);
    lua_pushnumber(L, TextWidth(L, 1, &c, 1));
    return 1;
}

// the index of the char at the x, the text's length past its end
static int renderGetFontCharIndexAt(lua_State* L)
{
    size_t length = 0;
    const char* text = luaL_checklstring(L, 2, &length);
    float x = (float)luaL_checknumber(L, 3);
    size_t index = 0;
    while (index < length && TextWidth(L, 1, text, index + 1) <= x)
        index++;
    lua_pushinteger(L, (lua_Integer)index);
    return 1;
}

void RegisterSpriteNatives(lua_State* L)
{
    lua_register(L, "renderGetFontCharWidth", renderGetFontCharWidth);
    lua_register(L, "renderGetFontCharIndexAt", renderGetFontCharIndexAt);
    lua_register(L, "loadTextureDictionary", loadTextureDictionary);
    lua_register(L, "loadSprite", loadSprite);
    lua_register(L, "freeTextures", freeTextures);
}

void ReleaseSpriteNatives(CLuaScript* pScript)
{
    auto it = ms_textures.find(pScript);
    if (it != ms_textures.end())
    {
        FreeTextures(it->second);
        ms_textures.erase(it);
    }
}
