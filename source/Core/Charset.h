// text between charsets: iconv's conversions, utf-8 and wide text
#pragma once

#include <stdint.h>

#include <stddef.h>

// the client's ui keeps its text in utf-8; servers send and expect bytes in their own charset, converted where the
// strings cross the network. Charsets are iconv names

// the charset of the servers' strings, the extra settings', the system's by default
const char* GetServerCharset();
// NULL for the system's; false when iconv doesn't know it, the charset stays as it was
bool SetServerCharset(const char* charset);
// converts a terminated string between charsets; what the target can't represent and invalid input become '?'.
// Returns the length written, out is always terminated when outSize > 0 and never ends in a cut character
size_t ConvertCharset(const char* fromCharset, const char* toCharset, const char* text, char* out, size_t outSize);
// the server's charset to utf-8 and back, same contract
size_t ServerToUtf8(const char* text, char* out, size_t outSize);
size_t Utf8ToServer(const char* text, char* out, size_t outSize);
// the most bytes one character takes in utf-8; a buffer for n characters of server text takes n * this + 1
#define UTF8_MAX_CHAR 4
// the bytes of text's first character, a broken one ends where it breaks; 0 at the end
size_t Utf8CharLength(const char* text);
// the length of utf-8 text in characters
size_t Utf8Length(const char* text);
// copies at most maxChars characters, never cutting one; out is always terminated when outSize > 0. Returns the
// length written in bytes
size_t Utf8Copy(char* out, size_t outSize, const char* text, size_t maxChars);
// whether iconv knows charset
bool CharsetExists(const char* charset);

// code points

// the next one of utf-8 text before end, a malformed sequence gives U+FFFD
uint32_t Utf8Decode(const char*& text, const char* end);
// writes up to UTF8_MAX_CHAR bytes, returns the count
int Utf8Encode(uint32_t codepoint, char* out);
// the same for wchar_t text: utf-16 where wchar_t is 16 bits, utf-32 elsewhere; up to 2 units
uint32_t WideDecode(const wchar_t*& text, const wchar_t* end);
int WideEncode(uint32_t codepoint, wchar_t* out);

// terminated strings, sizes in units of the output; invalid input becomes U+FFFD. What doesn't fit is cut at a whole
// character. Returns the length written, out is always terminated when outSize > 0
size_t Utf8ToWide(const char* text, wchar_t* out, size_t outSize);
size_t WideToUtf8(const wchar_t* text, char* out, size_t outSize);
