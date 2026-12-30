// an ini file (the console's, mod loader's), kept line by line so writing one back keeps its
// comments, order and spacing. Sections and keys match in any case; a key's value ends at a ';' or '#'
// comment, and a key can be a line of its own without '=' (IgnoreMods' "_ignore")
#pragma once

#include "_types.h"

#include <string>
#include <utility>
#include <vector>

class CIniFile
{
public:
    typedef std::vector<std::pair<std::string, std::string>> KeyList;

    bool Load(const char* pPath);            // false if the file can't be read, leaving the ini empty
    bool Save(const char* pPath) const;

    const std::string* Get(const char* pSection, const char* pKey) const;            // the value of a section's first such key, NULL if there's none
    // the number the value starts with, false if there's none: value stays as it was, the default
    bool Get(const char* pSection, const char* pKey, int32& value) const;
    bool Get(const char* pSection, const char* pKey, float& value) const;
    void GetKeys(const char* pSection, KeyList& keys) const;            // a section's keys and values in order, those of every section of that name
    void GetSections(std::vector<std::string>& sections) const;

    // the first such key gets the value, else "key = value" goes at the end of the section (made if there's none)
    void Set(const char* pSection, const char* pKey, const char* pValue);
    void Set(const char* pSection, const char* pKey, int32 value);
    void Set(const char* pSection, const char* pKey, float value, int32 decimals = 2);
    void AddKey(const char* pSection, const char* pKey);            // a line of the key alone, at the end of the section, if it doesn't have the key
    void Remove(const char* pSection, const char* pKey);            // takes out the section's lines of that key

private:
    enum eLineType
    {
        LINE_OTHER,            // blank, a comment or what doesn't parse
        LINE_SECTION,
        LINE_KEY,
    };

    struct Line
    {
        std::string text;
        eLineType type;
        std::string name;
        std::string value;
        size_t valueStart;            // where the value is in text, for a key with '='
        size_t valueEnd;
        bool hasValue;
    };

    static void ParseLine(Line& line);
    // the section's lines: its header's index and the index past its last line, false if there's none
    bool FindSection(const char* pSection, size_t& header, size_t& end) const;
    void AddLine(const char* pSection, const std::string& text);

    std::vector<Line> m_aLines;
    bool m_bBom = false;
    const char* m_pNewLine = "\r\n";
};
