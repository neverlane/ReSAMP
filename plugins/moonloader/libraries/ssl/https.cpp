// ssl.https: luasec's https.request on curl (schannel), blocking as it was and, like luasec's defaults, not
// verifying the peer
#include "../Libraries.h"

#ifdef _WIN32
// curl.h skips winsock2 under the project's _WINSOCKAPI_
#include <winsock2.h>
#include <ws2tcpip.h>
#endif
#include <curl/curl.h>

#include <ctype.h>
#include <math.h>
#include <string.h>
#include <string>

// luasec's
#define HTTPS_TIMEOUT 60.0
#define HTTPS_MAX_REDIRECTS 5
#define HTTPS_USER_AGENT "LuaSocket 3.1.0"

static size_t OnData(char* data, size_t size, size_t count, void* pUser)
{
    ((std::string*)pUser)->append(data, size * count);
    return size * count;
}

// only the last response's headers stay, a redirect's go
static size_t OnHeader(char* data, size_t size, size_t count, void* pUser)
{
    std::string* pHeaders = (std::string*)pUser;
    if (size * count >= 5 && memcmp(data, "HTTP/", 5) == 0)
        pHeaders->clear();
    pHeaders->append(data, size * count);
    return size * count;
}

// a source's chunks till it gives nil, false and the error if it failed
static bool PumpSource(lua_State* L, int index, std::string& body)
{
    for (;;)
    {
        lua_pushvalue(L, index);
        if (lua_pcall(L, 0, 2, 0) != 0)
            return false;
        if (lua_isnil(L, -2))
        {
            bool bResult = lua_isnil(L, -1);
            if (bResult)
                lua_pop(L, 2);
            else
                lua_remove(L, -2);
            return bResult;
        }
        size_t length;
        const char* chunk = lua_tolstring(L, -2, &length);
        if (chunk)
            body.append(chunk, length);
        lua_pop(L, 2);
    }
}

static std::string FieldString(lua_State* L, int index, const char* name)
{
    lua_getfield(L, index, name);
    size_t length = 0;
    const char* s = lua_isstring(L, -1) ? lua_tolstring(L, -1, &length) : nullptr;
    std::string result = s ? std::string(s, length) : std::string();
    lua_pop(L, 1);
    return result;
}

// the status line and the headers as luasocket gives them: lowercase names, repeats joined by commas
static void PushHeaders(lua_State* L, const std::string& raw, std::string& status)
{
    lua_newtable(L);
    size_t pos = 0;
    bool bFirst = true;
    while (pos < raw.size())
    {
        size_t end = raw.find('\n', pos);
        if (end == std::string::npos)
            end = raw.size();
        std::string line = raw.substr(pos, end - pos);
        pos = end + 1;
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        if (line.empty())
            continue;
        if (bFirst)
        {
            status = line;
            bFirst = false;
            continue;
        }
        size_t colon = line.find(':');
        if (colon == std::string::npos)
            continue;
        std::string name = line.substr(0, colon);
        for (char& c : name)
            c = (char)tolower((unsigned char)c);
        size_t valueStart = line.find_first_not_of(" \t", colon + 1);
        std::string value = valueStart == std::string::npos ? std::string() : line.substr(valueStart);
        lua_getfield(L, -1, name.c_str());
        if (lua_isstring(L, -1))
            value = std::string(lua_tostring(L, -1)) + ", " + value;
        lua_pop(L, 1);
        lua_pushlstring(L, value.data(), value.size());
        lua_setfield(L, -2, name.c_str());
    }
}

// the generic form takes a table (url, method, headers, source, sink, redirect, proxy) and gives 1, the code, the
// headers and the status; the simple one a url and maybe a body to post and gives the body first. nil and the error
// if it failed
static int httpsRequest(lua_State* L)
{
    bool bGeneric = lua_istable(L, 1);
    std::string url, method = "GET", body, proxy;
    bool bRedirect = true, bBody = false;
    struct curl_slist* pHeaders = nullptr;
    if (bGeneric)
    {
        url = FieldString(L, 1, "url");
        if (url.empty())
            luaL_argerror(L, 1, "invalid url");
        std::string m = FieldString(L, 1, "method");
        if (!m.empty())
            method = m;
        proxy = FieldString(L, 1, "proxy");
        lua_getfield(L, 1, "redirect");
        bRedirect = !(lua_isboolean(L, -1) && !lua_toboolean(L, -1));
        lua_pop(L, 1);
        lua_getfield(L, 1, "source");
        if (lua_isfunction(L, -1))
        {
            if (!PumpSource(L, lua_gettop(L), body))
            {
                lua_pushnil(L);
                lua_insert(L, -2);
                return 2;
            }
            bBody = !body.empty() || (method != "GET" && method != "HEAD");
        }
        lua_pop(L, 1);
        lua_getfield(L, 1, "headers");
        if (lua_istable(L, -1))
        {
            lua_pushnil(L);
            while (lua_next(L, -2))
            {
                if (lua_type(L, -2) == LUA_TSTRING && lua_isstring(L, -1))
                {
                    std::string header = std::string(lua_tostring(L, -2)) + ": " + lua_tostring(L, -1);
                    pHeaders = curl_slist_append(pHeaders, header.c_str());
                }
                lua_pop(L, 1);
            }
        }
        lua_pop(L, 1);
    }
    else
    {
        url = luaL_checkstring(L, 1);
        if (!lua_isnoneornil(L, 2))
        {
            size_t length;
            const char* s = luaL_checklstring(L, 2, &length);
            body.assign(s, length);
            method = "POST";
            bBody = true;
            pHeaders = curl_slist_append(pHeaders, "Content-Type: application/x-www-form-urlencoded");
        }
    }
    // curl's own wait for a 100 isn't luasocket's
    pHeaders = curl_slist_append(pHeaders, "Expect:");

    lua_getfield(L, lua_upvalueindex(1), "TIMEOUT");
    double timeout = lua_isnumber(L, -1) ? lua_tonumber(L, -1) : HTTPS_TIMEOUT;
    lua_pop(L, 1);

    std::string response, headers;
    CURL* pCurl = curl_easy_init();
    curl_easy_setopt(pCurl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(pCurl, CURLOPT_USERAGENT, HTTPS_USER_AGENT);
    curl_easy_setopt(pCurl, CURLOPT_HTTPHEADER, pHeaders);
    curl_easy_setopt(pCurl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(pCurl, CURLOPT_SSL_VERIFYPEER, 0L);
    curl_easy_setopt(pCurl, CURLOPT_SSL_VERIFYHOST, 0L);
    curl_easy_setopt(pCurl, CURLOPT_FOLLOWLOCATION, bRedirect ? 1L : 0L);
    curl_easy_setopt(pCurl, CURLOPT_MAXREDIRS, (long)HTTPS_MAX_REDIRECTS);
    // luasocket's timeout is per operation: the connection and then any stall
    if (timeout > 0)
    {
        curl_easy_setopt(pCurl, CURLOPT_CONNECTTIMEOUT_MS, (long)(timeout * 1000));
        curl_easy_setopt(pCurl, CURLOPT_LOW_SPEED_LIMIT, 1L);
        curl_easy_setopt(pCurl, CURLOPT_LOW_SPEED_TIME, (long)ceil(timeout));
    }
    if (!proxy.empty())
        curl_easy_setopt(pCurl, CURLOPT_PROXY, proxy.c_str());
    if (method == "HEAD")
        curl_easy_setopt(pCurl, CURLOPT_NOBODY, 1L);
    else if (method != "GET" || bBody)
        curl_easy_setopt(pCurl, CURLOPT_CUSTOMREQUEST, method.c_str());
    if (bBody)
    {
        curl_easy_setopt(pCurl, CURLOPT_POSTFIELDSIZE_LARGE, (curl_off_t)body.size());
        curl_easy_setopt(pCurl, CURLOPT_POSTFIELDS, body.data());
    }
    curl_easy_setopt(pCurl, CURLOPT_WRITEFUNCTION, OnData);
    curl_easy_setopt(pCurl, CURLOPT_WRITEDATA, &response);
    curl_easy_setopt(pCurl, CURLOPT_HEADERFUNCTION, OnHeader);
    curl_easy_setopt(pCurl, CURLOPT_HEADERDATA, &headers);
    CURLcode result = curl_easy_perform(pCurl);
    long code = 0;
    curl_easy_getinfo(pCurl, CURLINFO_RESPONSE_CODE, &code);
    curl_easy_cleanup(pCurl);
    curl_slist_free_all(pHeaders);

    if (result != CURLE_OK)
    {
        lua_pushnil(L);
        lua_pushstring(L, result == CURLE_OPERATION_TIMEDOUT ? "timeout" : curl_easy_strerror(result));
        return 2;
    }
    if (bGeneric)
    {
        lua_getfield(L, 1, "sink");
        if (lua_isfunction(L, -1))
        {
            int sink = lua_gettop(L);
            if (!response.empty())
            {
                lua_pushvalue(L, sink);
                lua_pushlstring(L, response.data(), response.size());
                if (lua_pcall(L, 1, 0, 0) != 0)
                {
                    lua_pushnil(L);
                    lua_insert(L, -2);
                    return 2;
                }
            }
            lua_pushvalue(L, sink);
            lua_pushnil(L);
            if (lua_pcall(L, 1, 0, 0) != 0)
            {
                lua_pushnil(L);
                lua_insert(L, -2);
                return 2;
            }
        }
        lua_pop(L, 1);
        lua_pushinteger(L, 1);
    }
    else
        lua_pushlstring(L, response.data(), response.size());
    lua_pushinteger(L, code);
    std::string status;
    PushHeaders(L, headers, status);
    lua_pushlstring(L, status.data(), status.size());
    return 4;
}

int luaopen_ssl_https(lua_State* L)
{
    lua_newtable(L);
    lua_pushnumber(L, HTTPS_TIMEOUT);
    lua_setfield(L, -2, "TIMEOUT");
    lua_pushvalue(L, -1);
    lua_pushcclosure(L, httpsRequest, 1);
    lua_setfield(L, -2, "request");
    return 1;
}
