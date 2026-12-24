// the MoonImGui module the bundle's imgui.lua requires: dear imgui 1.52 the way the dll bound it (sol2 there). Lua's
// colour and key indices are 1-based (the arrays), the functions taking them subtract one
#include "moonimgui.h"

#include <lua.hpp>

#include <list>
#include <new>
#include <string>
#include <unordered_map>
#include <vector>

using namespace moonimgui;

namespace
{

// what the scripts' values hold
struct ImBool { bool v; };
struct ImInt { int v; };
struct ImFloat { float v; };
struct ImFloat2 { float v[2]; };
struct ImFloat3 { float v[3]; };
struct ImFloat4 { float v[4]; };
struct ImInt2 { int v[2]; };
struct ImInt3 { int v[3]; };
struct ImInt4 { int v[4]; };
struct ImBuffer { std::vector<char> buf; };
struct ImGlyphRanges { std::vector<ImWchar> data; };
typedef ImFontAtlas::GlyphRangesBuilder ImFontAtlasGlyphRangesBuilder;
typedef ImFontAtlas::CustomRect ImFontAtlasCustomRect;

struct Renderer
{
    ImGuiContext* pContext;
    ImFontAtlas* pAtlas;
    Backend* pBackend;
};

enum Kind
{
    K_FLOAT,
    K_INT,
    K_UINT,
    K_BOOL,
    K_USHORT,
    K_SHORT,
    K_VEC2,
    K_VEC4,
    K_FONT,
    K_ATLAS,
    K_TEX,
    K_CSTR,
    K_ARRAY,
    K_CUSTOM,
};

struct Field
{
    const char* name;
    Kind kind;
    size_t offset;
    Kind element;
    int count;
    int (*get)(lua_State* L, void* p);
    void (*set)(lua_State* L, void* p, int value);
    bool readonly;
};

struct TypeInfo
{
    const char* name;
    std::vector<Field> fields;
    std::vector<luaL_Reg> methods;
    void (*destroy)(void* p);
};

// a userdata: the object's pointer, the object right after when it's owned
struct Box
{
    void* p;
    bool owned;
};
static const size_t BOX_SIZE = (sizeof(Box) + 15) & ~(size_t)15;

template<class T> TypeInfo& Type();

#define MOONIMGUI_TYPE(T) \
    template<> TypeInfo& Type<T>() \
    { \
        static TypeInfo info{"moonimgui." #T, {}, {}, [](void* p) { ((T*)p)->~T(); }}; \
        return info; \
    }

MOONIMGUI_TYPE(ImVec2)
MOONIMGUI_TYPE(ImVec4)
MOONIMGUI_TYPE(ImBool)
MOONIMGUI_TYPE(ImInt)
MOONIMGUI_TYPE(ImFloat)
MOONIMGUI_TYPE(ImFloat2)
MOONIMGUI_TYPE(ImFloat3)
MOONIMGUI_TYPE(ImFloat4)
MOONIMGUI_TYPE(ImInt2)
MOONIMGUI_TYPE(ImInt3)
MOONIMGUI_TYPE(ImInt4)
MOONIMGUI_TYPE(ImBuffer)
MOONIMGUI_TYPE(ImGlyphRanges)
MOONIMGUI_TYPE(ImGuiIO)
MOONIMGUI_TYPE(ImGuiStyle)
MOONIMGUI_TYPE(ImDrawList)
MOONIMGUI_TYPE(ImDrawData)
MOONIMGUI_TYPE(ImDrawCmd)
MOONIMGUI_TYPE(ImFont)
MOONIMGUI_TYPE(ImFontGlyph)
MOONIMGUI_TYPE(ImFontConfig)
MOONIMGUI_TYPE(ImFontAtlas)
MOONIMGUI_TYPE(ImFontAtlasGlyphRangesBuilder)
MOONIMGUI_TYPE(ImFontAtlasCustomRect)
MOONIMGUI_TYPE(ImGuiStorage)
MOONIMGUI_TYPE(ImGuiTextFilter)
MOONIMGUI_TYPE(ImGuiListClipper)
MOONIMGUI_TYPE(ImGuiTextEditCallbackData)
MOONIMGUI_TYPE(ImGuiSizeConstraintCallbackData)
MOONIMGUI_TYPE(Renderer)

static const char* const ARRAY_META = "moonimgui.array";

static void* ToBox(lua_State* L, int index, const TypeInfo& type)
{
    if (lua_type(L, index) != LUA_TUSERDATA || !lua_getmetatable(L, index))
        return nullptr;
    luaL_getmetatable(L, type.name);
    bool same = lua_rawequal(L, -1, -2) != 0;
    lua_pop(L, 2);
    return same ? ((Box*)lua_touserdata(L, index))->p : nullptr;
}

template<class T> T* To(lua_State* L, int index)
{
    return (T*)ToBox(L, index, Type<T>());
}

template<class T> bool Is(lua_State* L, int index)
{
    return To<T>(L, index) != nullptr;
}

template<class T> T* Get(lua_State* L, int index)
{
    T* p = To<T>(L, index);
    if (!p)
    {
        const char* name = Type<T>().name + sizeof("moonimgui.") - 1;
        luaL_argerror(L, index, lua_pushfstring(L, "%s expected, got %s", name, luaL_typename(L, index)));
    }
    return p;
}

template<class T> T* Opt(lua_State* L, int index)
{
    return lua_isnoneornil(L, index) ? nullptr : Get<T>(L, index);
}

// the parent keeps a field's object alive
static void SetParent(lua_State* L, int parent)
{
    if (!parent)
        return;
    lua_createtable(L, 1, 0);
    lua_pushvalue(L, parent);
    lua_rawseti(L, -2, 1);
    lua_setfenv(L, -2);
}

template<class T> void PushRef(lua_State* L, T* p, int parent = 0)
{
    if (!p)
    {
        lua_pushnil(L);
        return;
    }
    parent = parent ? (parent > 0 ? parent : lua_gettop(L) + parent + 1) : 0;
    Box* box = (Box*)lua_newuserdata(L, sizeof(Box));
    box->p = (void*)p;
    box->owned = false;
    luaL_getmetatable(L, Type<T>().name);
    lua_setmetatable(L, -2);
    SetParent(L, parent);
}

template<class T> T* PushNew(lua_State* L)
{
    Box* box = (Box*)lua_newuserdata(L, BOX_SIZE + sizeof(T));
    box->p = nullptr;
    box->owned = false;
    luaL_getmetatable(L, Type<T>().name);
    lua_setmetatable(L, -2);
    return (T*)((char*)box + BOX_SIZE);
}

// after the object is constructed in PushNew's memory
static void Own(lua_State* L, void* p)
{
    Box* box = (Box*)lua_touserdata(L, -1);
    box->p = p;
    box->owned = true;
}

template<class T> void Push(lua_State* L, const T& value)
{
    T* p = PushNew<T>(L);
    new (p) T(value);
    Own(L, p);
}

static int BoxGc(lua_State* L)
{
    Box* box = (Box*)lua_touserdata(L, 1);
    if (box->owned && box->p)
    {
        lua_getmetatable(L, 1);
        lua_getfield(L, -1, "__type");
        const TypeInfo* type = (const TypeInfo*)lua_touserdata(L, -1);
        if (type && type->destroy)
            type->destroy(box->p);
        box->p = nullptr;
    }
    return 0;
}

// arguments
static float Num(lua_State* L, int index)
{
    return (float)luaL_checknumber(L, index);
}

static float OptNum(lua_State* L, int index, float def)
{
    return (float)luaL_optnumber(L, index, def);
}

static int Int(lua_State* L, int index)
{
    return (int)luaL_checkinteger(L, index);
}

static int OptInt(lua_State* L, int index, int def)
{
    return (int)luaL_optinteger(L, index, def);
}

static bool OptBool(lua_State* L, int index, bool def)
{
    return lua_isnoneornil(L, index) ? def : lua_toboolean(L, index) != 0;
}

static const char* Str(lua_State* L, int index)
{
    return luaL_checkstring(L, index);
}

static const char* OptStr(lua_State* L, int index, const char* def)
{
    return luaL_optstring(L, index, def);
}

// colours above 0x7fffffff and negative ones alike
static ImU32 U32(lua_State* L, int index)
{
    return (ImU32)(int64_t)luaL_checknumber(L, index);
}

static ImU32 OptU32(lua_State* L, int index, ImU32 def)
{
    return lua_isnoneornil(L, index) ? def : U32(L, index);
}

static ImVec2 V2(lua_State* L, int index)
{
    return *Get<ImVec2>(L, index);
}

static ImVec2 OptV2(lua_State* L, int index, const ImVec2& def)
{
    return lua_isnoneornil(L, index) ? def : V2(L, index);
}

static ImVec4 V4(lua_State* L, int index)
{
    return *Get<ImVec4>(L, index);
}

static ImVec4 OptV4(lua_State* L, int index, const ImVec4& def)
{
    return lua_isnoneornil(L, index) ? def : V4(L, index);
}

static ImTextureID Tex(lua_State* L, int index)
{
    switch (lua_type(L, index))
    {
        case LUA_TLIGHTUSERDATA:
            return lua_touserdata(L, index);
        case LUA_TNUMBER:
            return (ImTextureID)(intptr_t)(int64_t)lua_tonumber(L, index);
        case LUA_TNIL:
        case LUA_TNONE:
            return nullptr;
    }
    luaL_argerror(L, index, "texture expected");
    return nullptr;
}

static void PushTex(lua_State* L, ImTextureID texture)
{
    if (texture)
        lua_pushlightuserdata(L, texture);
    else
        lua_pushnil(L);
}

// a pointer for a by-pointer bool: an ImBool's, a plain boolean's copy, or none
static bool* BoolPtr(lua_State* L, int index, bool& temp)
{
    if (lua_isnoneornil(L, index))
        return nullptr;
    if (lua_isboolean(L, index))
    {
        temp = lua_toboolean(L, index) != 0;
        return &temp;
    }
    return &Get<ImBool>(L, index)->v;
}

static float* Floats(lua_State* L, int index, int count)
{
    if (count <= 1)
        if (ImFloat* p = To<ImFloat>(L, index))
            return &p->v;
    if (count <= 2)
        if (ImFloat2* p = To<ImFloat2>(L, index))
            return p->v;
    if (count <= 3)
        if (ImFloat3* p = To<ImFloat3>(L, index))
            return p->v;
    if (ImFloat4* p = To<ImFloat4>(L, index))
        return p->v;
    static const char* const names[] = {"ImFloat expected", "ImFloat2 expected", "ImFloat3 expected", "ImFloat4 expected"};
    luaL_argerror(L, index, names[count > 4 ? 3 : count - 1]);
    return nullptr;
}

static int* Ints(lua_State* L, int index, int count)
{
    if (count <= 1)
        if (ImInt* p = To<ImInt>(L, index))
            return &p->v;
    if (count <= 2)
        if (ImInt2* p = To<ImInt2>(L, index))
            return p->v;
    if (count <= 3)
        if (ImInt3* p = To<ImInt3>(L, index))
            return p->v;
    if (ImInt4* p = To<ImInt4>(L, index))
        return p->v;
    static const char* const names[] = {"ImInt expected", "ImInt2 expected", "ImInt3 expected", "ImInt4 expected"};
    luaL_argerror(L, index, names[count > 4 ? 3 : count - 1]);
    return nullptr;
}

// the glyph ranges a font was added with are read again on every rebuild: copies live as long as the atlas
static std::unordered_map<ImFontAtlas*, std::list<std::vector<ImWchar>>> s_ranges;

static const ImWchar* KeepRanges(ImFontAtlas* pAtlas, const ImGlyphRanges* pRanges)
{
    if (!pRanges || pRanges->data.empty())
        return nullptr;
    std::list<std::vector<ImWchar>>& kept = s_ranges[pAtlas];
    kept.push_back(pRanges->data);
    if (kept.back().back() != 0)
        kept.back().push_back(0);
    return kept.back().data();
}

static void PushRanges(lua_State* L, const ImWchar* pRanges)
{
    ImGlyphRanges* p = PushNew<ImGlyphRanges>(L);
    new (p) ImGlyphRanges();
    Own(L, p);
    for (; pRanges && pRanges[0]; pRanges += 2)
    {
        p->data.push_back(pRanges[0]);
        p->data.push_back(pRanges[1]);
    }
    p->data.push_back(0);
}

static void PushBool(lua_State* L, bool value)
{
    lua_pushboolean(L, value);
}

// text through string.format when there's more than the text
static const char* Text(lua_State* L, int index)
{
    if (lua_gettop(L) <= index)
        return Str(L, index);
    lua_getglobal(L, "string");
    lua_getfield(L, -1, "format");
    lua_remove(L, -2);
    lua_insert(L, index);
    lua_call(L, lua_gettop(L) - index, 1);
    return Str(L, index);
}

// fields and the arrays they hold
static void PushElement(lua_State* L, Kind kind, void* p, int parent)
{
    switch (kind)
    {
        case K_FLOAT: lua_pushnumber(L, *(float*)p); break;
        case K_INT: lua_pushinteger(L, *(int*)p); break;
        case K_UINT: lua_pushnumber(L, *(unsigned int*)p); break;
        case K_BOOL: lua_pushboolean(L, *(bool*)p); break;
        case K_USHORT: lua_pushinteger(L, *(unsigned short*)p); break;
        case K_SHORT: lua_pushinteger(L, *(short*)p); break;
        case K_VEC2: PushRef(L, (ImVec2*)p, parent); break;
        case K_VEC4: PushRef(L, (ImVec4*)p, parent); break;
        case K_FONT: PushRef(L, *(ImFont**)p); break;
        case K_ATLAS: PushRef(L, *(ImFontAtlas**)p); break;
        case K_TEX: PushTex(L, *(ImTextureID*)p); break;
        case K_CSTR:
            if (*(const char**)p)
                lua_pushstring(L, *(const char**)p);
            else
                lua_pushnil(L);
            break;
        default: lua_pushnil(L); break;
    }
}

static void SetElement(lua_State* L, Kind kind, void* p, int value)
{
    switch (kind)
    {
        case K_FLOAT: *(float*)p = Num(L, value); break;
        case K_INT: *(int*)p = Int(L, value); break;
        case K_UINT: *(unsigned int*)p = U32(L, value); break;
        case K_BOOL: *(bool*)p = lua_toboolean(L, value) != 0; break;
        case K_USHORT: *(unsigned short*)p = (unsigned short)Int(L, value); break;
        case K_SHORT: *(short*)p = (short)Int(L, value); break;
        case K_VEC2: *(ImVec2*)p = V2(L, value); break;
        case K_VEC4: *(ImVec4*)p = V4(L, value); break;
        case K_FONT: *(ImFont**)p = Opt<ImFont>(L, value); break;
        case K_ATLAS: *(ImFontAtlas**)p = Opt<ImFontAtlas>(L, value); break;
        case K_TEX: *(ImTextureID*)p = Tex(L, value); break;
        default: luaL_error(L, "the field is read-only"); break;
    }
}

static size_t ElementSize(Kind kind)
{
    switch (kind)
    {
        case K_FLOAT: return sizeof(float);
        case K_INT: return sizeof(int);
        case K_UINT: return sizeof(unsigned int);
        case K_BOOL: return sizeof(bool);
        case K_USHORT: return sizeof(unsigned short);
        case K_SHORT: return sizeof(short);
        case K_VEC2: return sizeof(ImVec2);
        case K_VEC4: return sizeof(ImVec4);
        case K_FONT: return sizeof(ImFont*);
        default: return sizeof(void*);
    }
}

struct ArrayRef
{
    char* p;
    int count;
    Kind kind;
};

static void PushArray(lua_State* L, void* p, int count, Kind kind, int parent)
{
    ArrayRef* ref = (ArrayRef*)lua_newuserdata(L, sizeof(ArrayRef));
    ref->p = (char*)p;
    ref->count = count;
    ref->kind = kind;
    luaL_getmetatable(L, ARRAY_META);
    lua_setmetatable(L, -2);
    SetParent(L, parent);
}

static void* ArrayElement(lua_State* L)
{
    ArrayRef* ref = (ArrayRef*)luaL_checkudata(L, 1, ARRAY_META);
    int i = Int(L, 2);
    if (i < 1 || i > ref->count)
        luaL_error(L, "index %d out of range (1-%d)", i, ref->count);
    return ref->p + (i - 1) * ElementSize(ref->kind);
}

static int ArrayIndex(lua_State* L)
{
    ArrayRef* ref = (ArrayRef*)luaL_checkudata(L, 1, ARRAY_META);
    if (lua_type(L, 2) != LUA_TNUMBER)
        return 0;
    int i = (int)lua_tointeger(L, 2);
    if (i < 1 || i > ref->count)
        return 0;
    PushElement(L, ref->kind, ref->p + (i - 1) * ElementSize(ref->kind), 1);
    return 1;
}

static int ArrayNewIndex(lua_State* L)
{
    ArrayRef* ref = (ArrayRef*)luaL_checkudata(L, 1, ARRAY_META);
    SetElement(L, ref->kind, ArrayElement(L), 3);
    (void)ref;
    return 0;
}

static int ArrayLen(lua_State* L)
{
    lua_pushinteger(L, ((ArrayRef*)luaL_checkudata(L, 1, ARRAY_META))->count);
    return 1;
}

static const Field* FindField(const TypeInfo& type, const char* name)
{
    for (const Field& field : type.fields)
        if (!strcmp(field.name, name))
            return &field;
    return nullptr;
}

// upvalues: the type, its methods
static int BoxIndex(lua_State* L)
{
    lua_pushvalue(L, 2);
    lua_rawget(L, lua_upvalueindex(2));
    if (!lua_isnil(L, -1))
        return 1;
    lua_pop(L, 1);
    const TypeInfo* type = (const TypeInfo*)lua_touserdata(L, lua_upvalueindex(1));
    const char* name = lua_tostring(L, 2);
    const Field* field = name ? FindField(*type, name) : nullptr;
    if (!field)
        return 0;
    char* p = (char*)((Box*)lua_touserdata(L, 1))->p + field->offset;
    if (field->kind == K_CUSTOM)
        return field->get(L, p);
    if (field->kind == K_ARRAY)
        PushArray(L, p, field->count, field->element, 1);
    else
        PushElement(L, field->kind, p, 1);
    return 1;
}

static int BoxNewIndex(lua_State* L)
{
    const TypeInfo* type = (const TypeInfo*)lua_touserdata(L, lua_upvalueindex(1));
    const char* name = luaL_checkstring(L, 2);
    const Field* field = FindField(*type, name);
    if (!field)
        return luaL_error(L, "%s has no field '%s'", type->name + sizeof("moonimgui.") - 1, name);
    char* p = (char*)((Box*)lua_touserdata(L, 1))->p + field->offset;
    if (field->readonly)
        return luaL_error(L, "the field '%s' is read-only", name);
    if (field->kind == K_CUSTOM)
    {
        if (!field->set)
            return luaL_error(L, "the field '%s' is read-only", name);
        field->set(L, p, 3);
        return 0;
    }
    if (field->kind == K_ARRAY)
    {
        luaL_checktype(L, 3, LUA_TTABLE);
        size_t size = ElementSize(field->element);
        for (int i = 0; i < field->count; i++)
        {
            lua_rawgeti(L, 3, i + 1);
            if (!lua_isnil(L, -1))
                SetElement(L, field->element, p + i * size, lua_gettop(L));
            lua_pop(L, 1);
        }
        return 0;
    }
    SetElement(L, field->kind, p, 3);
    return 0;
}

static int BoxToString(lua_State* L)
{
    lua_getmetatable(L, 1);
    lua_getfield(L, -1, "__type");
    const TypeInfo* type = (const TypeInfo*)lua_touserdata(L, -1);
    lua_pushfstring(L, "%s: %p", type->name + sizeof("moonimgui.") - 1, ((Box*)lua_touserdata(L, 1))->p);
    return 1;
}

template<class T> TypeInfo& Fields(std::initializer_list<Field> fields)
{
    TypeInfo& type = Type<T>();
    type.fields.insert(type.fields.end(), fields);
    return type;
}

template<class T> void Methods(std::initializer_list<luaL_Reg> methods)
{
    TypeInfo& type = Type<T>();
    type.methods.insert(type.methods.end(), methods);
}

#define FIELD(T, name, kind) Field{#name, kind, offsetof(T, name)}
#define FIELD_RO(T, name, kind) Field{#name, kind, offsetof(T, name), K_FLOAT, 0, nullptr, nullptr, true}
#define ARRAY(T, name, element) Field{#name, K_ARRAY, offsetof(T, name), element, (int)(sizeof(((T*)0)->name) / ElementSize(element))}
#define CUSTOM(T, name, get, set) Field{#name, K_CUSTOM, offsetof(T, name), K_FLOAT, 0, get, set}

template<class T> void Register(lua_State* L)
{
    TypeInfo& type = Type<T>();
    luaL_newmetatable(L, type.name);
    lua_pushlightuserdata(L, &type);
    lua_setfield(L, -2, "__type");
    lua_pushlightuserdata(L, &type);
    lua_createtable(L, 0, (int)type.methods.size());
    for (const luaL_Reg& method : type.methods)
    {
        lua_pushcfunction(L, method.func);
        lua_setfield(L, -2, method.name);
    }
    lua_pushcclosure(L, BoxIndex, 2);
    lua_setfield(L, -2, "__index");
    lua_pushlightuserdata(L, &type);
    lua_pushcclosure(L, BoxNewIndex, 1);
    lua_setfield(L, -2, "__newindex");
    lua_pushcfunction(L, BoxGc);
    lua_setfield(L, -2, "__gc");
    lua_pushcfunction(L, BoxToString);
    lua_setfield(L, -2, "__tostring");
    lua_pop(L, 1);
}

// value types' constructors
static int NewImVec2(lua_State* L)
{
    if (ImVec2* p = To<ImVec2>(L, 1))
        Push(L, *p);
    else
        Push(L, ImVec2(OptNum(L, 1, 0.0f), OptNum(L, 2, 0.0f)));
    return 1;
}

static int NewImVec4(lua_State* L)
{
    if (ImVec4* p = To<ImVec4>(L, 1))
        Push(L, *p);
    else
        Push(L, ImVec4(OptNum(L, 1, 0.0f), OptNum(L, 2, 0.0f), OptNum(L, 3, 0.0f), OptNum(L, 4, 0.0f)));
    return 1;
}

static int NewImBool(lua_State* L)
{
    Push(L, ImBool{lua_toboolean(L, 1) != 0});
    return 1;
}

static int NewImInt(lua_State* L)
{
    Push(L, ImInt{OptInt(L, 1, 0)});
    return 1;
}

static int NewImFloat(lua_State* L)
{
    Push(L, ImFloat{OptNum(L, 1, 0.0f)});
    return 1;
}

template<class T, int N> int NewFloats(lua_State* L)
{
    T value;
    for (int i = 0; i < N; i++)
        value.v[i] = OptNum(L, i + 1, 0.0f);
    Push(L, value);
    return 1;
}

template<class T, int N> int NewInts(lua_State* L)
{
    T value;
    for (int i = 0; i < N; i++)
        value.v[i] = OptInt(L, i + 1, 0);
    Push(L, value);
    return 1;
}

// ImBuffer(size), ImBuffer(text, size), ImBuffer(text)
static int NewImBuffer(lua_State* L)
{
    size_t length = 0;
    const char* text = nullptr;
    size_t size = 256;
    if (lua_type(L, 1) == LUA_TSTRING)
    {
        text = lua_tolstring(L, 1, &length);
        size = lua_isnoneornil(L, 2) ? length + 1 : (size_t)luaL_checkinteger(L, 2);
    }
    else
        size = (size_t)luaL_optinteger(L, 1, 256);
    if (size < 1)
        size = 1;
    ImBuffer* p = PushNew<ImBuffer>(L);
    new (p) ImBuffer();
    Own(L, p);
    p->buf.assign(size, 0);
    if (text)
        memcpy(p->buf.data(), text, length < size ? length : size - 1);
    return 1;
}

static int BufferGet(lua_State* L, void* p)
{
    ImBuffer* buffer = (ImBuffer*)p;
    lua_pushlstring(L, buffer->buf.data(), strnlen(buffer->buf.data(), buffer->buf.size()));
    return 1;
}

static void BufferSet(lua_State* L, void* p, int value)
{
    ImBuffer* buffer = (ImBuffer*)p;
    size_t length;
    const char* text = luaL_checklstring(L, value, &length);
    if (length >= buffer->buf.size())
        length = buffer->buf.size() - 1;
    memcpy(buffer->buf.data(), text, length);
    buffer->buf[length] = 0;
}

static int BufferSize(lua_State* L, void* p)
{
    lua_pushinteger(L, (lua_Integer)((ImBuffer*)p)->buf.size());
    return 1;
}

static int NewImGlyphRanges(lua_State* L)
{
    luaL_checktype(L, 1, LUA_TTABLE);
    ImGlyphRanges* p = PushNew<ImGlyphRanges>(L);
    new (p) ImGlyphRanges();
    Own(L, p);
    int count = (int)lua_objlen(L, 1);
    for (int i = 1; i <= count; i++)
    {
        lua_rawgeti(L, 1, i);
        p->data.push_back((ImWchar)lua_tointeger(L, -1));
        lua_pop(L, 1);
    }
    if (p->data.empty() || p->data.back() != 0)
        p->data.push_back(0);
    return 1;
}

static int NewImFontConfig(lua_State* L)
{
    ImFontConfig* p = PushNew<ImFontConfig>(L);
    new (p) ImFontConfig();
    Own(L, p);
    return 1;
}

static int NewImFontAtlas(lua_State* L)
{
    ImFontAtlas* p = PushNew<ImFontAtlas>(L);
    new (p) ImFontAtlas();
    Own(L, p);
    return 1;
}

static int NewGlyphRangesBuilder(lua_State* L)
{
    ImFontAtlasGlyphRangesBuilder* p = PushNew<ImFontAtlasGlyphRangesBuilder>(L);
    new (p) ImFontAtlasGlyphRangesBuilder();
    Own(L, p);
    return 1;
}

static int NewImGuiStorage(lua_State* L)
{
    ImGuiStorage* p = PushNew<ImGuiStorage>(L);
    new (p) ImGuiStorage();
    Own(L, p);
    return 1;
}

static int NewImGuiTextFilter(lua_State* L)
{
    ImGuiTextFilter* p = PushNew<ImGuiTextFilter>(L);
    new (p) ImGuiTextFilter(OptStr(L, 1, ""));
    Own(L, p);
    return 1;
}

static int NewImGuiListClipper(lua_State* L)
{
    ImGuiListClipper* p = PushNew<ImGuiListClipper>(L);
    new (p) ImGuiListClipper(OptInt(L, 1, -1), OptNum(L, 2, -1.0f));
    Own(L, p);
    return 1;
}

static int NewImGuiStyle(lua_State* L)
{
    ImGuiStyle* p = PushNew<ImGuiStyle>(L);
    new (p) ImGuiStyle();
    Own(L, p);
    return 1;
}

// ImGuiIO
static std::list<std::string> s_strings;

static void SetCString(lua_State* L, void* p, int value)
{
    if (lua_isnil(L, value))
    {
        *(const char**)p = nullptr;
        return;
    }
    s_strings.push_back(Str(L, value));
    *(const char**)p = s_strings.back().c_str();
}

static int CStringGet(lua_State* L, void* p)
{
    PushElement(L, K_CSTR, p, 0);
    return 1;
}

static int IO_AddInputCharacter(lua_State* L)
{
    Get<ImGuiIO>(L, 1)->AddInputCharacter((ImWchar)Int(L, 2));
    return 0;
}

static int IO_AddInputCharactersUTF8(lua_State* L)
{
    Get<ImGuiIO>(L, 1)->AddInputCharactersUTF8(Str(L, 2));
    return 0;
}

static int IO_ClearInputCharacters(lua_State* L)
{
    Get<ImGuiIO>(L, 1)->ClearInputCharacters();
    return 0;
}

// ImGuiStyle
static int Style_ScaleAllSizes(lua_State* L)
{
    Get<ImGuiStyle>(L, 1)->ScaleAllSizes(Num(L, 2));
    return 0;
}

// ImDrawList
#define DL ImDrawList* dl = Get<ImDrawList>(L, 1)

static int DL_PushClipRect(lua_State* L)
{
    DL;
    dl->PushClipRect(V2(L, 2), V2(L, 3), OptBool(L, 4, false));
    return 0;
}

static int DL_PushClipRectFullScreen(lua_State* L)
{
    DL;
    dl->PushClipRectFullScreen();
    return 0;
}

static int DL_PopClipRect(lua_State* L)
{
    DL;
    dl->PopClipRect();
    return 0;
}

static int DL_PushTextureID(lua_State* L)
{
    DL;
    dl->PushTextureID(Tex(L, 2));
    return 0;
}

static int DL_PopTextureID(lua_State* L)
{
    DL;
    dl->PopTextureID();
    return 0;
}

static int DL_GetClipRectMin(lua_State* L)
{
    DL;
    Push(L, dl->GetClipRectMin());
    return 1;
}

static int DL_GetClipRectMax(lua_State* L)
{
    DL;
    Push(L, dl->GetClipRectMax());
    return 1;
}

static int DL_AddLine(lua_State* L)
{
    DL;
    dl->AddLine(V2(L, 2), V2(L, 3), U32(L, 4), OptNum(L, 5, 1.0f));
    return 0;
}

static int DL_AddRect(lua_State* L)
{
    DL;
    dl->AddRect(V2(L, 2), V2(L, 3), U32(L, 4), OptNum(L, 5, 0.0f), OptInt(L, 6, ~0), OptNum(L, 7, 1.0f));
    return 0;
}

static int DL_AddRectFilled(lua_State* L)
{
    DL;
    dl->AddRectFilled(V2(L, 2), V2(L, 3), U32(L, 4), OptNum(L, 5, 0.0f), OptInt(L, 6, ~0));
    return 0;
}

static int DL_AddRectFilledMultiColor(lua_State* L)
{
    DL;
    dl->AddRectFilledMultiColor(V2(L, 2), V2(L, 3), U32(L, 4), U32(L, 5), U32(L, 6), U32(L, 7));
    return 0;
}

static int DL_AddQuad(lua_State* L)
{
    DL;
    dl->AddQuad(V2(L, 2), V2(L, 3), V2(L, 4), V2(L, 5), U32(L, 6), OptNum(L, 7, 1.0f));
    return 0;
}

static int DL_AddQuadFilled(lua_State* L)
{
    DL;
    dl->AddQuadFilled(V2(L, 2), V2(L, 3), V2(L, 4), V2(L, 5), U32(L, 6));
    return 0;
}

static int DL_AddTriangle(lua_State* L)
{
    DL;
    dl->AddTriangle(V2(L, 2), V2(L, 3), V2(L, 4), U32(L, 5), OptNum(L, 6, 1.0f));
    return 0;
}

static int DL_AddTriangleFilled(lua_State* L)
{
    DL;
    dl->AddTriangleFilled(V2(L, 2), V2(L, 3), V2(L, 4), U32(L, 5));
    return 0;
}

static int DL_AddCircle(lua_State* L)
{
    DL;
    dl->AddCircle(V2(L, 2), Num(L, 3), U32(L, 4), OptInt(L, 5, 12), OptNum(L, 6, 1.0f));
    return 0;
}

static int DL_AddCircleFilled(lua_State* L)
{
    DL;
    dl->AddCircleFilled(V2(L, 2), Num(L, 3), U32(L, 4), OptInt(L, 5, 12));
    return 0;
}

static int DL_AddText(lua_State* L)
{
    DL;
    if (ImFont* font = To<ImFont>(L, 2))
    {
        ImVec4 clip;
        ImVec4* pClip = nullptr;
        if (!lua_isnoneornil(L, 8))
        {
            clip = V4(L, 8);
            pClip = &clip;
        }
        dl->AddText(font, Num(L, 3), V2(L, 4), U32(L, 5), Str(L, 6), nullptr, OptNum(L, 7, 0.0f), pClip);
        return 0;
    }
    dl->AddText(V2(L, 2), U32(L, 3), Str(L, 4));
    return 0;
}

static int DL_AddTextEx(lua_State* L)
{
    DL;
    ImVec4 clip;
    ImVec4* pClip = nullptr;
    if (!lua_isnoneornil(L, 8))
    {
        clip = V4(L, 8);
        pClip = &clip;
    }
    dl->AddText(Opt<ImFont>(L, 2), Num(L, 3), V2(L, 4), U32(L, 5), Str(L, 6), nullptr, OptNum(L, 7, 0.0f), pClip);
    return 0;
}

static int DL_AddImage(lua_State* L)
{
    DL;
    dl->AddImage(Tex(L, 2), V2(L, 3), V2(L, 4), OptV2(L, 5, ImVec2(0, 0)), OptV2(L, 6, ImVec2(1, 1)),
        OptU32(L, 7, 0xFFFFFFFF));
    return 0;
}

static int DL_AddImageQuad(lua_State* L)
{
    DL;
    dl->AddImageQuad(Tex(L, 2), V2(L, 3), V2(L, 4), V2(L, 5), V2(L, 6), OptV2(L, 7, ImVec2(0, 0)),
        OptV2(L, 8, ImVec2(1, 0)), OptV2(L, 9, ImVec2(1, 1)), OptV2(L, 10, ImVec2(0, 1)), OptU32(L, 11, 0xFFFFFFFF));
    return 0;
}

static void Points(lua_State* L, int index, std::vector<ImVec2>& points)
{
    luaL_checktype(L, index, LUA_TTABLE);
    int count = (int)lua_objlen(L, index);
    points.resize(count);
    for (int i = 0; i < count; i++)
    {
        lua_rawgeti(L, index, i + 1);
        points[i] = V2(L, lua_gettop(L));
        lua_pop(L, 1);
    }
}

// (points, col, closed, thickness, anti_aliased) or with the count after the points
static int DL_AddPolyline(lua_State* L)
{
    DL;
    std::vector<ImVec2> points;
    Points(L, 2, points);
    int count = (int)points.size(), arg = 3;
    if (lua_type(L, 4) == LUA_TNUMBER && lua_type(L, 5) != LUA_TNUMBER)
    {
        count = Int(L, 3);
        arg = 4;
        if (count > (int)points.size())
            count = (int)points.size();
    }
    dl->AddPolyline(points.data(), count, U32(L, arg), lua_toboolean(L, arg + 1) != 0, OptNum(L, arg + 2, 1.0f),
        OptBool(L, arg + 3, true));
    return 0;
}

static int DL_AddConvexPolyFilled(lua_State* L)
{
    DL;
    std::vector<ImVec2> points;
    Points(L, 2, points);
    int count = (int)points.size(), arg = 3;
    if (lua_type(L, 4) == LUA_TNUMBER)
    {
        count = Int(L, 3);
        arg = 4;
        if (count > (int)points.size())
            count = (int)points.size();
    }
    dl->AddConvexPolyFilled(points.data(), count, U32(L, arg), OptBool(L, arg + 1, true));
    return 0;
}

static int DL_AddBezierCurve(lua_State* L)
{
    DL;
    dl->AddBezierCurve(V2(L, 2), V2(L, 3), V2(L, 4), V2(L, 5), U32(L, 6), OptNum(L, 7, 1.0f), OptInt(L, 8, 0));
    return 0;
}

static int DL_PathClear(lua_State* L)
{
    DL;
    dl->PathClear();
    return 0;
}

static int DL_PathLineTo(lua_State* L)
{
    DL;
    dl->PathLineTo(V2(L, 2));
    return 0;
}

static int DL_PathLineToMergeDuplicate(lua_State* L)
{
    DL;
    dl->PathLineToMergeDuplicate(V2(L, 2));
    return 0;
}

static int DL_PathFillConvex(lua_State* L)
{
    DL;
    dl->PathFillConvex(U32(L, 2));
    return 0;
}

static int DL_PathStroke(lua_State* L)
{
    DL;
    dl->PathStroke(U32(L, 2), lua_toboolean(L, 3) != 0, OptNum(L, 4, 1.0f));
    return 0;
}

static int DL_PathArcTo(lua_State* L)
{
    DL;
    dl->PathArcTo(V2(L, 2), Num(L, 3), Num(L, 4), Num(L, 5), OptInt(L, 6, 10));
    return 0;
}

static int DL_PathArcToFast(lua_State* L)
{
    DL;
    dl->PathArcToFast(V2(L, 2), Num(L, 3), Int(L, 4), Int(L, 5));
    return 0;
}

static int DL_PathBezierCurveTo(lua_State* L)
{
    DL;
    dl->PathBezierCurveTo(V2(L, 2), V2(L, 3), V2(L, 4), OptInt(L, 5, 0));
    return 0;
}

static int DL_PathRect(lua_State* L)
{
    DL;
    dl->PathRect(V2(L, 2), V2(L, 3), OptNum(L, 4, 0.0f), OptInt(L, 5, ~0));
    return 0;
}

static int DL_ChannelsSplit(lua_State* L)
{
    DL;
    dl->ChannelsSplit(Int(L, 2));
    return 0;
}

static int DL_ChannelsMerge(lua_State* L)
{
    DL;
    dl->ChannelsMerge();
    return 0;
}

static int DL_ChannelsSetCurrent(lua_State* L)
{
    DL;
    dl->ChannelsSetCurrent(Int(L, 2));
    return 0;
}

static int DL_AddDrawCmd(lua_State* L)
{
    DL;
    dl->AddDrawCmd();
    return 0;
}

static int DL_Clear(lua_State* L)
{
    DL;
    dl->Clear();
    return 0;
}

static int DL_ClearFreeMemory(lua_State* L)
{
    DL;
    dl->ClearFreeMemory();
    return 0;
}

static int DL_PrimReserve(lua_State* L)
{
    DL;
    dl->PrimReserve(Int(L, 2), Int(L, 3));
    return 0;
}

static int DL_PrimRect(lua_State* L)
{
    DL;
    dl->PrimRect(V2(L, 2), V2(L, 3), U32(L, 4));
    return 0;
}

static int DL_PrimRectUV(lua_State* L)
{
    DL;
    dl->PrimRectUV(V2(L, 2), V2(L, 3), V2(L, 4), V2(L, 5), U32(L, 6));
    return 0;
}

static int DL_PrimQuadUV(lua_State* L)
{
    DL;
    dl->PrimQuadUV(V2(L, 2), V2(L, 3), V2(L, 4), V2(L, 5), V2(L, 6), V2(L, 7), V2(L, 8), V2(L, 9), U32(L, 10));
    return 0;
}

static int DL_PrimWriteVtx(lua_State* L)
{
    DL;
    dl->PrimWriteVtx(V2(L, 2), V2(L, 3), U32(L, 4));
    return 0;
}

static int DL_PrimWriteIdx(lua_State* L)
{
    DL;
    dl->PrimWriteIdx((ImDrawIdx)Int(L, 2));
    return 0;
}

static int DL_PrimVtx(lua_State* L)
{
    DL;
    dl->PrimVtx(V2(L, 2), V2(L, 3), U32(L, 4));
    return 0;
}

static int DL_UpdateClipRect(lua_State* L)
{
    DL;
    dl->UpdateClipRect();
    return 0;
}

static int DL_UpdateTextureID(lua_State* L)
{
    DL;
    dl->UpdateTextureID();
    return 0;
}

// ImDrawData
static int DD_DeIndexAllBuffers(lua_State* L)
{
    Get<ImDrawData>(L, 1)->DeIndexAllBuffers();
    return 0;
}

static int DD_ScaleClipRects(lua_State* L)
{
    Get<ImDrawData>(L, 1)->ScaleClipRects(V2(L, 2));
    return 0;
}

// ImFontAtlas
#define FA ImFontAtlas* fa = Get<ImFontAtlas>(L, 1)

static ImFontConfig* FontConfig(lua_State* L, int index, ImFontConfig& temp, ImFontAtlas* pAtlas)
{
    ImFontConfig* p = Opt<ImFontConfig>(L, index);
    if (!p)
        return nullptr;
    temp = *p;
    // merging into no font reads past the atlas' fonts
    if (temp.MergeMode && pAtlas->Fonts.empty())
        temp.MergeMode = false;
    // its ranges are the script's, kept with the atlas
    if (temp.GlyphRanges)
    {
        ImGlyphRanges ranges;
        for (const ImWchar* r = temp.GlyphRanges; r[0]; r += 2)
        {
            ranges.data.push_back(r[0]);
            ranges.data.push_back(r[1]);
        }
        temp.GlyphRanges = KeepRanges(pAtlas, &ranges);
    }
    return &temp;
}

static int FA_AddFont(lua_State* L)
{
    FA;
    ImFontConfig config;
    ImFontConfig* p = FontConfig(L, 2, config, fa);
    if (!p)
        luaL_argerror(L, 2, "ImFontConfig expected");
    PushRef(L, fa->AddFont(p));
    return 1;
}

static int FA_AddFontDefault(lua_State* L)
{
    FA;
    ImFontConfig config;
    PushRef(L, fa->AddFontDefault(FontConfig(L, 2, config, fa)));
    return 1;
}

static int FA_AddFontFromFileTTF(lua_State* L)
{
    FA;
    ImFontConfig config;
    const char* path = Str(L, 2);
    float size = Num(L, 3);
    ImFontConfig* pConfig = FontConfig(L, 4, config, fa);
    const ImWchar* pRanges = KeepRanges(fa, Opt<ImGlyphRanges>(L, 5));
    // a missing file is an assertion in imgui
    FILE* f = fopen(path, "rb");
    if (!f)
    {
        lua_pushnil(L);
        return 1;
    }
    fclose(f);
    PushRef(L, fa->AddFontFromFileTTF(path, size, pConfig, pRanges));
    return 1;
}

// the data is copied, the atlas frees what it was given
static void* FontData(lua_State* L, int index, int size)
{
    const void* pSource;
    if (lua_type(L, index) == LUA_TSTRING)
    {
        size_t length;
        pSource = lua_tolstring(L, index, &length);
        if ((size_t)size > length)
            size = (int)length;
    }
    else
        pSource = (const void*)(intptr_t)(int64_t)luaL_checknumber(L, index);
    if (!pSource || size <= 0)
        luaL_argerror(L, index, "font data expected");
    void* p = ImGui::MemAlloc(size);
    memcpy(p, pSource, size);
    return p;
}

static int FA_AddFontFromMemoryTTF(lua_State* L)
{
    FA;
    ImFontConfig config;
    int size = Int(L, 3);
    void* pData = FontData(L, 2, size);
    if (lua_type(L, 2) == LUA_TSTRING && (size_t)size > lua_objlen(L, 2))
        size = (int)lua_objlen(L, 2);
    PushRef(L, fa->AddFontFromMemoryTTF(pData, size, Num(L, 4), FontConfig(L, 5, config, fa),
        KeepRanges(fa, Opt<ImGlyphRanges>(L, 6))));
    return 1;
}

static int FA_AddFontFromMemoryCompressedTTF(lua_State* L)
{
    FA;
    ImFontConfig config;
    int size = Int(L, 3);
    if (lua_type(L, 2) == LUA_TSTRING && (size_t)size > lua_objlen(L, 2))
        size = (int)lua_objlen(L, 2);
    void* pData = FontData(L, 2, size);
    ImFont* font = fa->AddFontFromMemoryCompressedTTF(pData, size, Num(L, 4), FontConfig(L, 5, config, fa),
        KeepRanges(fa, Opt<ImGlyphRanges>(L, 6)));
    ImGui::MemFree(pData);
    PushRef(L, font);
    return 1;
}

static int FA_AddFontFromMemoryCompressedBase85TTF(lua_State* L)
{
    FA;
    ImFontConfig config;
    PushRef(L, fa->AddFontFromMemoryCompressedBase85TTF(Str(L, 2), Num(L, 3), FontConfig(L, 4, config, fa),
        KeepRanges(fa, Opt<ImGlyphRanges>(L, 5))));
    return 1;
}

static int FA_ClearTexData(lua_State* L)
{
    FA;
    fa->ClearTexData();
    return 0;
}

static int FA_ClearInputData(lua_State* L)
{
    FA;
    fa->ClearInputData();
    return 0;
}

static int FA_ClearFonts(lua_State* L)
{
    FA;
    fa->ClearFonts();
    return 0;
}

static int FA_Clear(lua_State* L)
{
    FA;
    fa->Clear();
    return 0;
}

static int FA_Build(lua_State* L)
{
    FA;
    PushBool(L, fa->Build());
    return 1;
}

static int FA_GetTexDataAsAlpha8(lua_State* L)
{
    FA;
    unsigned char* pixels;
    int width, height, bpp;
    fa->GetTexDataAsAlpha8(&pixels, &width, &height, &bpp);
    lua_pushlightuserdata(L, pixels);
    lua_pushinteger(L, width);
    lua_pushinteger(L, height);
    lua_pushinteger(L, bpp);
    return 4;
}

static int FA_GetTexDataAsRGBA32(lua_State* L)
{
    FA;
    unsigned char* pixels;
    int width, height, bpp;
    fa->GetTexDataAsRGBA32(&pixels, &width, &height, &bpp);
    lua_pushlightuserdata(L, pixels);
    lua_pushinteger(L, width);
    lua_pushinteger(L, height);
    lua_pushinteger(L, bpp);
    return 4;
}

static int FA_SetTexID(lua_State* L)
{
    FA;
    fa->SetTexID(Tex(L, 2));
    return 0;
}

#define GLYPH_RANGES(name) \
    static int FA_##name(lua_State* L) \
    { \
        FA; \
        PushRanges(L, fa->name()); \
        return 1; \
    }
GLYPH_RANGES(GetGlyphRangesDefault)
GLYPH_RANGES(GetGlyphRangesKorean)
GLYPH_RANGES(GetGlyphRangesJapanese)
GLYPH_RANGES(GetGlyphRangesChinese)
GLYPH_RANGES(GetGlyphRangesCyrillic)
GLYPH_RANGES(GetGlyphRangesThai)

static int FA_AddCustomRectRegular(lua_State* L)
{
    FA;
    lua_pushinteger(L, fa->AddCustomRectRegular((unsigned int)U32(L, 2), Int(L, 3), Int(L, 4)));
    return 1;
}

static int FA_AddCustomRectFontGlyph(lua_State* L)
{
    FA;
    lua_pushinteger(L, fa->AddCustomRectFontGlyph(Get<ImFont>(L, 2), (ImWchar)Int(L, 3), Int(L, 4), Int(L, 5), Num(L, 6),
        OptV2(L, 7, ImVec2(0, 0))));
    return 1;
}

static int FA_CalcCustomRectUV(lua_State* L)
{
    FA;
    ImVec2 uvMin, uvMax;
    fa->CalcCustomRectUV(Get<ImFontAtlasCustomRect>(L, 2), &uvMin, &uvMax);
    Push(L, uvMin);
    Push(L, uvMax);
    return 2;
}

static int FA_GetCustomRectByIndex(lua_State* L)
{
    FA;
    int index = Int(L, 2);
    PushRef(L, index >= 0 && index < fa->CustomRects.Size ? &fa->CustomRects[index] : nullptr);
    return 1;
}

static int AtlasFonts(lua_State* L, void* p)
{
    ImVector<ImFont*>& fonts = *(ImVector<ImFont*>*)p;
    PushArray(L, fonts.Data, fonts.Size, K_FONT, 1);
    return 1;
}

static int CustomRectIsPacked(lua_State* L)
{
    PushBool(L, Get<ImFontAtlasCustomRect>(L, 1)->IsPacked());
    return 1;
}

// ImFontAtlas::GlyphRangesBuilder
#define GB ImFontAtlasGlyphRangesBuilder* gb = Get<ImFontAtlasGlyphRangesBuilder>(L, 1)

static int GB_GetBit(lua_State* L)
{
    GB;
    PushBool(L, gb->GetBit(Int(L, 2) & 0xFFFF));
    return 1;
}

static int GB_SetBit(lua_State* L)
{
    GB;
    gb->SetBit(Int(L, 2) & 0xFFFF);
    return 0;
}

static int GB_AddChar(lua_State* L)
{
    GB;
    gb->AddChar((ImWchar)Int(L, 2));
    return 0;
}

static int GB_AddText(lua_State* L)
{
    GB;
    gb->AddText(Str(L, 2));
    return 0;
}

static int GB_AddRanges(lua_State* L)
{
    GB;
    ImGlyphRanges* pRanges = Get<ImGlyphRanges>(L, 2);
    if (!pRanges->data.empty() && pRanges->data.back() == 0)
        gb->AddRanges(pRanges->data.data());
    return 0;
}

static int GB_BuildRanges(lua_State* L)
{
    GB;
    ImVector<ImWchar> out;
    gb->BuildRanges(&out);
    ImGlyphRanges* p = PushNew<ImGlyphRanges>(L);
    new (p) ImGlyphRanges();
    Own(L, p);
    p->data.assign(out.begin(), out.end());
    if (p->data.empty() || p->data.back() != 0)
        p->data.push_back(0);
    return 1;
}

// ImFontConfig
static int ConfigRangesGet(lua_State* L, void* p)
{
    PushRanges(L, *(const ImWchar**)p);
    return 1;
}

// kept for good, a config's ranges are read when a font is added
static void ConfigRangesSet(lua_State* L, void* p, int value)
{
    static std::list<std::vector<ImWchar>> kept;
    ImGlyphRanges* pRanges = Opt<ImGlyphRanges>(L, value);
    if (!pRanges)
    {
        *(const ImWchar**)p = nullptr;
        return;
    }
    kept.push_back(pRanges->data);
    if (kept.back().empty() || kept.back().back() != 0)
        kept.back().push_back(0);
    *(const ImWchar**)p = kept.back().data();
}

static int ConfigNameGet(lua_State* L, void* p)
{
    lua_pushstring(L, (const char*)p);
    return 1;
}

static void ConfigNameSet(lua_State* L, void* p, int value)
{
    const char* name = Str(L, value);
    strncpy((char*)p, name, 31);
    ((char*)p)[31] = 0;
}

// ImFont
#define FN ImFont* fn = Get<ImFont>(L, 1)

static int FN_ClearOutputData(lua_State* L)
{
    FN;
    fn->ClearOutputData();
    return 0;
}

static int FN_BuildLookupTable(lua_State* L)
{
    FN;
    fn->BuildLookupTable();
    return 0;
}

static int FN_FindGlyph(lua_State* L)
{
    FN;
    PushRef(L, (ImFontGlyph*)fn->FindGlyph((ImWchar)Int(L, 2)));
    return 1;
}

static int FN_SetFallbackChar(lua_State* L)
{
    FN;
    fn->SetFallbackChar((ImWchar)Int(L, 2));
    return 0;
}

static int FN_GetCharAdvance(lua_State* L)
{
    FN;
    lua_pushnumber(L, fn->GetCharAdvance((ImWchar)Int(L, 2)));
    return 1;
}

static int FN_IsLoaded(lua_State* L)
{
    FN;
    PushBool(L, fn->IsLoaded());
    return 1;
}

static int FN_CalcTextSizeA(lua_State* L)
{
    FN;
    size_t length;
    const char* text = luaL_checklstring(L, 5, &length);
    const char* remaining = nullptr;
    Push(L, fn->CalcTextSizeA(Num(L, 2), Num(L, 3), Num(L, 4), text, text + length, &remaining));
    lua_pushinteger(L, remaining ? (lua_Integer)(remaining - text) : (lua_Integer)length);
    return 2;
}

static int FN_CalcWordWrapPositionA(lua_State* L)
{
    FN;
    size_t length;
    const char* text = luaL_checklstring(L, 3, &length);
    const char* position = fn->CalcWordWrapPositionA(Num(L, 2), text, text + length, Num(L, 4));
    lua_pushinteger(L, (lua_Integer)(position - text));
    return 1;
}

static int FN_RenderChar(lua_State* L)
{
    FN;
    fn->RenderChar(Get<ImDrawList>(L, 2), Num(L, 3), V2(L, 4), U32(L, 5), (unsigned short)Int(L, 6));
    return 0;
}

static int FN_RenderText(lua_State* L)
{
    FN;
    size_t length;
    const char* text = luaL_checklstring(L, 7, &length);
    fn->RenderText(Get<ImDrawList>(L, 2), Num(L, 3), V2(L, 4), U32(L, 5), V4(L, 6), text, text + length,
        OptNum(L, 8, 0.0f), OptBool(L, 9, false));
    return 0;
}

static int FontContainerAtlas(lua_State* L, void* p)
{
    PushRef(L, *(ImFontAtlas**)p);
    return 1;
}

// ImGuiStorage
#define ST ImGuiStorage* st = Get<ImGuiStorage>(L, 1)

static int ST_Clear(lua_State* L)
{
    ST;
    st->Clear();
    return 0;
}

static int ST_GetInt(lua_State* L)
{
    ST;
    lua_pushinteger(L, st->GetInt(U32(L, 2), OptInt(L, 3, 0)));
    return 1;
}

static int ST_SetInt(lua_State* L)
{
    ST;
    st->SetInt(U32(L, 2), Int(L, 3));
    return 0;
}

static int ST_GetBool(lua_State* L)
{
    ST;
    PushBool(L, st->GetBool(U32(L, 2), OptBool(L, 3, false)));
    return 1;
}

static int ST_SetBool(lua_State* L)
{
    ST;
    st->SetBool(U32(L, 2), lua_toboolean(L, 3) != 0);
    return 0;
}

static int ST_GetFloat(lua_State* L)
{
    ST;
    lua_pushnumber(L, st->GetFloat(U32(L, 2), OptNum(L, 3, 0.0f)));
    return 1;
}

static int ST_SetFloat(lua_State* L)
{
    ST;
    st->SetFloat(U32(L, 2), Num(L, 3));
    return 0;
}

static int ST_SetAllInt(lua_State* L)
{
    ST;
    st->SetAllInt(Int(L, 2));
    return 0;
}

// ImGuiTextFilter
#define TF ImGuiTextFilter* tf = Get<ImGuiTextFilter>(L, 1)

static int TF_Clear(lua_State* L)
{
    TF;
    tf->Clear();
    return 0;
}

static int TF_Draw(lua_State* L)
{
    TF;
    PushBool(L, tf->Draw(OptStr(L, 2, "Filter (inc,-exc)"), OptNum(L, 3, 0.0f)));
    return 1;
}

static int TF_PassFilter(lua_State* L)
{
    TF;
    PushBool(L, tf->PassFilter(Str(L, 2)));
    return 1;
}

static int TF_IsActive(lua_State* L)
{
    TF;
    PushBool(L, tf->IsActive());
    return 1;
}

static int TF_Build(lua_State* L)
{
    TF;
    tf->Build();
    return 0;
}

static int FilterInputGet(lua_State* L, void* p)
{
    lua_pushstring(L, (const char*)p);
    return 1;
}

static void FilterInputSet(lua_State* L, void* p, int value)
{
    strncpy((char*)p, Str(L, value), 255);
    ((char*)p)[255] = 0;
}

// ImGuiListClipper
static int LC_Step(lua_State* L)
{
    PushBool(L, Get<ImGuiListClipper>(L, 1)->Step());
    return 1;
}

static int LC_Begin(lua_State* L)
{
    Get<ImGuiListClipper>(L, 1)->Begin(Int(L, 2), OptNum(L, 3, -1.0f));
    return 0;
}

static int LC_End(lua_State* L)
{
    Get<ImGuiListClipper>(L, 1)->End();
    return 0;
}

// ImGuiTextEditCallbackData
static int CallbackBufGet(lua_State* L, void* p)
{
    lua_pushstring(L, *(const char**)p);
    return 1;
}

// the whole text replaced, as DeleteChars and InsertChars would
static void CallbackBufSet(lua_State* L, void* p, int value)
{
    ImGuiTextEditCallbackData* data = (ImGuiTextEditCallbackData*)((char*)p - offsetof(ImGuiTextEditCallbackData, Buf));
    size_t length;
    const char* text = luaL_checklstring(L, value, &length);
    if ((int)length >= data->BufSize)
        length = data->BufSize - 1;
    memcpy(data->Buf, text, length);
    data->Buf[length] = 0;
    data->BufTextLen = (int)length;
    data->BufDirty = true;
    if (data->CursorPos > (int)length)
        data->CursorPos = (int)length;
    if (data->SelectionStart > (int)length)
        data->SelectionStart = (int)length;
    if (data->SelectionEnd > (int)length)
        data->SelectionEnd = (int)length;
}

static int CB_DeleteChars(lua_State* L)
{
    Get<ImGuiTextEditCallbackData>(L, 1)->DeleteChars(Int(L, 2), Int(L, 3));
    return 0;
}

static int CB_InsertChars(lua_State* L)
{
    Get<ImGuiTextEditCallbackData>(L, 1)->InsertChars(Int(L, 2), Str(L, 3));
    return 0;
}

static int CB_HasSelection(lua_State* L)
{
    PushBool(L, Get<ImGuiTextEditCallbackData>(L, 1)->HasSelection());
    return 1;
}

// the callbacks run the script's function, in the state of the call that set it
struct LuaCallback
{
    lua_State* L;
    int function;
};

static int TextEditCallback(ImGuiTextEditCallbackData* data)
{
    LuaCallback* callback = (LuaCallback*)data->UserData;
    lua_State* L = callback->L;
    lua_pushvalue(L, callback->function);
    PushRef(L, data);
    lua_call(L, 1, 1);
    int result = (int)lua_tointeger(L, -1);
    lua_pop(L, 1);
    return result;
}

// the function is the setting state's, the window comes in the same frame of the same script
static const char* const SIZE_CALLBACK = "moonimgui.sizecallback";

static void SizeConstraintCallback(ImGuiSizeConstraintCallbackData* data)
{
    lua_State* L = (lua_State*)data->UserData;
    lua_getfield(L, LUA_REGISTRYINDEX, SIZE_CALLBACK);
    if (!lua_isfunction(L, -1))
    {
        lua_pop(L, 1);
        return;
    }
    PushRef(L, data);
    lua_call(L, 1, 0);
}

// the renderer
static ImGuiContext* s_pDefaultContext = nullptr;

static void SetupIO(ImGuiIO& io)
{
    // imgui's keys as the window's virtual keys
    static const int keys[ImGuiKey_COUNT] = {0x09, 0x25, 0x27, 0x26, 0x28, 0x21, 0x22, 0x24, 0x23, 0x2E, 0x08, 0x0D, 0x1B,
        'A', 'C', 'V', 'X', 'Y', 'Z'};
    for (int i = 0; i < ImGuiKey_COUNT; i++)
        io.KeyMap[i] = keys[i];
    io.RenderDrawListsFn = nullptr;
}

static int NewRenderer(lua_State* L)
{
    if (!s_pDefaultContext)
        s_pDefaultContext = ImGui::GetCurrentContext();
    Renderer* p = PushNew<Renderer>(L);
    p->pContext = ImGui::CreateContext();
    ImGui::SetCurrentContext(p->pContext);
    // each context its own fonts, imgui's default atlas is shared
    p->pAtlas = (ImFontAtlas*)ImGui::MemAlloc(sizeof(ImFontAtlas));
    IM_PLACEMENT_NEW(p->pAtlas) ImFontAtlas();
    ImGui::GetIO().Fonts = p->pAtlas;
    SetupIO(ImGui::GetIO());
    p->pBackend = BackendCreate();
    Own(L, p);
    return 1;
}

static void DestroyRenderer(void* ptr)
{
    Renderer* p = (Renderer*)ptr;
    if (!p->pContext)
        return;
    ImGuiContext* pPrevious = ImGui::GetCurrentContext();
    ImGui::SetCurrentContext(p->pContext);
    BackendDestroy(p->pBackend);
    ImGui::Shutdown();
    s_ranges.erase(p->pAtlas);
    p->pAtlas->~ImFontAtlas();
    ImGui::MemFree(p->pAtlas);
    ImGui::GetIO().Fonts = nullptr;
    ImGui::DestroyContext(p->pContext);
    ImGui::SetCurrentContext(pPrevious != p->pContext ? pPrevious : s_pDefaultContext);
    p->pContext = nullptr;
}

#define RN Renderer* rn = Get<Renderer>(L, 1); ImGui::SetCurrentContext(rn->pContext)

static int RN_SwitchContext(lua_State* L)
{
    RN;
    return 0;
}

static int RN_RebuildFonts(lua_State* L)
{
    RN;
    BackendInvalidateFonts(rn->pBackend);
    return 0;
}

static int RN_CreateTextureFromFile(lua_State* L)
{
    RN;
    PushTex(L, BackendCreateTextureFromFile(Str(L, 2)));
    return 1;
}

static int RN_CreateTextureFromMemory(lua_State* L)
{
    RN;
    const void* pData;
    size_t size;
    if (lua_type(L, 2) == LUA_TSTRING)
    {
        pData = lua_tolstring(L, 2, &size);
        if (!lua_isnoneornil(L, 3) && (size_t)luaL_checkinteger(L, 3) < size)
            size = (size_t)luaL_checkinteger(L, 3);
    }
    else
    {
        pData = (const void*)(intptr_t)(int64_t)luaL_checknumber(L, 2);
        size = (size_t)luaL_checkinteger(L, 3);
    }
    PushTex(L, pData && size ? BackendCreateTextureFromMemory(pData, size) : nullptr);
    return 1;
}

// a d3d9 texture's address in the game it was made for, here what the game's natives give for a texture
static int RN_GetTextureFromAddress(lua_State* L)
{
    PushTex(L, Tex(L, 2));
    return 1;
}

static int RN_ReleaseTexture(lua_State* L)
{
    BackendReleaseTexture(Tex(L, 2));
    return 0;
}

static int RN_BeginFrame(lua_State* L)
{
    RN;
    BackendNewFrame(rn->pBackend);
    ImGui::NewFrame();
    return 0;
}

static int RN_EndFrame(lua_State* L)
{
    RN;
    ImGui::Render();
    BackendRender(rn->pBackend, ImGui::GetDrawData());
    return 0;
}

enum
{
    WM_KILLFOCUS_ = 0x0008,
    WM_KEYDOWN_ = 0x0100,
    WM_KEYUP_ = 0x0101,
    WM_CHAR_ = 0x0102,
    WM_SYSKEYDOWN_ = 0x0104,
    WM_SYSKEYUP_ = 0x0105,
    WM_MOUSEMOVE_ = 0x0200,
    WM_LBUTTONDOWN_ = 0x0201,
    WM_LBUTTONUP_ = 0x0202,
    WM_LBUTTONDBLCLK_ = 0x0203,
    WM_RBUTTONDOWN_ = 0x0204,
    WM_RBUTTONUP_ = 0x0205,
    WM_RBUTTONDBLCLK_ = 0x0206,
    WM_MBUTTONDOWN_ = 0x0207,
    WM_MBUTTONUP_ = 0x0208,
    WM_MBUTTONDBLCLK_ = 0x0209,
    WM_MOUSEWHEEL_ = 0x020A,
};

// imgui.lua's InputDeviceType: what the message was for
enum
{
    INPUT_NONE,
    INPUT_KEYBOARD,
    INPUT_MOUSE,
};

static int RN_DispatchWindowMessage(lua_State* L)
{
    RN;
    unsigned int msg = (unsigned int)luaL_checkinteger(L, 2);
    uint32_t wparam = (uint32_t)(int64_t)luaL_optnumber(L, 3, 0);
    int64_t lparam = (int64_t)luaL_optnumber(L, 4, 0);
    ImGuiIO& io = ImGui::GetIO();
    int result = INPUT_NONE;
    switch (msg)
    {
        case WM_LBUTTONDOWN_:
        case WM_LBUTTONDBLCLK_:
            io.MouseDown[0] = true;
            result = INPUT_MOUSE;
            break;
        case WM_LBUTTONUP_:
            io.MouseDown[0] = false;
            result = INPUT_MOUSE;
            break;
        case WM_RBUTTONDOWN_:
        case WM_RBUTTONDBLCLK_:
            io.MouseDown[1] = true;
            result = INPUT_MOUSE;
            break;
        case WM_RBUTTONUP_:
            io.MouseDown[1] = false;
            result = INPUT_MOUSE;
            break;
        case WM_MBUTTONDOWN_:
        case WM_MBUTTONDBLCLK_:
            io.MouseDown[2] = true;
            result = INPUT_MOUSE;
            break;
        case WM_MBUTTONUP_:
            io.MouseDown[2] = false;
            result = INPUT_MOUSE;
            break;
        case WM_MOUSEWHEEL_:
            io.MouseWheel += (int16_t)(wparam >> 16) > 0 ? 1.0f : -1.0f;
            result = INPUT_MOUSE;
            break;
        case WM_MOUSEMOVE_:
            io.MousePos.x = (float)(int16_t)(lparam & 0xFFFF);
            io.MousePos.y = (float)(int16_t)((lparam >> 16) & 0xFFFF);
            result = INPUT_MOUSE;
            break;
        case WM_KEYDOWN_:
        case WM_SYSKEYDOWN_:
            if (wparam < 256)
                io.KeysDown[wparam] = true;
            result = INPUT_KEYBOARD;
            break;
        case WM_KEYUP_:
        case WM_SYSKEYUP_:
            if (wparam < 256)
                io.KeysDown[wparam] = false;
            result = INPUT_KEYBOARD;
            break;
        case WM_CHAR_:
            // the ansi window's character, in the server's charset
            if (wparam > 0 && wparam < 0x10000)
                BackendInputCharacter(wparam);
            result = INPUT_KEYBOARD;
            break;
        case WM_KILLFOCUS_:
            memset(io.KeysDown, 0, sizeof(io.KeysDown));
            memset(io.MouseDown, 0, sizeof(io.MouseDown));
            break;
    }
    lua_pushinteger(L, result);
    return 1;
}

static int RN_Nothing(lua_State* L)
{
    return 0;
}

// the ImGui namespace
static int Version(lua_State* L)
{
    lua_pushstring(L, ImGui::GetVersion());
    return 1;
}

static int GetIO(lua_State* L)
{
    PushRef(L, &ImGui::GetIO());
    return 1;
}

static int GetStyle(lua_State* L)
{
    PushRef(L, &ImGui::GetStyle());
    return 1;
}

static int GetDrawData(lua_State* L)
{
    PushRef(L, ImGui::GetDrawData());
    return 1;
}

static int ShowTestWindow(lua_State* L)
{
    bool temp;
    ImGui::ShowTestWindow(BoolPtr(L, 1, temp));
    return 0;
}

static int ShowMetricsWindow(lua_State* L)
{
    bool temp;
    ImGui::ShowMetricsWindow(BoolPtr(L, 1, temp));
    return 0;
}

static int ShowStyleEditor(lua_State* L)
{
    ImGui::ShowStyleEditor(Opt<ImGuiStyle>(L, 1));
    return 0;
}

static int ShowUserGuide(lua_State* L)
{
    ImGui::ShowUserGuide();
    return 0;
}

static int Begin(lua_State* L)
{
    bool temp;
    PushBool(L, ImGui::Begin(Str(L, 1), BoolPtr(L, 2, temp), OptInt(L, 3, 0)));
    return 1;
}

static int End(lua_State* L)
{
    ImGui::End();
    return 0;
}

static int BeginChild(lua_State* L)
{
    ImVec2 size = OptV2(L, 2, ImVec2(0, 0));
    bool border = OptBool(L, 3, false);
    int flags = OptInt(L, 4, 0);
    if (lua_type(L, 1) == LUA_TNUMBER)
        PushBool(L, ImGui::BeginChild((ImGuiID)U32(L, 1), size, border, flags));
    else
        PushBool(L, ImGui::BeginChild(Str(L, 1), size, border, flags));
    return 1;
}

#define VOID0(name) \
    static int name(lua_State* L) \
    { \
        ImGui::name(); \
        return 0; \
    }
#define VEC2_0(name) \
    static int name(lua_State* L) \
    { \
        Push(L, ImGui::name()); \
        return 1; \
    }
#define FLOAT0(name) \
    static int name(lua_State* L) \
    { \
        lua_pushnumber(L, ImGui::name()); \
        return 1; \
    }
#define INT0(name) \
    static int name(lua_State* L) \
    { \
        lua_pushinteger(L, ImGui::name()); \
        return 1; \
    }
#define BOOL0(name) \
    static int name(lua_State* L) \
    { \
        PushBool(L, ImGui::name()); \
        return 1; \
    }

VOID0(EndChild)
VEC2_0(GetContentRegionMax)
VEC2_0(GetContentRegionAvail)
FLOAT0(GetContentRegionAvailWidth)
VEC2_0(GetWindowContentRegionMin)
VEC2_0(GetWindowContentRegionMax)
FLOAT0(GetWindowContentRegionWidth)
VEC2_0(GetWindowPos)
VEC2_0(GetWindowSize)
FLOAT0(GetWindowWidth)
FLOAT0(GetWindowHeight)
BOOL0(IsWindowCollapsed)
BOOL0(IsWindowAppearing)
VOID0(SetNextWindowFocus)
FLOAT0(GetScrollX)
FLOAT0(GetScrollY)
FLOAT0(GetScrollMaxX)
FLOAT0(GetScrollMaxY)
VOID0(PopFont)
FLOAT0(GetFontSize)
VEC2_0(GetFontTexUvWhitePixel)
VOID0(PopItemWidth)
FLOAT0(CalcItemWidth)
VOID0(PopTextWrapPos)
VOID0(PopAllowKeyboardFocus)
VOID0(PopButtonRepeat)
VOID0(Separator)
VOID0(NewLine)
VOID0(Spacing)
VOID0(BeginGroup)
VOID0(EndGroup)
VEC2_0(GetCursorPos)
FLOAT0(GetCursorPosX)
FLOAT0(GetCursorPosY)
VEC2_0(GetCursorStartPos)
VEC2_0(GetCursorScreenPos)
VOID0(AlignTextToFramePadding)
FLOAT0(GetTextLineHeight)
FLOAT0(GetTextLineHeightWithSpacing)
FLOAT0(GetItemsLineHeightWithSpacing)
VOID0(NextColumn)
INT0(GetColumnIndex)
INT0(GetColumnsCount)
VOID0(PopID)
VOID0(Bullet)
VOID0(TreePop)
VOID0(TreeAdvanceToLabelPos)
FLOAT0(GetTreeNodeToLabelSpacing)
VOID0(ListBoxFooter)
VOID0(BeginTooltip)
VOID0(EndTooltip)
BOOL0(BeginMainMenuBar)
VOID0(EndMainMenuBar)
BOOL0(BeginMenuBar)
VOID0(EndMenuBar)
VOID0(EndMenu)
VOID0(EndPopup)
VOID0(CloseCurrentPopup)
VOID0(LogFinish)
VOID0(LogButtons)
VOID0(PopClipRect)
BOOL0(IsItemActive)
BOOL0(IsItemVisible)
BOOL0(IsAnyItemHovered)
BOOL0(IsAnyItemActive)
VEC2_0(GetItemRectMin)
VEC2_0(GetItemRectMax)
VEC2_0(GetItemRectSize)
VOID0(SetItemAllowOverlap)
BOOL0(IsWindowFocused)
BOOL0(IsRootWindowFocused)
BOOL0(IsRootWindowOrAnyChildFocused)
BOOL0(IsAnyWindowHovered)
FLOAT0(GetTime)
INT0(GetFrameCount)
VOID0(EndChildFrame)
VEC2_0(GetMousePos)
VEC2_0(GetMousePosOnOpeningCurrentPopup)
INT0(GetMouseCursor)

static int GetWindowDrawList(lua_State* L)
{
    PushRef(L, ImGui::GetWindowDrawList());
    return 1;
}

static int SetWindowFontScale(lua_State* L)
{
    ImGui::SetWindowFontScale(Num(L, 1));
    return 0;
}

static int SetNextWindowPos(lua_State* L)
{
    ImGui::SetNextWindowPos(V2(L, 1), OptInt(L, 2, 0), OptV2(L, 3, ImVec2(0, 0)));
    return 0;
}

static int SetNextWindowSize(lua_State* L)
{
    ImGui::SetNextWindowSize(V2(L, 1), OptInt(L, 2, 0));
    return 0;
}

static int SetNextWindowSizeConstraints(lua_State* L)
{
    if (lua_isfunction(L, 3))
    {
        lua_pushvalue(L, 3);
        lua_setfield(L, LUA_REGISTRYINDEX, SIZE_CALLBACK);
        ImGui::SetNextWindowSizeConstraints(V2(L, 1), V2(L, 2), SizeConstraintCallback, L);
    }
    else
        ImGui::SetNextWindowSizeConstraints(V2(L, 1), V2(L, 2));
    return 0;
}

static int SetNextWindowContentSize(lua_State* L)
{
    ImGui::SetNextWindowContentSize(V2(L, 1));
    return 0;
}

static int SetNextWindowContentWidth(lua_State* L)
{
    ImGui::SetNextWindowContentWidth(Num(L, 1));
    return 0;
}

static int SetNextWindowCollapsed(lua_State* L)
{
    ImGui::SetNextWindowCollapsed(lua_toboolean(L, 1) != 0, OptInt(L, 2, 0));
    return 0;
}

// (pos, cond) or (name, pos, cond)
static int SetWindowPos(lua_State* L)
{
    if (lua_type(L, 1) == LUA_TSTRING)
        ImGui::SetWindowPos(Str(L, 1), V2(L, 2), OptInt(L, 3, 0));
    else
        ImGui::SetWindowPos(V2(L, 1), OptInt(L, 2, 0));
    return 0;
}

static int SetWindowSize(lua_State* L)
{
    if (lua_type(L, 1) == LUA_TSTRING)
        ImGui::SetWindowSize(Str(L, 1), V2(L, 2), OptInt(L, 3, 0));
    else
        ImGui::SetWindowSize(V2(L, 1), OptInt(L, 2, 0));
    return 0;
}

static int SetWindowCollapsed(lua_State* L)
{
    if (lua_type(L, 1) == LUA_TSTRING)
        ImGui::SetWindowCollapsed(Str(L, 1), lua_toboolean(L, 2) != 0, OptInt(L, 3, 0));
    else
        ImGui::SetWindowCollapsed(lua_toboolean(L, 1) != 0, OptInt(L, 2, 0));
    return 0;
}

static int SetWindowFocus(lua_State* L)
{
    if (lua_type(L, 1) == LUA_TSTRING)
        ImGui::SetWindowFocus(Str(L, 1));
    else
        ImGui::SetWindowFocus();
    return 0;
}

static int SetScrollX(lua_State* L)
{
    ImGui::SetScrollX(Num(L, 1));
    return 0;
}

static int SetScrollY(lua_State* L)
{
    ImGui::SetScrollY(Num(L, 1));
    return 0;
}

static int SetScrollHere(lua_State* L)
{
    ImGui::SetScrollHere(OptNum(L, 1, 0.5f));
    return 0;
}

static int SetScrollFromPosY(lua_State* L)
{
    ImGui::SetScrollFromPosY(Num(L, 1), OptNum(L, 2, 0.5f));
    return 0;
}

static int SetKeyboardFocusHere(lua_State* L)
{
    ImGui::SetKeyboardFocusHere(OptInt(L, 1, 0));
    return 0;
}

static int SetStateStorage(lua_State* L)
{
    ImGui::SetStateStorage(Opt<ImGuiStorage>(L, 1));
    return 0;
}

static int GetStateStorage(lua_State* L)
{
    PushRef(L, ImGui::GetStateStorage());
    return 1;
}

static int PushFont(lua_State* L)
{
    ImGui::PushFont(Opt<ImFont>(L, 1));
    return 0;
}

static int GetFont(lua_State* L)
{
    PushRef(L, ImGui::GetFont());
    return 1;
}

static ImGuiCol Col(lua_State* L, int index)
{
    int col = Int(L, index) - 1;
    if (col < 0 || col >= ImGuiCol_COUNT)
        luaL_argerror(L, index, "invalid color index");
    return col;
}

static int PushStyleColor(lua_State* L)
{
    ImGuiCol col = Col(L, 1);
    if (lua_type(L, 2) == LUA_TNUMBER)
        ImGui::PushStyleColor(col, U32(L, 2));
    else
        ImGui::PushStyleColor(col, V4(L, 2));
    return 0;
}

static int PopStyleColor(lua_State* L)
{
    ImGui::PopStyleColor(OptInt(L, 1, 1));
    return 0;
}

static int PushStyleVar(lua_State* L)
{
    int var = Int(L, 1);
    if (var < 0 || var >= ImGuiStyleVar_Count_)
        return luaL_argerror(L, 1, "invalid style variable");
    if (lua_type(L, 2) == LUA_TNUMBER)
        ImGui::PushStyleVar(var, Num(L, 2));
    else
        ImGui::PushStyleVar(var, V2(L, 2));
    return 0;
}

static int PopStyleVar(lua_State* L)
{
    ImGui::PopStyleVar(OptInt(L, 1, 1));
    return 0;
}

static int GetStyleColorVec4(lua_State* L)
{
    Push(L, ImGui::GetStyleColorVec4(Col(L, 1)));
    return 1;
}

static int GetStyleColorU32(lua_State* L)
{
    lua_pushnumber(L, ImGui::GetColorU32(Col(L, 1), OptNum(L, 2, 1.0f)));
    return 1;
}

static int GetColorU32(lua_State* L)
{
    if (lua_type(L, 1) == LUA_TNUMBER)
        lua_pushnumber(L, ImGui::GetColorU32(U32(L, 1)));
    else
        lua_pushnumber(L, ImGui::GetColorU32(V4(L, 1)));
    return 1;
}

static int PushItemWidth(lua_State* L)
{
    ImGui::PushItemWidth(Num(L, 1));
    return 0;
}

static int PushTextWrapPos(lua_State* L)
{
    ImGui::PushTextWrapPos(OptNum(L, 1, 0.0f));
    return 0;
}

static int PushAllowKeyboardFocus(lua_State* L)
{
    ImGui::PushAllowKeyboardFocus(lua_toboolean(L, 1) != 0);
    return 0;
}

static int PushButtonRepeat(lua_State* L)
{
    ImGui::PushButtonRepeat(lua_toboolean(L, 1) != 0);
    return 0;
}

static int SameLine(lua_State* L)
{
    ImGui::SameLine(OptNum(L, 1, 0.0f), OptNum(L, 2, -1.0f));
    return 0;
}

static int Dummy(lua_State* L)
{
    ImGui::Dummy(V2(L, 1));
    return 0;
}

static int Indent(lua_State* L)
{
    ImGui::Indent(OptNum(L, 1, 0.0f));
    return 0;
}

static int Unindent(lua_State* L)
{
    ImGui::Unindent(OptNum(L, 1, 0.0f));
    return 0;
}

static int SetCursorPos(lua_State* L)
{
    ImGui::SetCursorPos(V2(L, 1));
    return 0;
}

static int SetCursorPosX(lua_State* L)
{
    ImGui::SetCursorPosX(Num(L, 1));
    return 0;
}

static int SetCursorPosY(lua_State* L)
{
    ImGui::SetCursorPosY(Num(L, 1));
    return 0;
}

static int SetCursorScreenPos(lua_State* L)
{
    ImGui::SetCursorScreenPos(V2(L, 1));
    return 0;
}

static int Columns(lua_State* L)
{
    ImGui::Columns(OptInt(L, 1, 1), OptStr(L, 2, nullptr), OptBool(L, 3, true));
    return 0;
}

static int GetColumnWidth(lua_State* L)
{
    lua_pushnumber(L, ImGui::GetColumnWidth(OptInt(L, 1, -1)));
    return 1;
}

static int SetColumnWidth(lua_State* L)
{
    ImGui::SetColumnWidth(Int(L, 1), Num(L, 2));
    return 0;
}

static int GetColumnOffset(lua_State* L)
{
    lua_pushnumber(L, ImGui::GetColumnOffset(OptInt(L, 1, -1)));
    return 1;
}

static int SetColumnOffset(lua_State* L)
{
    ImGui::SetColumnOffset(Int(L, 1), Num(L, 2));
    return 0;
}

static int PushID(lua_State* L)
{
    switch (lua_type(L, 1))
    {
        case LUA_TNUMBER: ImGui::PushID(Int(L, 1)); break;
        case LUA_TSTRING: ImGui::PushID(Str(L, 1)); break;
        default: ImGui::PushID(lua_topointer(L, 1)); break;
    }
    return 0;
}

static int GetID(lua_State* L)
{
    if (lua_type(L, 1) == LUA_TSTRING)
        lua_pushnumber(L, ImGui::GetID(Str(L, 1)));
    else
        lua_pushnumber(L, ImGui::GetID(lua_topointer(L, 1)));
    return 1;
}

static int TextUnformatted(lua_State* L)
{
    size_t length;
    const char* text = luaL_checklstring(L, 1, &length);
    ImGui::TextUnformatted(text, text + length);
    return 0;
}

static int TextFn(lua_State* L)
{
    ImGui::Text("%s", Text(L, 1));
    return 0;
}

static int TextColored(lua_State* L)
{
    ImVec4 col = V4(L, 1);
    ImGui::TextColored(col, "%s", Text(L, 2));
    return 0;
}

static int TextDisabled(lua_State* L)
{
    ImGui::TextDisabled("%s", Text(L, 1));
    return 0;
}

static int TextWrapped(lua_State* L)
{
    ImGui::TextWrapped("%s", Text(L, 1));
    return 0;
}

static int LabelText(lua_State* L)
{
    const char* label = Str(L, 1);
    ImGui::LabelText(label, "%s", Text(L, 2));
    return 0;
}

static int BulletText(lua_State* L)
{
    ImGui::BulletText("%s", Text(L, 1));
    return 0;
}

static int SetTooltip(lua_State* L)
{
    ImGui::SetTooltip("%s", Text(L, 1));
    return 0;
}

static int LogText(lua_State* L)
{
    ImGui::LogText("%s", Text(L, 1));
    return 0;
}

static int Button(lua_State* L)
{
    PushBool(L, ImGui::Button(Str(L, 1), OptV2(L, 2, ImVec2(0, 0))));
    return 1;
}

static int SmallButton(lua_State* L)
{
    PushBool(L, ImGui::SmallButton(Str(L, 1)));
    return 1;
}

static int InvisibleButton(lua_State* L)
{
    PushBool(L, ImGui::InvisibleButton(Str(L, 1), V2(L, 2)));
    return 1;
}

static int Image(lua_State* L)
{
    ImGui::Image(Tex(L, 1), V2(L, 2), OptV2(L, 3, ImVec2(0, 0)), OptV2(L, 4, ImVec2(1, 1)),
        OptV4(L, 5, ImVec4(1, 1, 1, 1)), OptV4(L, 6, ImVec4(0, 0, 0, 0)));
    return 0;
}

static int ImageButton(lua_State* L)
{
    PushBool(L, ImGui::ImageButton(Tex(L, 1), V2(L, 2), OptV2(L, 3, ImVec2(0, 0)), OptV2(L, 4, ImVec2(1, 1)),
        OptInt(L, 5, -1), OptV4(L, 6, ImVec4(0, 0, 0, 0)), OptV4(L, 7, ImVec4(1, 1, 1, 1))));
    return 1;
}

static int Checkbox(lua_State* L)
{
    bool temp;
    bool* p = BoolPtr(L, 2, temp);
    if (!p)
        luaL_argerror(L, 2, "ImBool expected");
    PushBool(L, ImGui::Checkbox(Str(L, 1), p));
    return 1;
}

static int CheckboxFlags(lua_State* L)
{
    PushBool(L, ImGui::CheckboxFlags(Str(L, 1), (unsigned int*)&Get<ImInt>(L, 2)->v, (unsigned int)U32(L, 3)));
    return 1;
}

// (label, active) or (label, ImInt, value)
static int RadioButton(lua_State* L)
{
    if (ImInt* p = To<ImInt>(L, 2))
        PushBool(L, ImGui::RadioButton(Str(L, 1), &p->v, Int(L, 3)));
    else
        PushBool(L, ImGui::RadioButton(Str(L, 1), lua_toboolean(L, 2) != 0));
    return 1;
}

// the items: a table of strings, or a string of zero separated ones
static void Items(lua_State* L, int index, std::vector<const char*>& items)
{
    luaL_checktype(L, index, LUA_TTABLE);
    int count = (int)lua_objlen(L, index);
    items.resize(count);
    for (int i = 0; i < count; i++)
    {
        lua_rawgeti(L, index, i + 1);
        items[i] = lua_tostring(L, -1);
        if (!items[i])
            items[i] = "";
        // the table holds the strings
        lua_pop(L, 1);
    }
}

static int Combo(lua_State* L)
{
    const char* label = Str(L, 1);
    int* current = &Get<ImInt>(L, 2)->v;
    if (lua_type(L, 3) == LUA_TSTRING)
    {
        // the zeros' list ends with two
        size_t length;
        const char* items = lua_tolstring(L, 3, &length);
        std::string list(items, length);
        list.append(2, '\0');
        PushBool(L, ImGui::Combo(label, current, list.c_str(), OptInt(L, 4, -1)));
        return 1;
    }
    std::vector<const char*> items;
    Items(L, 3, items);
    PushBool(L, ImGui::Combo(label, current, items.data(), (int)items.size(), OptInt(L, 4, -1)));
    return 1;
}

static void Values(lua_State* L, int index, std::vector<float>& values)
{
    luaL_checktype(L, index, LUA_TTABLE);
    int count = (int)lua_objlen(L, index);
    values.resize(count);
    for (int i = 0; i < count; i++)
    {
        lua_rawgeti(L, index, i + 1);
        values[i] = (float)lua_tonumber(L, -1);
        lua_pop(L, 1);
    }
}

// (label, values, offset, overlay, min, max, size), the Ex ones with the count after the values
template<bool HISTOGRAM, bool EX> int Plot(lua_State* L)
{
    std::vector<float> values;
    Values(L, 2, values);
    int count = (int)values.size(), arg = 3;
    if (EX)
    {
        count = Int(L, 3);
        if (count > (int)values.size())
            count = (int)values.size();
        arg = 4;
    }
    int offset = OptInt(L, arg, 0);
    const char* overlay = OptStr(L, arg + 1, nullptr);
    float scaleMin = OptNum(L, arg + 2, FLT_MAX), scaleMax = OptNum(L, arg + 3, FLT_MAX);
    ImVec2 size = OptV2(L, arg + 4, ImVec2(0, 0));
    if (HISTOGRAM)
        ImGui::PlotHistogram(Str(L, 1), values.data(), count, offset, overlay, scaleMin, scaleMax, size);
    else
        ImGui::PlotLines(Str(L, 1), values.data(), count, offset, overlay, scaleMin, scaleMax, size);
    return 0;
}

static int ProgressBar(lua_State* L)
{
    ImGui::ProgressBar(Num(L, 1), OptV2(L, 2, ImVec2(-1, 0)), OptStr(L, 3, nullptr));
    return 0;
}

template<int N> int DragFloatN(lua_State* L)
{
    const char* label = Str(L, 1);
    float* v = Floats(L, 2, N);
    float speed = OptNum(L, 3, 1.0f), min = OptNum(L, 4, 0.0f), max = OptNum(L, 5, 0.0f);
    const char* format = OptStr(L, 6, "%.3f");
    float power = OptNum(L, 7, 1.0f);
    bool result;
    switch (N)
    {
        case 1: result = ImGui::DragFloat(label, v, speed, min, max, format, power); break;
        case 2: result = ImGui::DragFloat2(label, v, speed, min, max, format, power); break;
        case 3: result = ImGui::DragFloat3(label, v, speed, min, max, format, power); break;
        default: result = ImGui::DragFloat4(label, v, speed, min, max, format, power); break;
    }
    PushBool(L, result);
    return 1;
}

static int DragFloatRange2(lua_State* L)
{
    PushBool(L, ImGui::DragFloatRange2(Str(L, 1), Floats(L, 2, 1), Floats(L, 3, 1), OptNum(L, 4, 1.0f), OptNum(L, 5, 0.0f),
        OptNum(L, 6, 0.0f), OptStr(L, 7, "%.3f"), OptStr(L, 8, nullptr), OptNum(L, 9, 1.0f)));
    return 1;
}

template<int N> int DragIntN(lua_State* L)
{
    const char* label = Str(L, 1);
    int* v = Ints(L, 2, N);
    float speed = OptNum(L, 3, 1.0f);
    int min = OptInt(L, 4, 0), max = OptInt(L, 5, 0);
    const char* format = OptStr(L, 6, "%.0f");
    bool result;
    switch (N)
    {
        case 1: result = ImGui::DragInt(label, v, speed, min, max, format); break;
        case 2: result = ImGui::DragInt2(label, v, speed, min, max, format); break;
        case 3: result = ImGui::DragInt3(label, v, speed, min, max, format); break;
        default: result = ImGui::DragInt4(label, v, speed, min, max, format); break;
    }
    PushBool(L, result);
    return 1;
}

static int DragIntRange2(lua_State* L)
{
    PushBool(L, ImGui::DragIntRange2(Str(L, 1), Ints(L, 2, 1), Ints(L, 3, 1), OptNum(L, 4, 1.0f), OptInt(L, 5, 0),
        OptInt(L, 6, 0), OptStr(L, 7, "%.0f"), OptStr(L, 8, nullptr)));
    return 1;
}

// (label, ImBuffer, flags, callback) and the multiline one with the size before the flags
template<bool MULTILINE> int InputTextT(lua_State* L)
{
    const char* label = Str(L, 1);
    ImBuffer* buffer = Get<ImBuffer>(L, 2);
    int arg = 3;
    ImVec2 size(0, 0);
    if (MULTILINE)
        size = OptV2(L, arg++, ImVec2(0, 0));
    int flags = OptInt(L, arg, 0);
    LuaCallback callback{L, arg + 1};
    bool hasCallback = lua_isfunction(L, arg + 1);
    bool result;
    if (MULTILINE)
        result = ImGui::InputTextMultiline(label, buffer->buf.data(), buffer->buf.size(), size, flags,
            hasCallback ? TextEditCallback : nullptr, hasCallback ? &callback : nullptr);
    else
        result = ImGui::InputText(label, buffer->buf.data(), buffer->buf.size(), flags,
            hasCallback ? TextEditCallback : nullptr, hasCallback ? &callback : nullptr);
    PushBool(L, result);
    return 1;
}

static int InputFloat(lua_State* L)
{
    PushBool(L, ImGui::InputFloat(Str(L, 1), Floats(L, 2, 1), OptNum(L, 3, 0.0f), OptNum(L, 4, 0.0f), OptInt(L, 5, -1),
        OptInt(L, 6, 0)));
    return 1;
}

template<int N> int InputFloatN(lua_State* L)
{
    const char* label = Str(L, 1);
    float* v = Floats(L, 2, N);
    int precision = OptInt(L, 3, -1), flags = OptInt(L, 4, 0);
    bool result;
    switch (N)
    {
        case 2: result = ImGui::InputFloat2(label, v, precision, flags); break;
        case 3: result = ImGui::InputFloat3(label, v, precision, flags); break;
        default: result = ImGui::InputFloat4(label, v, precision, flags); break;
    }
    PushBool(L, result);
    return 1;
}

static int InputInt(lua_State* L)
{
    PushBool(L, ImGui::InputInt(Str(L, 1), Ints(L, 2, 1), OptInt(L, 3, 1), OptInt(L, 4, 100), OptInt(L, 5, 0)));
    return 1;
}

template<int N> int InputIntN(lua_State* L)
{
    const char* label = Str(L, 1);
    int* v = Ints(L, 2, N);
    int flags = OptInt(L, 3, 0);
    bool result;
    switch (N)
    {
        case 2: result = ImGui::InputInt2(label, v, flags); break;
        case 3: result = ImGui::InputInt3(label, v, flags); break;
        default: result = ImGui::InputInt4(label, v, flags); break;
    }
    PushBool(L, result);
    return 1;
}

template<int N> int SliderFloatN(lua_State* L)
{
    const char* label = Str(L, 1);
    float* v = Floats(L, 2, N);
    float min = Num(L, 3), max = Num(L, 4);
    const char* format = OptStr(L, 5, "%.3f");
    float power = OptNum(L, 6, 1.0f);
    bool result;
    switch (N)
    {
        case 1: result = ImGui::SliderFloat(label, v, min, max, format, power); break;
        case 2: result = ImGui::SliderFloat2(label, v, min, max, format, power); break;
        case 3: result = ImGui::SliderFloat3(label, v, min, max, format, power); break;
        default: result = ImGui::SliderFloat4(label, v, min, max, format, power); break;
    }
    PushBool(L, result);
    return 1;
}

static int SliderAngle(lua_State* L)
{
    PushBool(L, ImGui::SliderAngle(Str(L, 1), Floats(L, 2, 1), OptNum(L, 3, -360.0f), OptNum(L, 4, 360.0f)));
    return 1;
}

template<int N> int SliderIntN(lua_State* L)
{
    const char* label = Str(L, 1);
    int* v = Ints(L, 2, N);
    int min = Int(L, 3), max = Int(L, 4);
    const char* format = OptStr(L, 5, "%.0f");
    bool result;
    switch (N)
    {
        case 1: result = ImGui::SliderInt(label, v, min, max, format); break;
        case 2: result = ImGui::SliderInt2(label, v, min, max, format); break;
        case 3: result = ImGui::SliderInt3(label, v, min, max, format); break;
        default: result = ImGui::SliderInt4(label, v, min, max, format); break;
    }
    PushBool(L, result);
    return 1;
}

static int VSliderFloat(lua_State* L)
{
    PushBool(L, ImGui::VSliderFloat(Str(L, 1), V2(L, 2), Floats(L, 3, 1), Num(L, 4), Num(L, 5), OptStr(L, 6, "%.3f"),
        OptNum(L, 7, 1.0f)));
    return 1;
}

static int VSliderInt(lua_State* L)
{
    PushBool(L, ImGui::VSliderInt(Str(L, 1), V2(L, 2), Ints(L, 3, 1), Int(L, 4), Int(L, 5), OptStr(L, 6, "%.0f")));
    return 1;
}

static int ColorEdit3(lua_State* L)
{
    PushBool(L, ImGui::ColorEdit3(Str(L, 1), Floats(L, 2, 3), OptInt(L, 3, 0)));
    return 1;
}

static int ColorEdit4(lua_State* L)
{
    PushBool(L, ImGui::ColorEdit4(Str(L, 1), Floats(L, 2, 4), OptInt(L, 3, 0)));
    return 1;
}

static int ColorPicker3(lua_State* L)
{
    PushBool(L, ImGui::ColorPicker3(Str(L, 1), Floats(L, 2, 3), OptInt(L, 3, 0)));
    return 1;
}

static int ColorPicker4(lua_State* L)
{
    const float* ref = lua_isnoneornil(L, 4) ? nullptr : Floats(L, 4, 4);
    PushBool(L, ImGui::ColorPicker4(Str(L, 1), Floats(L, 2, 4), OptInt(L, 3, 0), ref));
    return 1;
}

static int ColorButton(lua_State* L)
{
    PushBool(L, ImGui::ColorButton(Str(L, 1), V4(L, 2), OptInt(L, 3, 0), OptV2(L, 4, ImVec2(0, 0))));
    return 1;
}

static int SetColorEditOptions(lua_State* L)
{
    ImGui::SetColorEditOptions(Int(L, 1));
    return 0;
}

// (label) or (id, text)
static int TreeNode(lua_State* L)
{
    if (lua_gettop(L) >= 2)
    {
        const char* id = Str(L, 1);
        PushBool(L, ImGui::TreeNode(id, "%s", Text(L, 2)));
    }
    else
        PushBool(L, ImGui::TreeNode(Str(L, 1)));
    return 1;
}

static int TreeNodeEx(lua_State* L)
{
    if (lua_gettop(L) >= 3)
    {
        const char* id = Str(L, 1);
        int flags = Int(L, 2);
        PushBool(L, ImGui::TreeNodeEx(id, flags, "%s", Text(L, 3)));
    }
    else
        PushBool(L, ImGui::TreeNodeEx(Str(L, 1), OptInt(L, 2, 0)));
    return 1;
}

static int TreePush(lua_State* L)
{
    if (lua_type(L, 1) == LUA_TSTRING)
        ImGui::TreePush(Str(L, 1));
    else
        ImGui::TreePush((const void*)nullptr);
    return 0;
}

static int SetNextTreeNodeOpen(lua_State* L)
{
    ImGui::SetNextTreeNodeOpen(lua_toboolean(L, 1) != 0, OptInt(L, 2, 0));
    return 0;
}

// (label, flags) or (label, ImBool, flags)
static int CollapsingHeader(lua_State* L)
{
    if (lua_type(L, 2) == LUA_TNUMBER || lua_isnoneornil(L, 2))
        PushBool(L, ImGui::CollapsingHeader(Str(L, 1), OptInt(L, 2, 0)));
    else
    {
        bool temp;
        PushBool(L, ImGui::CollapsingHeader(Str(L, 1), BoolPtr(L, 2, temp), OptInt(L, 3, 0)));
    }
    return 1;
}

static int Selectable(lua_State* L)
{
    const char* label = Str(L, 1);
    int flags = OptInt(L, 3, 0);
    ImVec2 size = OptV2(L, 4, ImVec2(0, 0));
    if (ImBool* p = To<ImBool>(L, 2))
        PushBool(L, ImGui::Selectable(label, &p->v, flags, size));
    else
        PushBool(L, ImGui::Selectable(label, lua_toboolean(L, 2) != 0, flags, size));
    return 1;
}

static int ListBox(lua_State* L)
{
    std::vector<const char*> items;
    const char* label = Str(L, 1);
    int* current = &Get<ImInt>(L, 2)->v;
    Items(L, 3, items);
    PushBool(L, ImGui::ListBox(label, current, items.data(), (int)items.size(), OptInt(L, 4, -1)));
    return 1;
}

// (label, size) or (label, count, height)
static int ListBoxHeader(lua_State* L)
{
    if (lua_type(L, 2) == LUA_TNUMBER)
        PushBool(L, ImGui::ListBoxHeader(Str(L, 1), Int(L, 2), OptInt(L, 3, -1)));
    else
        PushBool(L, ImGui::ListBoxHeader(Str(L, 1), OptV2(L, 2, ImVec2(0, 0))));
    return 1;
}

static int Value(lua_State* L)
{
    const char* prefix = Str(L, 1);
    switch (lua_type(L, 2))
    {
        case LUA_TBOOLEAN:
            ImGui::Value(prefix, lua_toboolean(L, 2) != 0);
            break;
        case LUA_TNUMBER:
        {
            lua_Number value = lua_tonumber(L, 2);
            if (lua_isnoneornil(L, 3) && value == (lua_Number)(int)value)
                ImGui::Value(prefix, (int)value);
            else
                ImGui::Value(prefix, (float)value, OptStr(L, 3, nullptr));
            break;
        }
        default:
            ImGui::Text("%s: %s", prefix, lua_isstring(L, 2) ? lua_tostring(L, 2) : luaL_typename(L, 2));
            break;
    }
    return 0;
}

static int BeginMenu(lua_State* L)
{
    PushBool(L, ImGui::BeginMenu(Str(L, 1), OptBool(L, 2, true)));
    return 1;
}

static int MenuItem(lua_State* L)
{
    const char* label = Str(L, 1);
    const char* shortcut = OptStr(L, 2, nullptr);
    bool enabled = OptBool(L, 4, true);
    if (ImBool* p = To<ImBool>(L, 3))
        PushBool(L, ImGui::MenuItem(label, shortcut, &p->v, enabled));
    else
        PushBool(L, ImGui::MenuItem(label, shortcut, lua_toboolean(L, 3) != 0, enabled));
    return 1;
}

static int OpenPopup(lua_State* L)
{
    ImGui::OpenPopup(Str(L, 1));
    return 0;
}

static int OpenPopupOnItemClick(lua_State* L)
{
    PushBool(L, ImGui::OpenPopupOnItemClick(OptStr(L, 1, nullptr), OptInt(L, 2, 1)));
    return 1;
}

static int BeginPopup(lua_State* L)
{
    PushBool(L, ImGui::BeginPopup(Str(L, 1)));
    return 1;
}

static int BeginPopupModal(lua_State* L)
{
    bool temp;
    PushBool(L, ImGui::BeginPopupModal(Str(L, 1), BoolPtr(L, 2, temp), OptInt(L, 3, 0)));
    return 1;
}

static int BeginPopupContextItem(lua_State* L)
{
    PushBool(L, ImGui::BeginPopupContextItem(OptStr(L, 1, nullptr), OptInt(L, 2, 1)));
    return 1;
}

static int BeginPopupContextWindow(lua_State* L)
{
    PushBool(L, ImGui::BeginPopupContextWindow(OptStr(L, 1, nullptr), OptInt(L, 2, 1), OptBool(L, 3, true)));
    return 1;
}

static int BeginPopupContextVoid(lua_State* L)
{
    PushBool(L, ImGui::BeginPopupContextVoid(OptStr(L, 1, nullptr), OptInt(L, 2, 1)));
    return 1;
}

static int IsPopupOpen(lua_State* L)
{
    PushBool(L, ImGui::IsPopupOpen(Str(L, 1)));
    return 1;
}

static int LogToTTY(lua_State* L)
{
    ImGui::LogToTTY(OptInt(L, 1, -1));
    return 0;
}

static int LogToFile(lua_State* L)
{
    ImGui::LogToFile(OptInt(L, 1, -1), OptStr(L, 2, nullptr));
    return 0;
}

static int LogToClipboard(lua_State* L)
{
    ImGui::LogToClipboard(OptInt(L, 1, -1));
    return 0;
}

static int PushClipRect(lua_State* L)
{
    ImGui::PushClipRect(V2(L, 1), V2(L, 2), lua_toboolean(L, 3) != 0);
    return 0;
}

static int StyleColorsClassic(lua_State* L)
{
    ImGui::StyleColorsClassic(Opt<ImGuiStyle>(L, 1));
    return 0;
}

static int IsItemHovered(lua_State* L)
{
    PushBool(L, ImGui::IsItemHovered(OptInt(L, 1, 0)));
    return 1;
}

static int IsItemClicked(lua_State* L)
{
    PushBool(L, ImGui::IsItemClicked(OptInt(L, 1, 0)));
    return 1;
}

static int IsWindowHovered(lua_State* L)
{
    PushBool(L, ImGui::IsWindowHovered(OptInt(L, 1, 0)));
    return 1;
}

static int IsRootWindowOrAnyChildHovered(lua_State* L)
{
    PushBool(L, ImGui::IsRootWindowOrAnyChildHovered(OptInt(L, 1, 0)));
    return 1;
}

static int IsRectVisible(lua_State* L)
{
    if (lua_isnoneornil(L, 2))
        PushBool(L, ImGui::IsRectVisible(V2(L, 1)));
    else
        PushBool(L, ImGui::IsRectVisible(V2(L, 1), V2(L, 2)));
    return 1;
}

static int GetStyleColorName(lua_State* L)
{
    lua_pushstring(L, ImGui::GetStyleColorName(Col(L, 1)));
    return 1;
}

static int CalcItemRectClosestPoint(lua_State* L)
{
    Push(L, ImGui::CalcItemRectClosestPoint(V2(L, 1), OptBool(L, 2, false), OptNum(L, 3, 0.0f)));
    return 1;
}

// (text, hide_after_double_hash, wrap_width), a text end in between is skipped
static int CalcTextSize(lua_State* L)
{
    size_t length;
    const char* text = luaL_checklstring(L, 1, &length);
    int arg = lua_type(L, 2) == LUA_TBOOLEAN || lua_type(L, 2) == LUA_TNUMBER ? 2 : 3;
    if (lua_type(L, 2) == LUA_TNUMBER && lua_gettop(L) == 2)
    {
        Push(L, ImGui::CalcTextSize(text, text + length, false, Num(L, 2)));
        return 1;
    }
    Push(L, ImGui::CalcTextSize(text, text + length, OptBool(L, arg, false), OptNum(L, arg + 1, -1.0f)));
    return 1;
}

static int CalcListClipping(lua_State* L)
{
    int start, end;
    ImGui::CalcListClipping(Int(L, 1), Num(L, 2), &start, &end);
    lua_pushinteger(L, start);
    lua_pushinteger(L, end);
    return 2;
}

static int BeginChildFrame(lua_State* L)
{
    PushBool(L, ImGui::BeginChildFrame((ImGuiID)U32(L, 1), V2(L, 2), OptInt(L, 3, 0)));
    return 1;
}

static int ColorConvertU32ToFloat4(lua_State* L)
{
    Push(L, ImGui::ColorConvertU32ToFloat4(U32(L, 1)));
    return 1;
}

static int ColorConvertFloat4ToU32(lua_State* L)
{
    lua_pushnumber(L, ImGui::ColorConvertFloat4ToU32(V4(L, 1)));
    return 1;
}

static int ColorConvertRGBtoHSV(lua_State* L)
{
    float h, s, v;
    ImGui::ColorConvertRGBtoHSV(Num(L, 1), Num(L, 2), Num(L, 3), h, s, v);
    lua_pushnumber(L, h);
    lua_pushnumber(L, s);
    lua_pushnumber(L, v);
    return 3;
}

static int ColorConvertHSVtoRGB(lua_State* L)
{
    float r, g, b;
    ImGui::ColorConvertHSVtoRGB(Num(L, 1), Num(L, 2), Num(L, 3), r, g, b);
    lua_pushnumber(L, r);
    lua_pushnumber(L, g);
    lua_pushnumber(L, b);
    return 3;
}

static int GetKeyIndex(lua_State* L)
{
    int key = Int(L, 1) - 1;
    if (key < 0 || key >= ImGuiKey_COUNT)
        return luaL_argerror(L, 1, "invalid key");
    lua_pushinteger(L, ImGui::GetKeyIndex(key));
    return 1;
}

static int UserKey(lua_State* L, int index)
{
    int key = Int(L, index);
    if (key < 0 || key >= 512)
        luaL_argerror(L, index, "invalid key");
    return key;
}

static int IsKeyDown(lua_State* L)
{
    PushBool(L, ImGui::IsKeyDown(UserKey(L, 1)));
    return 1;
}

static int IsKeyPressed(lua_State* L)
{
    PushBool(L, ImGui::IsKeyPressed(UserKey(L, 1), OptBool(L, 2, true)));
    return 1;
}

static int IsKeyReleased(lua_State* L)
{
    PushBool(L, ImGui::IsKeyReleased(UserKey(L, 1)));
    return 1;
}

static int GetKeyPressedAmount(lua_State* L)
{
    lua_pushinteger(L, ImGui::GetKeyPressedAmount(UserKey(L, 1), Num(L, 2), Num(L, 3)));
    return 1;
}

static int MouseButton(lua_State* L, int index, int def)
{
    int button = OptInt(L, index, def);
    if (button < 0 || button >= 5)
        luaL_argerror(L, index, "invalid mouse button");
    return button;
}

static int IsMouseDown(lua_State* L)
{
    PushBool(L, ImGui::IsMouseDown(MouseButton(L, 1, 0)));
    return 1;
}

static int IsMouseClicked(lua_State* L)
{
    PushBool(L, ImGui::IsMouseClicked(MouseButton(L, 1, 0), OptBool(L, 2, false)));
    return 1;
}

static int IsMouseDoubleClicked(lua_State* L)
{
    PushBool(L, ImGui::IsMouseDoubleClicked(MouseButton(L, 1, 0)));
    return 1;
}

static int IsMouseReleased(lua_State* L)
{
    PushBool(L, ImGui::IsMouseReleased(MouseButton(L, 1, 0)));
    return 1;
}

static int IsMouseDragging(lua_State* L)
{
    PushBool(L, ImGui::IsMouseDragging(MouseButton(L, 1, 0), OptNum(L, 2, -1.0f)));
    return 1;
}

static int IsMouseHoveringRect(lua_State* L)
{
    PushBool(L, ImGui::IsMouseHoveringRect(V2(L, 1), V2(L, 2), OptBool(L, 3, true)));
    return 1;
}

static int IsMousePosValid(lua_State* L)
{
    ImVec2 pos;
    ImVec2* pPos = nullptr;
    if (!lua_isnoneornil(L, 1))
    {
        pos = V2(L, 1);
        pPos = &pos;
    }
    PushBool(L, ImGui::IsMousePosValid(pPos));
    return 1;
}

static int GetMouseDragDelta(lua_State* L)
{
    Push(L, ImGui::GetMouseDragDelta(MouseButton(L, 1, 0), OptNum(L, 2, -1.0f)));
    return 1;
}

static int ResetMouseDragDelta(lua_State* L)
{
    ImGui::ResetMouseDragDelta(MouseButton(L, 1, 0));
    return 0;
}

static int SetMouseCursor(lua_State* L)
{
    ImGui::SetMouseCursor(Int(L, 1));
    return 0;
}

static int CaptureKeyboardFromApp(lua_State* L)
{
    ImGui::CaptureKeyboardFromApp(OptBool(L, 1, true));
    return 0;
}

static int CaptureMouseFromApp(lua_State* L)
{
    ImGui::CaptureMouseFromApp(OptBool(L, 1, true));
    return 0;
}

static int GetClipboardText(lua_State* L)
{
    const char* text = ImGui::GetClipboardText();
    lua_pushstring(L, text ? text : "");
    return 1;
}

static int SetClipboardText(lua_State* L)
{
    ImGui::SetClipboardText(Str(L, 1));
    return 0;
}

static void RegisterTypes(lua_State* L)
{
    static bool bDescribed = false;
    if (!bDescribed)
    {
        bDescribed = true;
        Fields<ImVec2>({FIELD(ImVec2, x, K_FLOAT), FIELD(ImVec2, y, K_FLOAT)});
        Fields<ImVec4>({FIELD(ImVec4, x, K_FLOAT), FIELD(ImVec4, y, K_FLOAT), FIELD(ImVec4, z, K_FLOAT),
            FIELD(ImVec4, w, K_FLOAT)});
        Fields<ImBool>({FIELD(ImBool, v, K_BOOL)});
        Fields<ImInt>({FIELD(ImInt, v, K_INT)});
        Fields<ImFloat>({FIELD(ImFloat, v, K_FLOAT)});
        Fields<ImFloat2>({ARRAY(ImFloat2, v, K_FLOAT)});
        Fields<ImFloat3>({ARRAY(ImFloat3, v, K_FLOAT)});
        Fields<ImFloat4>({ARRAY(ImFloat4, v, K_FLOAT)});
        Fields<ImInt2>({ARRAY(ImInt2, v, K_INT)});
        Fields<ImInt3>({ARRAY(ImInt3, v, K_INT)});
        Fields<ImInt4>({ARRAY(ImInt4, v, K_INT)});
        Fields<ImBuffer>({Field{"v", K_CUSTOM, 0, K_FLOAT, 0, BufferGet, BufferSet},
            Field{"size", K_CUSTOM, 0, K_FLOAT, 0, BufferSize, nullptr}});

        Fields<ImGuiIO>({FIELD(ImGuiIO, DisplaySize, K_VEC2), FIELD(ImGuiIO, DeltaTime, K_FLOAT),
            FIELD(ImGuiIO, IniSavingRate, K_FLOAT), CUSTOM(ImGuiIO, IniFilename, CStringGet, SetCString),
            CUSTOM(ImGuiIO, LogFilename, CStringGet, SetCString), FIELD(ImGuiIO, MouseDoubleClickTime, K_FLOAT),
            FIELD(ImGuiIO, MouseDoubleClickMaxDist, K_FLOAT), FIELD(ImGuiIO, MouseDragThreshold, K_FLOAT),
            ARRAY(ImGuiIO, KeyMap, K_INT), FIELD(ImGuiIO, KeyRepeatDelay, K_FLOAT), FIELD(ImGuiIO, KeyRepeatRate, K_FLOAT),
            FIELD_RO(ImGuiIO, Fonts, K_ATLAS), FIELD(ImGuiIO, FontGlobalScale, K_FLOAT),
            FIELD(ImGuiIO, FontAllowUserScaling, K_BOOL), FIELD(ImGuiIO, FontDefault, K_FONT),
            FIELD(ImGuiIO, DisplayFramebufferScale, K_VEC2), FIELD(ImGuiIO, DisplayVisibleMin, K_VEC2),
            FIELD(ImGuiIO, DisplayVisibleMax, K_VEC2), FIELD(ImGuiIO, OSXBehaviors, K_BOOL),
            FIELD(ImGuiIO, MousePos, K_VEC2), ARRAY(ImGuiIO, MouseDown, K_BOOL), FIELD(ImGuiIO, MouseWheel, K_FLOAT),
            FIELD(ImGuiIO, MouseDrawCursor, K_BOOL), FIELD(ImGuiIO, KeyCtrl, K_BOOL), FIELD(ImGuiIO, KeyShift, K_BOOL),
            FIELD(ImGuiIO, KeyAlt, K_BOOL), FIELD(ImGuiIO, KeySuper, K_BOOL), ARRAY(ImGuiIO, KeysDown, K_BOOL),
            ARRAY(ImGuiIO, InputCharacters, K_USHORT), FIELD(ImGuiIO, WantCaptureMouse, K_BOOL),
            FIELD(ImGuiIO, WantCaptureKeyboard, K_BOOL), FIELD(ImGuiIO, WantTextInput, K_BOOL),
            FIELD(ImGuiIO, WantMoveMouse, K_BOOL), FIELD(ImGuiIO, Framerate, K_FLOAT),
            FIELD(ImGuiIO, MetricsAllocs, K_INT), FIELD(ImGuiIO, MetricsRenderVertices, K_INT),
            FIELD(ImGuiIO, MetricsRenderIndices, K_INT), FIELD(ImGuiIO, MetricsActiveWindows, K_INT),
            FIELD(ImGuiIO, MouseDelta, K_VEC2), FIELD(ImGuiIO, MousePosPrev, K_VEC2),
            ARRAY(ImGuiIO, MouseClickedPos, K_VEC2), ARRAY(ImGuiIO, MouseClickedTime, K_FLOAT),
            ARRAY(ImGuiIO, MouseClicked, K_BOOL), ARRAY(ImGuiIO, MouseDoubleClicked, K_BOOL),
            ARRAY(ImGuiIO, MouseReleased, K_BOOL), ARRAY(ImGuiIO, MouseDownOwned, K_BOOL),
            ARRAY(ImGuiIO, MouseDownDuration, K_FLOAT), ARRAY(ImGuiIO, MouseDownDurationPrev, K_FLOAT),
            ARRAY(ImGuiIO, MouseDragMaxDistanceSqr, K_FLOAT), ARRAY(ImGuiIO, KeysDownDuration, K_FLOAT),
            ARRAY(ImGuiIO, KeysDownDurationPrev, K_FLOAT)});
        Methods<ImGuiIO>({{"AddInputCharacter", IO_AddInputCharacter},
            {"AddInputCharactersUTF8", IO_AddInputCharactersUTF8}, {"ClearInputCharacters", IO_ClearInputCharacters}});

        Fields<ImGuiStyle>({FIELD(ImGuiStyle, Alpha, K_FLOAT), FIELD(ImGuiStyle, WindowPadding, K_VEC2),
            FIELD(ImGuiStyle, WindowMinSize, K_VEC2), FIELD(ImGuiStyle, WindowRounding, K_FLOAT),
            FIELD(ImGuiStyle, WindowTitleAlign, K_VEC2), FIELD(ImGuiStyle, ChildWindowRounding, K_FLOAT),
            FIELD(ImGuiStyle, FramePadding, K_VEC2), FIELD(ImGuiStyle, FrameRounding, K_FLOAT),
            FIELD(ImGuiStyle, ItemSpacing, K_VEC2), FIELD(ImGuiStyle, ItemInnerSpacing, K_VEC2),
            FIELD(ImGuiStyle, TouchExtraPadding, K_VEC2), FIELD(ImGuiStyle, IndentSpacing, K_FLOAT),
            FIELD(ImGuiStyle, ColumnsMinSpacing, K_FLOAT), FIELD(ImGuiStyle, ScrollbarSize, K_FLOAT),
            FIELD(ImGuiStyle, ScrollbarRounding, K_FLOAT), FIELD(ImGuiStyle, GrabMinSize, K_FLOAT),
            FIELD(ImGuiStyle, GrabRounding, K_FLOAT), FIELD(ImGuiStyle, ButtonTextAlign, K_VEC2),
            FIELD(ImGuiStyle, DisplayWindowPadding, K_VEC2), FIELD(ImGuiStyle, DisplaySafeAreaPadding, K_VEC2),
            FIELD(ImGuiStyle, AntiAliasedLines, K_BOOL), FIELD(ImGuiStyle, AntiAliasedShapes, K_BOOL),
            FIELD(ImGuiStyle, CurveTessellationTol, K_FLOAT), ARRAY(ImGuiStyle, Colors, K_VEC4)});
        Methods<ImGuiStyle>({{"ScaleAllSizes", Style_ScaleAllSizes}});

        Fields<ImDrawList>({FIELD(ImDrawList, _VtxCurrentIdx, K_UINT)});
        Methods<ImDrawList>({{"PushClipRect", DL_PushClipRect}, {"PushClipRectFullScreen", DL_PushClipRectFullScreen},
            {"PopClipRect", DL_PopClipRect}, {"PushTextureID", DL_PushTextureID}, {"PopTextureID", DL_PopTextureID},
            {"GetClipRectMin", DL_GetClipRectMin}, {"GetClipRectMax", DL_GetClipRectMax}, {"AddLine", DL_AddLine},
            {"AddRect", DL_AddRect}, {"AddRectFilled", DL_AddRectFilled},
            {"AddRectFilledMultiColor", DL_AddRectFilledMultiColor}, {"AddQuad", DL_AddQuad},
            {"AddQuadFilled", DL_AddQuadFilled}, {"AddTriangle", DL_AddTriangle},
            {"AddTriangleFilled", DL_AddTriangleFilled}, {"AddCircle", DL_AddCircle},
            {"AddCircleFilled", DL_AddCircleFilled}, {"AddText", DL_AddText}, {"AddTextEx", DL_AddTextEx},
            {"AddImage", DL_AddImage}, {"AddImageQuad", DL_AddImageQuad}, {"AddPolyline", DL_AddPolyline},
            {"AddConvexPolyFilled", DL_AddConvexPolyFilled}, {"AddBezierCurve", DL_AddBezierCurve},
            {"PathClear", DL_PathClear}, {"PathLineTo", DL_PathLineTo},
            {"PathLineToMergeDuplicate", DL_PathLineToMergeDuplicate}, {"PathFillConvex", DL_PathFillConvex},
            {"PathStroke", DL_PathStroke}, {"PathArcTo", DL_PathArcTo}, {"PathArcToFast", DL_PathArcToFast},
            {"PathBezierCurveTo", DL_PathBezierCurveTo}, {"PathRect", DL_PathRect}, {"ChannelsSplit", DL_ChannelsSplit},
            {"ChannelsMerge", DL_ChannelsMerge}, {"ChannelsSetCurrent", DL_ChannelsSetCurrent},
            {"AddDrawCmd", DL_AddDrawCmd}, {"Clear", DL_Clear}, {"ClearFreeMemory", DL_ClearFreeMemory},
            {"PrimReserve", DL_PrimReserve}, {"PrimRect", DL_PrimRect}, {"PrimRectUV", DL_PrimRectUV},
            {"PrimQuadUV", DL_PrimQuadUV}, {"PrimWriteVtx", DL_PrimWriteVtx}, {"PrimWriteIdx", DL_PrimWriteIdx},
            {"PrimVtx", DL_PrimVtx}, {"UpdateClipRect", DL_UpdateClipRect}, {"UpdateTextureID", DL_UpdateTextureID}});

        Fields<ImDrawData>({FIELD(ImDrawData, Valid, K_BOOL), FIELD_RO(ImDrawData, CmdListsCount, K_INT),
            FIELD_RO(ImDrawData, TotalVtxCount, K_INT), FIELD_RO(ImDrawData, TotalIdxCount, K_INT)});
        Methods<ImDrawData>({{"DeIndexAllBuffers", DD_DeIndexAllBuffers}, {"ScaleClipRects", DD_ScaleClipRects}});
        Fields<ImDrawCmd>({FIELD(ImDrawCmd, ElemCount, K_UINT), FIELD(ImDrawCmd, ClipRect, K_VEC4),
            FIELD(ImDrawCmd, TextureId, K_TEX)});

        Fields<ImFontConfig>({FIELD(ImFontConfig, FontDataSize, K_INT), FIELD(ImFontConfig, FontDataOwnedByAtlas, K_BOOL),
            FIELD(ImFontConfig, FontNo, K_INT), FIELD(ImFontConfig, SizePixels, K_FLOAT),
            FIELD(ImFontConfig, OversampleH, K_INT), FIELD(ImFontConfig, OversampleV, K_INT),
            FIELD(ImFontConfig, PixelSnapH, K_BOOL), FIELD(ImFontConfig, GlyphExtraSpacing, K_VEC2),
            FIELD(ImFontConfig, GlyphOffset, K_VEC2), CUSTOM(ImFontConfig, GlyphRanges, ConfigRangesGet, ConfigRangesSet),
            FIELD(ImFontConfig, MergeMode, K_BOOL), FIELD(ImFontConfig, RasterizerFlags, K_UINT),
            FIELD(ImFontConfig, RasterizerMultiply, K_FLOAT), CUSTOM(ImFontConfig, Name, ConfigNameGet, ConfigNameSet),
            FIELD(ImFontConfig, DstFont, K_FONT)});

        Fields<ImFontGlyph>({FIELD(ImFontGlyph, Codepoint, K_USHORT), FIELD(ImFontGlyph, AdvanceX, K_FLOAT),
            FIELD(ImFontGlyph, X0, K_FLOAT), FIELD(ImFontGlyph, Y0, K_FLOAT), FIELD(ImFontGlyph, X1, K_FLOAT),
            FIELD(ImFontGlyph, Y1, K_FLOAT), FIELD(ImFontGlyph, U0, K_FLOAT), FIELD(ImFontGlyph, V0, K_FLOAT),
            FIELD(ImFontGlyph, U1, K_FLOAT), FIELD(ImFontGlyph, V1, K_FLOAT)});

        Fields<ImFont>({FIELD(ImFont, FontSize, K_FLOAT), FIELD(ImFont, Scale, K_FLOAT),
            FIELD(ImFont, DisplayOffset, K_VEC2), FIELD(ImFont, FallbackAdvanceX, K_FLOAT),
            FIELD(ImFont, FallbackChar, K_USHORT), FIELD_RO(ImFont, ConfigDataCount, K_SHORT),
            CUSTOM(ImFont, ContainerAtlas, FontContainerAtlas, nullptr), FIELD(ImFont, Ascent, K_FLOAT),
            FIELD(ImFont, Descent, K_FLOAT), FIELD_RO(ImFont, MetricsTotalSurface, K_INT)});
        Methods<ImFont>({{"ClearOutputData", FN_ClearOutputData}, {"BuildLookupTable", FN_BuildLookupTable},
            {"FindGlyph", FN_FindGlyph}, {"SetFallbackChar", FN_SetFallbackChar}, {"GetCharAdvance", FN_GetCharAdvance},
            {"IsLoaded", FN_IsLoaded}, {"CalcTextSizeA", FN_CalcTextSizeA},
            {"CalcWordWrapPositionA", FN_CalcWordWrapPositionA}, {"RenderChar", FN_RenderChar},
            {"RenderText", FN_RenderText}});

        Fields<ImFontAtlas>({FIELD(ImFontAtlas, TexID, K_TEX), FIELD(ImFontAtlas, TexDesiredWidth, K_INT),
            FIELD(ImFontAtlas, TexGlyphPadding, K_INT), FIELD_RO(ImFontAtlas, TexWidth, K_INT),
            FIELD_RO(ImFontAtlas, TexHeight, K_INT), FIELD_RO(ImFontAtlas, TexUvWhitePixel, K_VEC2),
            CUSTOM(ImFontAtlas, Fonts, AtlasFonts, nullptr)});
        Methods<ImFontAtlas>({{"AddFont", FA_AddFont}, {"AddFontDefault", FA_AddFontDefault},
            {"AddFontFromFileTTF", FA_AddFontFromFileTTF}, {"AddFontFromMemoryTTF", FA_AddFontFromMemoryTTF},
            {"AddFontFromMemoryCompressedTTF", FA_AddFontFromMemoryCompressedTTF},
            {"AddFontFromMemoryCompressedBase85TTF", FA_AddFontFromMemoryCompressedBase85TTF},
            {"ClearTexData", FA_ClearTexData}, {"ClearInputData", FA_ClearInputData}, {"ClearFonts", FA_ClearFonts},
            {"Clear", FA_Clear}, {"Build", FA_Build}, {"GetTexDataAsAlpha8", FA_GetTexDataAsAlpha8},
            {"GetTexDataAsRGBA32", FA_GetTexDataAsRGBA32}, {"SetTexID", FA_SetTexID},
            {"GetGlyphRangesDefault", FA_GetGlyphRangesDefault}, {"GetGlyphRangesKorean", FA_GetGlyphRangesKorean},
            {"GetGlyphRangesJapanese", FA_GetGlyphRangesJapanese}, {"GetGlyphRangesChinese", FA_GetGlyphRangesChinese},
            {"GetGlyphRangesCyrillic", FA_GetGlyphRangesCyrillic}, {"GetGlyphRangesThai", FA_GetGlyphRangesThai},
            {"AddCustomRectRegular", FA_AddCustomRectRegular}, {"AddCustomRectFontGlyph", FA_AddCustomRectFontGlyph},
            {"CalcCustomRectUV", FA_CalcCustomRectUV}, {"GetCustomRectByIndex", FA_GetCustomRectByIndex}});
        Fields<ImFontAtlasCustomRect>({FIELD_RO(ImFontAtlasCustomRect, ID, K_UINT),
            FIELD_RO(ImFontAtlasCustomRect, Width, K_USHORT), FIELD_RO(ImFontAtlasCustomRect, Height, K_USHORT),
            FIELD_RO(ImFontAtlasCustomRect, X, K_USHORT), FIELD_RO(ImFontAtlasCustomRect, Y, K_USHORT),
            FIELD(ImFontAtlasCustomRect, GlyphAdvanceX, K_FLOAT), FIELD(ImFontAtlasCustomRect, GlyphOffset, K_VEC2),
            FIELD(ImFontAtlasCustomRect, Font, K_FONT)});
        Methods<ImFontAtlasCustomRect>({{"IsPacked", CustomRectIsPacked}});
        Methods<ImFontAtlasGlyphRangesBuilder>({{"GetBit", GB_GetBit}, {"SetBit", GB_SetBit}, {"AddChar", GB_AddChar},
            {"AddText", GB_AddText}, {"AddRanges", GB_AddRanges}, {"BuildRanges", GB_BuildRanges}});

        Methods<ImGuiStorage>({{"Clear", ST_Clear}, {"GetInt", ST_GetInt}, {"SetInt", ST_SetInt}, {"GetBool", ST_GetBool},
            {"SetBool", ST_SetBool}, {"GetFloat", ST_GetFloat}, {"SetFloat", ST_SetFloat}, {"SetAllInt", ST_SetAllInt}});
        Fields<ImGuiTextFilter>({CUSTOM(ImGuiTextFilter, InputBuf, FilterInputGet, FilterInputSet),
            FIELD(ImGuiTextFilter, CountGrep, K_INT)});
        Methods<ImGuiTextFilter>({{"Clear", TF_Clear}, {"Draw", TF_Draw}, {"PassFilter", TF_PassFilter},
            {"IsActive", TF_IsActive}, {"Build", TF_Build}});
        Fields<ImGuiListClipper>({FIELD(ImGuiListClipper, StartPosY, K_FLOAT), FIELD(ImGuiListClipper, ItemsHeight, K_FLOAT),
            FIELD(ImGuiListClipper, ItemsCount, K_INT), FIELD(ImGuiListClipper, StepNo, K_INT),
            FIELD(ImGuiListClipper, DisplayStart, K_INT), FIELD(ImGuiListClipper, DisplayEnd, K_INT)});
        Methods<ImGuiListClipper>({{"Step", LC_Step}, {"Begin", LC_Begin}, {"End", LC_End}});

        Fields<ImGuiTextEditCallbackData>({FIELD_RO(ImGuiTextEditCallbackData, EventFlag, K_INT),
            FIELD_RO(ImGuiTextEditCallbackData, Flags, K_INT), FIELD_RO(ImGuiTextEditCallbackData, ReadOnly, K_BOOL),
            FIELD(ImGuiTextEditCallbackData, EventChar, K_USHORT), FIELD_RO(ImGuiTextEditCallbackData, EventKey, K_INT),
            CUSTOM(ImGuiTextEditCallbackData, Buf, CallbackBufGet, CallbackBufSet),
            FIELD(ImGuiTextEditCallbackData, BufTextLen, K_INT), FIELD_RO(ImGuiTextEditCallbackData, BufSize, K_INT),
            FIELD(ImGuiTextEditCallbackData, BufDirty, K_BOOL), FIELD(ImGuiTextEditCallbackData, CursorPos, K_INT),
            FIELD(ImGuiTextEditCallbackData, SelectionStart, K_INT),
            FIELD(ImGuiTextEditCallbackData, SelectionEnd, K_INT)});
        Methods<ImGuiTextEditCallbackData>({{"DeleteChars", CB_DeleteChars}, {"InsertChars", CB_InsertChars},
            {"HasSelection", CB_HasSelection}});
        Fields<ImGuiSizeConstraintCallbackData>({FIELD_RO(ImGuiSizeConstraintCallbackData, Pos, K_VEC2),
            FIELD_RO(ImGuiSizeConstraintCallbackData, CurrentSize, K_VEC2),
            FIELD(ImGuiSizeConstraintCallbackData, DesiredSize, K_VEC2)});

        Type<Renderer>().destroy = DestroyRenderer;
        Methods<Renderer>({{"SwitchContext", RN_SwitchContext}, {"RebuildFonts", RN_RebuildFonts},
            {"CreateTextureFromFile", RN_CreateTextureFromFile}, {"CreateTextureFromMemory", RN_CreateTextureFromMemory},
            {"GetTextureFromAddress", RN_GetTextureFromAddress}, {"ReleaseTexture", RN_ReleaseTexture},
            {"BeginFrame", RN_BeginFrame}, {"EndFrame", RN_EndFrame}, {"DispatchWindowMessage", RN_DispatchWindowMessage},
            {"OnLostDevice", RN_Nothing}, {"OnResetDevice", RN_Nothing}});
    }

    Register<ImVec2>(L);
    Register<ImVec4>(L);
    Register<ImBool>(L);
    Register<ImInt>(L);
    Register<ImFloat>(L);
    Register<ImFloat2>(L);
    Register<ImFloat3>(L);
    Register<ImFloat4>(L);
    Register<ImInt2>(L);
    Register<ImInt3>(L);
    Register<ImInt4>(L);
    Register<ImBuffer>(L);
    Register<ImGlyphRanges>(L);
    Register<ImGuiIO>(L);
    Register<ImGuiStyle>(L);
    Register<ImDrawList>(L);
    Register<ImDrawData>(L);
    Register<ImDrawCmd>(L);
    Register<ImFont>(L);
    Register<ImFontGlyph>(L);
    Register<ImFontConfig>(L);
    Register<ImFontAtlas>(L);
    Register<ImFontAtlasGlyphRangesBuilder>(L);
    Register<ImFontAtlasCustomRect>(L);
    Register<ImGuiStorage>(L);
    Register<ImGuiTextFilter>(L);
    Register<ImGuiListClipper>(L);
    Register<ImGuiTextEditCallbackData>(L);
    Register<ImGuiSizeConstraintCallbackData>(L);
    Register<Renderer>(L);

    luaL_newmetatable(L, ARRAY_META);
    lua_pushcfunction(L, ArrayIndex);
    lua_setfield(L, -2, "__index");
    lua_pushcfunction(L, ArrayNewIndex);
    lua_setfield(L, -2, "__newindex");
    lua_pushcfunction(L, ArrayLen);
    lua_setfield(L, -2, "__len");
    lua_pop(L, 1);
}

// ImCallback(function) is the function
static int ImCallback(lua_State* L)
{
    luaL_checktype(L, 1, LUA_TFUNCTION);
    lua_settop(L, 1);
    return 1;
}

#define REG(name) {#name, name}

static const luaL_Reg s_functions[] = {
    {"ImVec2", NewImVec2},
    {"ImVec4", NewImVec4},
    {"ImBool", NewImBool},
    {"ImInt", NewImInt},
    {"ImFloat", NewImFloat},
    {"ImFloat2", NewFloats<ImFloat2, 2>},
    {"ImFloat3", NewFloats<ImFloat3, 3>},
    {"ImFloat4", NewFloats<ImFloat4, 4>},
    {"ImInt2", NewInts<ImInt2, 2>},
    {"ImInt3", NewInts<ImInt3, 3>},
    {"ImInt4", NewInts<ImInt4, 4>},
    {"ImBuffer", NewImBuffer},
    {"ImGlyphRanges", NewImGlyphRanges},
    {"ImFontConfig", NewImFontConfig},
    {"ImFontAtlas", NewImFontAtlas},
    {"ImFontAtlasGlyphRangesBuilder", NewGlyphRangesBuilder},
    {"ImGuiStorage", NewImGuiStorage},
    {"ImGuiTextFilter", NewImGuiTextFilter},
    {"ImGuiListClipper", NewImGuiListClipper},
    {"ImGuiStyle", NewImGuiStyle},
    {"ImCallback", ImCallback},
    {"ImGuiRenderer", NewRenderer},
    {"GetVersion", Version},
    REG(GetIO),
    REG(GetStyle),
    REG(GetDrawData),
    REG(ShowTestWindow),
    REG(ShowMetricsWindow),
    REG(ShowStyleEditor),
    REG(ShowUserGuide),
    REG(Begin),
    REG(End),
    REG(BeginChild),
    REG(EndChild),
    REG(GetContentRegionMax),
    REG(GetContentRegionAvail),
    REG(GetContentRegionAvailWidth),
    REG(GetWindowContentRegionMin),
    REG(GetWindowContentRegionMax),
    REG(GetWindowContentRegionWidth),
    REG(GetWindowDrawList),
    REG(GetWindowPos),
    REG(GetWindowSize),
    REG(GetWindowWidth),
    REG(GetWindowHeight),
    REG(IsWindowCollapsed),
    REG(IsWindowAppearing),
    REG(SetWindowFontScale),
    REG(SetNextWindowPos),
    REG(SetNextWindowSize),
    REG(SetNextWindowSizeConstraints),
    REG(SetNextWindowContentSize),
    REG(SetNextWindowContentWidth),
    REG(SetNextWindowCollapsed),
    REG(SetNextWindowFocus),
    REG(SetWindowPos),
    REG(SetWindowSize),
    REG(SetWindowCollapsed),
    REG(SetWindowFocus),
    REG(GetScrollX),
    REG(GetScrollY),
    REG(GetScrollMaxX),
    REG(GetScrollMaxY),
    REG(SetScrollX),
    REG(SetScrollY),
    REG(SetScrollHere),
    REG(SetScrollFromPosY),
    REG(SetKeyboardFocusHere),
    REG(SetStateStorage),
    REG(GetStateStorage),
    REG(PushFont),
    REG(PopFont),
    REG(PushStyleColor),
    REG(PopStyleColor),
    REG(PushStyleVar),
    REG(PopStyleVar),
    REG(GetStyleColorVec4),
    REG(GetFont),
    REG(GetFontSize),
    REG(GetFontTexUvWhitePixel),
    REG(GetStyleColorU32),
    REG(GetColorU32),
    REG(PushItemWidth),
    REG(PopItemWidth),
    REG(CalcItemWidth),
    REG(PushTextWrapPos),
    REG(PopTextWrapPos),
    REG(PushAllowKeyboardFocus),
    REG(PopAllowKeyboardFocus),
    REG(PushButtonRepeat),
    REG(PopButtonRepeat),
    REG(Separator),
    REG(SameLine),
    REG(NewLine),
    REG(Spacing),
    REG(Dummy),
    REG(Indent),
    REG(Unindent),
    REG(BeginGroup),
    REG(EndGroup),
    REG(GetCursorPos),
    REG(GetCursorPosX),
    REG(GetCursorPosY),
    REG(SetCursorPos),
    REG(SetCursorPosX),
    REG(SetCursorPosY),
    REG(GetCursorStartPos),
    REG(GetCursorScreenPos),
    REG(SetCursorScreenPos),
    REG(AlignTextToFramePadding),
    REG(GetTextLineHeight),
    REG(GetTextLineHeightWithSpacing),
    REG(GetItemsLineHeightWithSpacing),
    REG(Columns),
    REG(NextColumn),
    REG(GetColumnIndex),
    REG(GetColumnWidth),
    REG(SetColumnWidth),
    REG(GetColumnOffset),
    REG(SetColumnOffset),
    REG(GetColumnsCount),
    REG(PushID),
    REG(PopID),
    REG(GetID),
    REG(TextUnformatted),
    {"Text", TextFn},
    REG(TextColored),
    REG(TextDisabled),
    REG(TextWrapped),
    REG(LabelText),
    REG(BulletText),
    REG(Bullet),
    REG(Button),
    REG(SmallButton),
    REG(InvisibleButton),
    REG(Image),
    REG(ImageButton),
    REG(Checkbox),
    REG(CheckboxFlags),
    REG(RadioButton),
    REG(Combo),
    {"PlotLines", Plot<false, false>},
    {"PlotLinesEx", Plot<false, true>},
    {"PlotHistogram", Plot<true, false>},
    {"PlotHistogramEx", Plot<true, true>},
    REG(ProgressBar),
    {"DragFloat", DragFloatN<1>},
    {"DragFloat2", DragFloatN<2>},
    {"DragFloat3", DragFloatN<3>},
    {"DragFloat4", DragFloatN<4>},
    REG(DragFloatRange2),
    {"DragInt", DragIntN<1>},
    {"DragInt2", DragIntN<2>},
    {"DragInt3", DragIntN<3>},
    {"DragInt4", DragIntN<4>},
    REG(DragIntRange2),
    {"InputText", InputTextT<false>},
    {"InputTextMultiline", InputTextT<true>},
    REG(InputFloat),
    {"InputFloat2", InputFloatN<2>},
    {"InputFloat3", InputFloatN<3>},
    {"InputFloat4", InputFloatN<4>},
    REG(InputInt),
    {"InputInt2", InputIntN<2>},
    {"InputInt3", InputIntN<3>},
    {"InputInt4", InputIntN<4>},
    {"SliderFloat", SliderFloatN<1>},
    {"SliderFloat2", SliderFloatN<2>},
    {"SliderFloat3", SliderFloatN<3>},
    {"SliderFloat4", SliderFloatN<4>},
    REG(SliderAngle),
    {"SliderInt", SliderIntN<1>},
    {"SliderInt2", SliderIntN<2>},
    {"SliderInt3", SliderIntN<3>},
    {"SliderInt4", SliderIntN<4>},
    REG(VSliderFloat),
    REG(VSliderInt),
    REG(ColorEdit3),
    REG(ColorEdit4),
    REG(ColorPicker3),
    REG(ColorPicker4),
    REG(ColorButton),
    REG(SetColorEditOptions),
    REG(TreeNode),
    REG(TreeNodeEx),
    REG(TreePush),
    REG(TreePop),
    REG(TreeAdvanceToLabelPos),
    REG(GetTreeNodeToLabelSpacing),
    REG(SetNextTreeNodeOpen),
    REG(CollapsingHeader),
    REG(Selectable),
    REG(ListBox),
    REG(ListBoxHeader),
    REG(ListBoxFooter),
    REG(Value),
    REG(SetTooltip),
    REG(BeginTooltip),
    REG(EndTooltip),
    REG(BeginMainMenuBar),
    REG(EndMainMenuBar),
    REG(BeginMenuBar),
    REG(EndMenuBar),
    REG(BeginMenu),
    REG(EndMenu),
    REG(MenuItem),
    REG(OpenPopup),
    REG(OpenPopupOnItemClick),
    REG(BeginPopup),
    REG(BeginPopupModal),
    REG(BeginPopupContextItem),
    REG(BeginPopupContextWindow),
    REG(BeginPopupContextVoid),
    REG(EndPopup),
    REG(IsPopupOpen),
    REG(CloseCurrentPopup),
    REG(LogToTTY),
    REG(LogToFile),
    REG(LogToClipboard),
    REG(LogFinish),
    REG(LogButtons),
    REG(LogText),
    REG(PushClipRect),
    REG(PopClipRect),
    REG(StyleColorsClassic),
    REG(IsItemHovered),
    REG(IsItemActive),
    REG(IsItemClicked),
    REG(IsItemVisible),
    REG(IsAnyItemHovered),
    REG(IsAnyItemActive),
    REG(GetItemRectMin),
    REG(GetItemRectMax),
    REG(GetItemRectSize),
    REG(SetItemAllowOverlap),
    REG(IsWindowFocused),
    REG(IsWindowHovered),
    REG(IsRootWindowFocused),
    REG(IsRootWindowOrAnyChildFocused),
    REG(IsRootWindowOrAnyChildHovered),
    REG(IsAnyWindowHovered),
    REG(IsRectVisible),
    REG(GetTime),
    REG(GetFrameCount),
    REG(GetStyleColorName),
    REG(CalcItemRectClosestPoint),
    REG(CalcTextSize),
    REG(CalcListClipping),
    REG(BeginChildFrame),
    REG(EndChildFrame),
    REG(ColorConvertU32ToFloat4),
    REG(ColorConvertFloat4ToU32),
    REG(ColorConvertRGBtoHSV),
    REG(ColorConvertHSVtoRGB),
    REG(GetKeyIndex),
    REG(IsKeyDown),
    REG(IsKeyPressed),
    REG(IsKeyReleased),
    REG(GetKeyPressedAmount),
    REG(IsMouseDown),
    REG(IsMouseClicked),
    REG(IsMouseDoubleClicked),
    REG(IsMouseReleased),
    REG(IsMouseDragging),
    REG(IsMouseHoveringRect),
    REG(IsMousePosValid),
    REG(GetMousePos),
    REG(GetMousePosOnOpeningCurrentPopup),
    REG(GetMouseDragDelta),
    REG(ResetMouseDragDelta),
    REG(GetMouseCursor),
    REG(SetMouseCursor),
    REG(CaptureKeyboardFromApp),
    REG(CaptureMouseFromApp),
    REG(GetClipboardText),
    REG(SetClipboardText),
    {nullptr, nullptr},
};

} // namespace

extern "C" int luaopen_MoonImGui(lua_State* L)
{
    RegisterTypes(L);
    lua_newtable(L);
    luaL_register(L, nullptr, s_functions);
    return 1;
}
