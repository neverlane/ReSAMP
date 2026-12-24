// encodeJson and decodeJson, by lua-cjson's rules as moonloader's are: null is a null light userdata, an empty table is
// an object, arrays may have holes up to twice their items, '/' is escaped
#include "LuaNatives.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <string>

static const int JSON_MAX_DEPTH = 1000;
static const int JSON_SPARSE_SAFE = 10;
static const int JSON_SPARSE_RATIO = 2;

// encoding

// the array's length, 0 for an empty table, -1 if it's an object
static int JsonArrayLength(lua_State* L, int index)
{
    int max = 0;
    int items = 0;

    lua_pushnil(L);
    while (lua_next(L, index))
    {
        lua_pop(L, 1);
        if (lua_type(L, -1) != LUA_TNUMBER)
        {
            lua_pop(L, 1);
            return -1;
        }
        lua_Number key = lua_tonumber(L, -1);
        if (key < 1 || floor(key) != key || key > INT32_MAX)
        {
            lua_pop(L, 1);
            return -1;
        }
        if (key > max)
            max = (int)key;
        items++;
    }

    if (max > JSON_SPARSE_SAFE && max > items * JSON_SPARSE_RATIO)
        luaL_error(L, "Cannot serialise table: excessively sparse array");
    return max;
}

static void JsonEncodeString(std::string& out, const char* text, size_t length)
{
    static const char hex[] = "0123456789abcdef";

    out += '"';
    for (size_t i = 0; i < length; i++)
    {
        unsigned char c = (unsigned char)text[i];
        switch (c)
        {
            case '"':
                out += "\\\"";
                break;
            case '\\':
                out += "\\\\";
                break;
            case '/':
                out += "\\/";
                break;
            case '\b':
                out += "\\b";
                break;
            case '\f':
                out += "\\f";
                break;
            case '\n':
                out += "\\n";
                break;
            case '\r':
                out += "\\r";
                break;
            case '\t':
                out += "\\t";
                break;
            default:
                if (c < 0x20 || c == 0x7f)
                {
                    out += "\\u00";
                    out += hex[c >> 4];
                    out += hex[c & 15];
                }
                else
                    out += (char)c;
                break;
        }
    }
    out += '"';
}

static void JsonEncodeNumber(lua_State* L, std::string& out, lua_Number number)
{
    char buffer[32];

    if (isnan(number) || isinf(number))
        luaL_error(L, "Cannot serialise number: must not be NaN or Infinity");
    snprintf(buffer, sizeof(buffer), "%.14g", number);
    out += buffer;
}

static void JsonEncodeValue(lua_State* L, std::string& out, int depth)
{
    switch (lua_type(L, -1))
    {
        case LUA_TSTRING:
        {
            size_t length;
            const char* text = lua_tolstring(L, -1, &length);
            JsonEncodeString(out, text, length);
            break;
        }
        case LUA_TNUMBER:
            JsonEncodeNumber(L, out, lua_tonumber(L, -1));
            break;
        case LUA_TBOOLEAN:
            out += lua_toboolean(L, -1) ? "true" : "false";
            break;
        case LUA_TNIL:
            out += "null";
            break;
        case LUA_TLIGHTUSERDATA:
            if (lua_touserdata(L, -1) == NULL)
            {
                out += "null";
                break;
            }
            luaL_error(L, "Cannot serialise %s: type not supported", luaL_typename(L, -1));
            break;
        case LUA_TTABLE:
        {
            if (++depth > JSON_MAX_DEPTH)
                luaL_error(L, "Cannot serialise, excessive nesting (%d)", depth);
            luaL_checkstack(L, 3, "json nesting");
            int table = lua_gettop(L);
            int length = JsonArrayLength(L, table);
            if (length > 0)
            {
                out += '[';
                for (int i = 1; i <= length; i++)
                {
                    if (i > 1)
                        out += ',';
                    lua_rawgeti(L, table, i);
                    JsonEncodeValue(L, out, depth);
                    lua_pop(L, 1);
                }
                out += ']';
                break;
            }

            out += '{';
            bool first = true;
            lua_pushnil(L);
            while (lua_next(L, table))
            {
                if (!first)
                    out += ',';
                first = false;
                if (lua_type(L, -2) == LUA_TSTRING)
                {
                    size_t keyLength;
                    const char* key = lua_tolstring(L, -2, &keyLength);
                    JsonEncodeString(out, key, keyLength);
                }
                else if (lua_type(L, -2) == LUA_TNUMBER)
                {
                    out += '"';
                    JsonEncodeNumber(L, out, lua_tonumber(L, -2));
                    out += '"';
                }
                else
                    luaL_error(L, "Cannot serialise %s: table key must be a number or string", luaL_typename(L, -2));
                out += ':';
                JsonEncodeValue(L, out, depth);
                lua_pop(L, 1);
            }
            out += '}';
            break;
        }
        default:
            luaL_error(L, "Cannot serialise %s: type not supported", luaL_typename(L, -1));
            break;
    }
}

// string json = encodeJson(table data)
static int lua_encodeJson(lua_State* L)
{
    std::string out;

    luaL_checkany(L, 1);
    lua_settop(L, 1);
    JsonEncodeValue(L, out, 0);
    lua_pushlstring(L, out.data(), out.size());
    return 1;
}

// decoding

struct JsonParser
{
    lua_State* L;
    const char* p;
    const char* start;
    const char* end;
};

static void JsonError(JsonParser& parser, const char* what)
{
    luaL_error(parser.L, "Expected %s but found invalid token at character %d", what, (int)(parser.p - parser.start) + 1);
}

static void JsonSkipSpace(JsonParser& parser)
{
    while (parser.p < parser.end && (*parser.p == ' ' || *parser.p == '\t' || *parser.p == '\n' || *parser.p == '\r'))
        parser.p++;
}

static int JsonHexDigit(char c)
{
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    return -1;
}

static bool JsonReadHex4(JsonParser& parser, unsigned int* code)
{
    if (parser.end - parser.p < 4)
        return false;
    *code = 0;
    for (int i = 0; i < 4; i++)
    {
        int digit = JsonHexDigit(parser.p[i]);
        if (digit < 0)
            return false;
        *code = *code << 4 | digit;
    }
    parser.p += 4;
    return true;
}

static void JsonAppendUtf8(std::string& out, unsigned int code)
{
    if (code < 0x80)
        out += (char)code;
    else if (code < 0x800)
    {
        out += (char)(0xc0 | code >> 6);
        out += (char)(0x80 | (code & 0x3f));
    }
    else if (code < 0x10000)
    {
        out += (char)(0xe0 | code >> 12);
        out += (char)(0x80 | (code >> 6 & 0x3f));
        out += (char)(0x80 | (code & 0x3f));
    }
    else
    {
        out += (char)(0xf0 | code >> 18);
        out += (char)(0x80 | (code >> 12 & 0x3f));
        out += (char)(0x80 | (code >> 6 & 0x3f));
        out += (char)(0x80 | (code & 0x3f));
    }
}

static void JsonParseString(JsonParser& parser)
{
    std::string out;

    parser.p++;
    while (true)
    {
        if (parser.p >= parser.end)
            luaL_error(parser.L, "Expected string but found unexpected end of string at character %d", (int)(parser.p - parser.start) + 1);
        char c = *parser.p++;
        if (c == '"')
            break;
        if (c != '\\')
        {
            out += c;
            continue;
        }
        if (parser.p >= parser.end)
            JsonError(parser, "string");
        c = *parser.p++;
        switch (c)
        {
            case '"':
                out += '"';
                break;
            case '\\':
                out += '\\';
                break;
            case '/':
                out += '/';
                break;
            case 'b':
                out += '\b';
                break;
            case 'f':
                out += '\f';
                break;
            case 'n':
                out += '\n';
                break;
            case 'r':
                out += '\r';
                break;
            case 't':
                out += '\t';
                break;
            case 'u':
            {
                unsigned int code;
                if (!JsonReadHex4(parser, &code))
                    JsonError(parser, "string (invalid unicode escape code)");
                // a surrogate pair is one code point
                if (code >= 0xd800 && code < 0xdc00)
                {
                    unsigned int low;
                    if (parser.end - parser.p < 2 || parser.p[0] != '\\' || parser.p[1] != 'u')
                        JsonError(parser, "string (invalid unicode escape code)");
                    parser.p += 2;
                    if (!JsonReadHex4(parser, &low) || low < 0xdc00 || low > 0xdfff)
                        JsonError(parser, "string (invalid unicode escape code)");
                    code = 0x10000 + ((code - 0xd800) << 10) + (low - 0xdc00);
                }
                else if (code >= 0xdc00 && code <= 0xdfff)
                    JsonError(parser, "string (invalid unicode escape code)");
                JsonAppendUtf8(out, code);
                break;
            }
            default:
                JsonError(parser, "string (invalid escape code)");
                break;
        }
    }
    lua_pushlstring(parser.L, out.data(), out.size());
}

static bool JsonMatch(JsonParser& parser, const char* word)
{
    size_t length = strlen(word);
    if ((size_t)(parser.end - parser.p) < length || memcmp(parser.p, word, length) != 0)
        return false;
    parser.p += length;
    return true;
}

static void JsonParseValue(JsonParser& parser, int depth)
{
    lua_State* L = parser.L;

    JsonSkipSpace(parser);
    if (parser.p >= parser.end)
        JsonError(parser, "value");

    switch (*parser.p)
    {
        case '{':
        {
            if (++depth > JSON_MAX_DEPTH)
                luaL_error(L, "Found too many nested data structures (%d) at character %d", depth, (int)(parser.p - parser.start) + 1);
            luaL_checkstack(L, 3, "json nesting");
            parser.p++;
            lua_newtable(L);
            JsonSkipSpace(parser);
            if (parser.p < parser.end && *parser.p == '}')
            {
                parser.p++;
                return;
            }
            while (true)
            {
                JsonSkipSpace(parser);
                if (parser.p >= parser.end || *parser.p != '"')
                    JsonError(parser, "object key string");
                JsonParseString(parser);
                JsonSkipSpace(parser);
                if (parser.p >= parser.end || *parser.p != ':')
                    JsonError(parser, "colon");
                parser.p++;
                JsonParseValue(parser, depth);
                lua_rawset(L, -3);
                JsonSkipSpace(parser);
                if (parser.p < parser.end && *parser.p == ',')
                {
                    parser.p++;
                    continue;
                }
                if (parser.p < parser.end && *parser.p == '}')
                {
                    parser.p++;
                    return;
                }
                JsonError(parser, "comma or object end");
            }
        }
        case '[':
        {
            if (++depth > JSON_MAX_DEPTH)
                luaL_error(L, "Found too many nested data structures (%d) at character %d", depth, (int)(parser.p - parser.start) + 1);
            luaL_checkstack(L, 3, "json nesting");
            parser.p++;
            lua_newtable(L);
            JsonSkipSpace(parser);
            if (parser.p < parser.end && *parser.p == ']')
            {
                parser.p++;
                return;
            }
            for (int i = 1;; i++)
            {
                JsonParseValue(parser, depth);
                lua_rawseti(L, -2, i);
                JsonSkipSpace(parser);
                if (parser.p < parser.end && *parser.p == ',')
                {
                    parser.p++;
                    continue;
                }
                if (parser.p < parser.end && *parser.p == ']')
                {
                    parser.p++;
                    return;
                }
                JsonError(parser, "comma or array end");
            }
        }
        case '"':
            JsonParseString(parser);
            return;
        default:
            break;
    }

    if (JsonMatch(parser, "true"))
        lua_pushboolean(L, 1);
    else if (JsonMatch(parser, "false"))
        lua_pushboolean(L, 0);
    else if (JsonMatch(parser, "null"))
        lua_pushlightuserdata(L, NULL);
    else
    {
        // json's number grammar, then strtod over it
        const char* begin = parser.p;
        const char* q = parser.p;
        if (q < parser.end && *q == '-')
            q++;
        if (q >= parser.end || *q < '0' || *q > '9')
            JsonError(parser, "value");
        while (q < parser.end && ((*q >= '0' && *q <= '9') || *q == '.' || *q == 'e' || *q == 'E' || *q == '+' || *q == '-'))
            q++;
        std::string number(begin, q);
        char* numberEnd;
        double value = strtod(number.c_str(), &numberEnd);
        if (numberEnd != number.c_str() + number.size())
            JsonError(parser, "value");
        parser.p = q;
        lua_pushnumber(L, value);
    }
}

// table data = decodeJson(string json)
static int lua_decodeJson(lua_State* L)
{
    size_t length;
    JsonParser parser;

    parser.L = L;
    parser.start = luaL_checklstring(L, 1, &length);
    parser.p = parser.start;
    parser.end = parser.start + length;

    lua_settop(L, 1);
    JsonParseValue(parser, 0);
    JsonSkipSpace(parser);
    if (parser.p != parser.end)
        JsonError(parser, "the end");
    return 1;
}

void RegisterJsonNatives(lua_State* L)
{
    lua_register(L, "encodeJson", lua_encodeJson);
    lua_register(L, "decodeJson", lua_decodeJson);
    // json's null, cjson.null
    lua_pushlightuserdata(L, NULL);
    lua_setglobal(L, "null");
}
