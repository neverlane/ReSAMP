// what we add to the standard library
#pragma once

#include "_crt_extensions.h"

#include <string>

inline std::string ToLower(std::string text)
{
    for (char& c : text)
        c = (char)AsciiToLower((unsigned char)c);
    return text;
}
inline std::string ToUpper(std::string text)
{
    for (char& c : text)
        c = (char)AsciiToUpper((unsigned char)c);
    return text;
}

inline bool EqualNoCase(const std::string& a, const std::string& b)
{
    return a.size() == b.size() && StrNICmp(a.c_str(), b.c_str(), a.size()) == 0;
}
