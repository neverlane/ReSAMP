#include "Charset.h"

#include "Platform/platform.h"
#include "_crt_extensions.h"

#include <atomic>
#include <iconv.h>
#include <mutex>

#include <errno.h>
#include <set>
#include <stdio.h>
#include <string.h>
#include <string>
#include <wchar.h>

bool CharsetExists(const char* charset)
{
    iconv_t cd = iconv_open("UTF-8", charset);
    if (cd == (iconv_t)-1)
        return false;
    iconv_close(cd);
    return true;
}

#define MAX_CHARSET_NAME 64

// null for the system's. the network's thread reads it, the names stay where they are
static std::atomic<const char*> s_pServerCharset;
static std::set<std::string> s_serverCharsets;

const char* GetServerCharset()
{
    const char* pCharset = s_pServerCharset;
    return pCharset ? pCharset : GetSystemCharset();
}

bool SetServerCharset(const char* charset)
{
    if (!charset || !*charset)
    {
        s_pServerCharset = nullptr;
        return true;
    }
    if (strlen(charset) >= MAX_CHARSET_NAME || !CharsetExists(charset))
        return false;
    s_pServerCharset = s_serverCharsets.insert(charset).first->c_str();
    return true;
}

// one iconv descriptor per direction, opened on first use; the oldest goes when a new one needs its place
struct Converter
{
    char from[MAX_CHARSET_NAME];
    char to[MAX_CHARSET_NAME];
    iconv_t cd;
};

static Converter s_converters[8];
static int s_converterCount;
static int s_nextConverter;
static std::mutex s_converterMutex;

static iconv_t GetConverter(const char* from, const char* to)
{
    for (int i = 0; i < s_converterCount; i++)
    {
        if (strcmp(s_converters[i].from, from) == 0 && strcmp(s_converters[i].to, to) == 0)
            return s_converters[i].cd;
    }
    if (strlen(from) >= MAX_CHARSET_NAME || strlen(to) >= MAX_CHARSET_NAME)
        return (iconv_t)-1;

    const int maxConverters = sizeof(s_converters) / sizeof(s_converters[0]);
    Converter& converter = s_converters[s_nextConverter];
    s_nextConverter = (s_nextConverter + 1) % maxConverters;
    if (s_converterCount < maxConverters)
        s_converterCount++;
    else if (converter.cd != (iconv_t)-1)
        iconv_close(converter.cd);
    StrCopy(converter.from, from);
    StrCopy(converter.to, to);
    converter.cd = iconv_open(to, from);
    return converter.cd;
}

// the length of the character at text, for skipping one the converter refuses
static size_t InputCharLength(bool utf8, const char* text, size_t left)
{
    size_t length = 1;
    if (utf8)
    {
        unsigned char lead = (unsigned char)text[0];
        if (lead >= 0xF0)
            length = 4;
        else if (lead >= 0xE0)
            length = 3;
        else if (lead >= 0xC0)
            length = 2;
        // a broken sequence ends at the first byte that doesn't continue it
        for (size_t i = 1; i < length; i++)
        {
            if (i >= left || ((unsigned char)text[i] & 0xC0) != 0x80)
                return i;
        }
    }
    return length < left ? length : left;
}

size_t ConvertCharset(const char* fromCharset, const char* toCharset, const char* text, char* out, size_t outSize)
{
    if (outSize == 0)
        return 0;
    out[0] = '\0';
    if (!text || !*text)
        return 0;

    std::lock_guard<std::mutex> lock(s_converterMutex);
    iconv_t cd = GetConverter(fromCharset, toCharset);
    bool utf8 = StrICmp(fromCharset, "UTF-8") == 0;
    char* input = (char*)text;
    size_t inputLeft = strlen(text);
    char* output = out;
    size_t outputLeft = outSize - 1;

    if (cd == (iconv_t)-1)
    {
        // no such charset: ascii passes, the rest is unknown
        while (inputLeft && outputLeft)
        {
            size_t length = InputCharLength(utf8, input, inputLeft);
            *output++ = (unsigned char)*input < 0x80 ? *input : '?';
            outputLeft--;
            input += length;
            inputLeft -= length;
        }
        *output = '\0';
        return (size_t)(output - out);
    }

    iconv(cd, NULL, NULL, NULL, NULL);
    while (inputLeft)
    {
        if (iconv(cd, &input, &inputLeft, &output, &outputLeft) != (size_t)-1)
            break;
        // E2BIG: out is full, iconv stopped on a whole character
        if (errno != EILSEQ && errno != EINVAL)
            break;
        // characters the other side can't represent become '?' (sa-mp passed the bytes through)
        size_t length = InputCharLength(utf8, input, inputLeft);
        input += length;
        inputLeft -= length;
        if (!outputLeft)
            break;
        *output++ = '?';
        outputLeft--;
    }
    // stateful charsets return to their initial state
    iconv(cd, NULL, NULL, &output, &outputLeft);
    *output = '\0';
    return (size_t)(output - out);
}

size_t ServerToUtf8(const char* text, char* out, size_t outSize)
{
    return ConvertCharset(GetServerCharset(), "UTF-8", text, out, outSize);
}

size_t Utf8ToServer(const char* text, char* out, size_t outSize)
{
    return ConvertCharset("UTF-8", GetServerCharset(), text, out, outSize);
}

size_t SystemToUtf8(const char* text, char* out, size_t outSize)
{
    const char* end = text;
    while (end && *end && (unsigned char)*end < 0x80)
        end++;
    if (end && *end)
        return ConvertCharset(GetSystemCharset(), "UTF-8", text, out, outSize);
    if (outSize == 0)
        return 0;
    snprintf(out, outSize, "%s", text ? text : "");
    return strlen(out);
}

size_t Utf8CharLength(const char* text)
{
    // the terminator doesn't continue a character, so the length left isn't needed
    return *text ? InputCharLength(true, text, UTF8_MAX_CHAR) : 0;
}

size_t Utf8Length(const char* text)
{
    size_t length = 0;
    size_t left = text ? strlen(text) : 0;

    while (left > 0)
    {
        size_t step = InputCharLength(true, text, left);
        text += step;
        left -= step;
        length++;
    }
    return length;
}

size_t Utf8Copy(char* out, size_t outSize, const char* text, size_t maxChars)
{
    size_t length = 0;
    size_t left = text ? strlen(text) : 0;

    if (outSize == 0)
        return 0;
    while (left > 0 && maxChars > 0)
    {
        size_t step = InputCharLength(true, text, left);
        if (length + step + 1 > outSize)
            break;
        memcpy(out + length, text, step);
        length += step;
        text += step;
        left -= step;
        maxChars--;
    }
    out[length] = '\0';
    return length;
}

uint32_t Utf8Decode(const char*& text, const char* end)
{
    const uint8_t* p = (const uint8_t*)text;
    uint32_t c = *p++;
    int extra;
    uint32_t minimum;
    if (c < 0x80)
    {
        text = (const char*)p;
        return c;
    }
    if (c >= 0xc2 && c <= 0xdf)
    {
        extra = 1;
        c &= 0x1f;
        minimum = 0x80;
    }
    else if (c >= 0xe0 && c <= 0xef)
    {
        extra = 2;
        c &= 0x0f;
        minimum = 0x800;
    }
    else if (c >= 0xf0 && c <= 0xf4)
    {
        extra = 3;
        c &= 0x07;
        minimum = 0x10000;
    }
    else
    {
        text = (const char*)p;
        return 0xfffd;
    }
    for (int i = 0; i < extra; i++)
    {
        if ((const char*)p >= end || (*p & 0xc0) != 0x80)
        {
            text = (const char*)p;
            return 0xfffd;
        }
        c = (c << 6) | (*p++ & 0x3f);
    }
    text = (const char*)p;
    if (c < minimum || c > 0x10ffff || (c >= 0xd800 && c <= 0xdfff))
        return 0xfffd;
    return c;
}

int Utf8Encode(uint32_t codepoint, char* out)
{
    if (codepoint > 0x10ffff || (codepoint >= 0xd800 && codepoint <= 0xdfff))
        codepoint = 0xfffd;
    if (codepoint < 0x80)
    {
        out[0] = (char)codepoint;
        return 1;
    }
    if (codepoint < 0x800)
    {
        out[0] = (char)(0xc0 | (codepoint >> 6));
        out[1] = (char)(0x80 | (codepoint & 0x3f));
        return 2;
    }
    if (codepoint < 0x10000)
    {
        out[0] = (char)(0xe0 | (codepoint >> 12));
        out[1] = (char)(0x80 | ((codepoint >> 6) & 0x3f));
        out[2] = (char)(0x80 | (codepoint & 0x3f));
        return 3;
    }
    out[0] = (char)(0xf0 | (codepoint >> 18));
    out[1] = (char)(0x80 | ((codepoint >> 12) & 0x3f));
    out[2] = (char)(0x80 | ((codepoint >> 6) & 0x3f));
    out[3] = (char)(0x80 | (codepoint & 0x3f));
    return 4;
}

uint32_t WideDecode(const wchar_t*& text, const wchar_t* end)
{
    uint32_t c = (uint32_t)*text++;
    if constexpr (sizeof(wchar_t) == 2)
    {
        c &= 0xffff;
        if (c >= 0xd800 && c <= 0xdbff && text < end && ((uint32_t)*text & 0xfc00) == 0xdc00)
            c = 0x10000 + ((c - 0xd800) << 10) + (((uint32_t)*text++ & 0xffff) - 0xdc00);
        else if (c >= 0xd800 && c <= 0xdfff)
            c = 0xfffd;
    }
    else if (c > 0x10ffff || (c >= 0xd800 && c <= 0xdfff))
        c = 0xfffd;
    return c;
}

int WideEncode(uint32_t codepoint, wchar_t* out)
{
    if (codepoint > 0x10ffff || (codepoint >= 0xd800 && codepoint <= 0xdfff))
        codepoint = 0xfffd;
    if (sizeof(wchar_t) == 2 && codepoint >= 0x10000)
    {
        codepoint -= 0x10000;
        out[0] = (wchar_t)(0xd800 + (codepoint >> 10));
        out[1] = (wchar_t)(0xdc00 + (codepoint & 0x3ff));
        return 2;
    }
    out[0] = (wchar_t)codepoint;
    return 1;
}

size_t Utf8ToWide(const char* text, wchar_t* out, size_t outSize)
{
    if (outSize == 0)
        return 0;
    size_t length = 0;
    for (const char* end = text + strlen(text); text < end;)
    {
        wchar_t units[2];
        size_t count = (size_t)WideEncode(Utf8Decode(text, end), units);
        if (length + count >= outSize)
            break;
        memcpy(out + length, units, count * sizeof(wchar_t));
        length += count;
    }
    out[length] = L'\0';
    return length;
}

size_t WideToUtf8(const wchar_t* text, char* out, size_t outSize)
{
    if (outSize == 0)
        return 0;
    size_t length = 0;
    for (const wchar_t* end = text + wcslen(text); text < end;)
    {
        char bytes[UTF8_MAX_CHAR];
        size_t count = (size_t)Utf8Encode(WideDecode(text, end), bytes);
        if (length + count >= outSize)
            break;
        memcpy(out + length, bytes, count);
        length += count;
    }
    out[length] = '\0';
    return length;
}
