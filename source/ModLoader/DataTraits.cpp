#include "DataTraits.h"

#include <regex>

#include <algorithm>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void CDataStore::Add(CDataEntry&& entry)
{
    if (m_index.find(entry.key) != m_index.end())
        return;
    m_index.emplace(entry.key, m_aEntries.size());
    m_aEntries.push_back(std::move(entry));
}

void CDataStore::Set(CDataEntry&& entry)
{
    auto it = m_index.find(entry.key);
    if (it != m_index.end())
    {
        m_aEntries[it->second] = std::move(entry);
        return;
    }
    m_index.emplace(entry.key, m_aEntries.size());
    m_aEntries.push_back(std::move(entry));
}

void CDataStore::Remove(const std::string& key)
{
    auto it = m_index.find(key);
    if (it == m_index.end())
        return;
    m_aEntries.erase(m_aEntries.begin() + it->second);
    Reindex();
}

const CDataEntry* CDataStore::Find(const std::string& key) const
{
    auto it = m_index.find(key);
    return it != m_index.end() ? &m_aEntries[it->second] : nullptr;
}

void CDataStore::Reindex()
{
    m_index.clear();
    for (size_t i = 0; i < m_aEntries.size(); i++)
        m_index.emplace(m_aEntries[i].key, i);
}

std::string& TrimDataLine(std::string& line)
{
    bool trimFront = true;
    size_t trimBack = std::string::npos;

    for (size_t pos = 0; pos < line.length(); pos++)
    {
        unsigned char c = line[pos];
        if (c <= ' ' || c == ',')
        {
            if (trimBack == std::string::npos)
                trimBack = pos;
            line[pos] = ' ';
        }
        else if (c == '#' || c == ';')
        {
            if (trimBack == std::string::npos)
                trimBack = pos;
            line.erase(pos);
            break;
        }
        else
        {
            trimBack = std::string::npos;
            if (trimFront)
            {
                trimFront = false;
                line.erase(0, pos);
                pos = 0;
            }
        }
    }

    if (trimFront)
        line.clear();
    else if (trimBack != std::string::npos)
        line.erase(trimBack);
    return line;
}

void SplitDataTokens(const std::string& line, std::vector<std::string>& tokens)
{
    tokens.clear();
    size_t pos = 0;
    while (pos < line.length())
    {
        while (pos < line.length() && line[pos] == ' ')
            pos++;
        size_t start = pos;
        while (pos < line.length() && line[pos] != ' ')
            pos++;
        if (pos > start)
            tokens.emplace_back(line, start, pos - start);
    }
}

std::string LowerDataString(std::string string)
{
    for (char& c : string)
    {
        if (c >= 'A' && c <= 'Z')
            c = c - 'A' + 'a';
    }
    return string;
}

std::string NormaliseDataPath(std::string path)
{
    path = LowerDataString(std::move(path));
    std::replace(path.begin(), path.end(), '/', '\\');
    return path;
}

static bool IsDataInteger(const std::string& token)
{
    size_t i = (token[0] == '-' || token[0] == '+') ? 1 : 0;
    if (i >= token.length())
        return false;
    for (; i < token.length(); i++)
    {
        if (token[i] < '0' || token[i] > '9')
            return false;
    }
    return true;
}

static bool IsDataFloat(const std::string& token)
{
    char* pEnd;
    strtod(token.c_str(), &pEnd);
    return pEnd != token.c_str() && *pEnd == '\0';
}

static bool IsDataHex(const std::string& token)
{
    size_t i = (token.length() > 2 && token[0] == '0' && (token[1] == 'x' || token[1] == 'X')) ? 2 : 0;
    if (i >= token.length())
        return false;
    for (; i < token.length(); i++)
    {
        if (!isxdigit((unsigned char)token[i]))
            return false;
    }
    return true;
}

// numbers compare by value, as datalib's typed values: integers exactly, floats to about float's precision
static std::string NormaliseDataToken(const std::string& token)
{
    char buffer[64];
    if (IsDataInteger(token))
    {
        snprintf(buffer, sizeof(buffer), "%lld", strtoll(token.c_str(), NULL, 10));
        return buffer;
    }
    if (IsDataFloat(token))
    {
        snprintf(buffer, sizeof(buffer), "%.6g", strtod(token.c_str(), NULL) + 0.0);
        return buffer;
    }
    return LowerDataString(token);
}

std::string NormaliseDataTokens(const std::vector<std::string>& tokens, size_t first)
{
    std::string value;
    for (size_t i = first; i < tokens.size(); i++)
    {
        if (i != first)
            value += ' ';
        value += NormaliseDataToken(tokens[i]);
    }
    return value;
}

static std::string DataIndex(int32 index)
{
    char buffer[16];
    snprintf(buffer, sizeof(buffer), "%d", index);
    return buffer;
}

// the tokens have the types, one letter each: s a string, f a float, i an integer, h hexadecimal, c a character,
// b 0 or 1, x anything
static bool DataTokensMatch(const std::vector<std::string>& tokens, const char* pTypes)
{
    if (tokens.size() != strlen(pTypes))
        return false;
    for (size_t i = 0; i < tokens.size(); i++)
    {
        const std::string& token = tokens[i];
        switch (pTypes[i])
        {
            case 'f':
                if (!IsDataFloat(token))
                    return false;
                break;
            case 'i':
                if (!IsDataInteger(token))
                    return false;
                break;
            case 'h':
                if (!IsDataHex(token))
                    return false;
                break;
            case 'c':
                if (token.length() != 1)
                    return false;
                break;
            case 'b':
                if (token != "0" && token != "1")
                    return false;
                break;
        }
    }
    return true;
}

// a regex out of fregex's sscanf like format: %d %f %x %s %c and %{regex}, a space for any number of them
static std::string DataFormatRegex(const char* pFormat)
{
    std::string regex;
    bool wasSpace = false;
    for (const char* p = pFormat; *p; p++)
    {
        if (*p == ' ')
        {
            if (!wasSpace)
                regex += "\\s+";
            wasSpace = true;
            continue;
        }
        wasSpace = false;

        if (*p != '%' || p[1] == '\0')
        {
            regex += *p;
            continue;
        }

        p++;
        switch (*p)
        {
            case 'x':
                regex += "[+-]?(?:0[xX])?[0-9A-Fa-f]+";
                break;
            case 'd':
                regex += "[+-]?\\d+";
                break;
            case 'f':
                regex += "[-+]?(?:\\d+(?:\\.\\d*)?|\\.\\d+)(?:[eE][-+]?\\d+)?";
                break;
            case 's':
                regex += "\\S+";
                break;
            case 'c':
                regex += ".";
                break;
            case '{':
            {
                regex += "(?:";
                int32 depth = 0;
                for (p++; *p; p++)
                {
                    if (*p == '}' && p[-1] != '\\')
                    {
                        if (depth == 0)
                            break;
                        depth--;
                    }
                    else if (*p == '{' && p[-1] != '\\')
                        depth++;
                    regex += *p;
                }
                regex += ")";
                if (*p == '\0')
                    p--;
                break;
            }
            default:
                regex += *p;
                break;
        }
    }
    regex += "\\s*";
    return regex;
}

class CGtaDatTraits : public CDataTraits
{
public:
    // the order they're loaded in: models and their definitions before the collisions that need them, the scenes last
    static constexpr const char* ms_aSections[] = {"IMG", "CDIMAGE", "TEXDICTION", "MODELFILE", "IDE", "COLFILE", "MAPZONE", "IPL", "HIERFILE", "SPLASH"};

    CGtaDatTraits()
    {
        m_pEndLine = "EXIT";
    }

    bool ParseLine(const std::string& line, CDataEntry& entry) override
    {
        size_t length = line.find(' ');
        if (length == std::string::npos)
            return false;

        int32 section = -1;
        for (int32 i = 0; i < (int32)(sizeof(ms_aSections) / sizeof(ms_aSections[0])); i++)
        {
            if (line.compare(0, length, ms_aSections[i]) == 0 && strlen(ms_aSections[i]) == length)
                section = i;
        }
        if (section == -1)
            return false;

        size_t pos = line.find_first_not_of(' ', length);
        std::string level;
        if (!strcmp(ms_aSections[section], "COLFILE"))
        {
            size_t end = line.find(' ', pos);
            if (end == std::string::npos)
                return false;
            level = line.substr(pos, end - pos);
            pos = line.find_first_not_of(' ', end);
        }
        if (pos == std::string::npos)
            return false;

        std::string path = line.substr(pos);
        entry.text = std::string(ms_aSections[section]) + " " + (level.empty() ? "" : level + " ") + path;
        entry.key = std::string(ms_aSections[section]) + ":" + NormaliseDataPath(path);
        entry.value = entry.key + ":" + level;
        entry.group = ms_aSections[section];
        entry.groupRank = section;
        return true;
    }
};

class CHandlingTraits : public CDataTraits
{
public:
    CHandlingTraits()
    {
        m_pEndLine = ";the end";
    }

    bool ParseLine(const std::string& line, CDataEntry& entry) override
    {
        std::vector<std::string> tokens;
        SplitDataTokens(line, tokens);
        if (tokens.size() < 2)
            return false;

        const char* pPrefix = GetPrefix(line[0]);
        if (pPrefix)
        {
            entry.key = std::string(pPrefix) + tokens[1];
            if (line[0] == '^')
            {
                entry.group = "anim";
                entry.groupRank = 1;
            }
            return true;
        }

        entry.key = "main:" + tokens[0];
        entry.groupRank = 0;
        return true;
    }

    bool ParseReadmeLine(eReadmeKind kind, const std::string& line, CDataEntry& entry) override
    {
        return MatchesFormat(line) && ParseLine(line, entry);
    }

    // a vehicle's boat, bike and plane lines go with its line, merged as one as std.data does
    void Finish(CDataStore& store) override
    {
        static const char* aSubPrefixes[] = {"boat:", "bike:", "plane:"};

        CDataStore joined;
        for (const CDataEntry& entry : store.GetEntries())
        {
            if (entry.key.compare(0, 5, "main:") == 0)
            {
                CDataEntry vehicle = entry;
                std::string name = entry.key.substr(5);
                for (const char* pPrefix : aSubPrefixes)
                {
                    if (const CDataEntry* pSub = store.Find(pPrefix + name))
                    {
                        vehicle.text += "\n" + pSub->text;
                        vehicle.value += "\n" + pSub->value;
                    }
                }
                joined.Add(std::move(vehicle));
            }
            else if (entry.key.compare(0, 5, "anim:") == 0)
            {
                CDataEntry anim = entry;
                joined.Add(std::move(anim));
            }
        }
        store = std::move(joined);
    }

    // the line's tokens have the types of its kind of line, as datalib reads them
    static bool MatchesFormat(const std::string& line)
    {
        static const char* pMain = "sffffffifffifffccffcffffffffffihhcci";
        static const char* pBoat = "csffffffffffffff";
        static const char* pBike = "csfffffffffffffff";
        static const char* pPlane = "csfffffffffffffxfffffff";
        static const char* pAnim = "ciiibbbbbbbbbbbbbbbbbbfffffffffffffi";

        std::vector<std::string> tokens;
        SplitDataTokens(line, tokens);
        switch (line[0])
        {
            case '%':
                return DataTokensMatch(tokens, pBoat);
            case '!':
                return DataTokensMatch(tokens, pBike);
            case '$':
                return DataTokensMatch(tokens, pPlane);
            case '^':
                return DataTokensMatch(tokens, pAnim);
            default:
                return DataTokensMatch(tokens, pMain);
        }
    }

private:
    static const char* GetPrefix(char c)
    {
        switch (c)
        {
            case '%':
                return "boat:";
            case '!':
                return "bike:";
            case '$':
                return "plane:";
            case '^':
                return "anim:";
            default:
                return nullptr;
        }
    }
};

class CIdeTraits : public CDataTraits
{
public:
    enum
    {
        SECTION_OBJS,
        SECTION_TOBJ,
        SECTION_HIER,
        SECTION_ANIM,
        SECTION_WEAP,
        SECTION_CARS,
        SECTION_PEDS,
        SECTION_TXDP,
        SECTION_2DFX,
        SECTION_PATH,
        NUM_SECTIONS
    };
    // the order they're written in: 2dfx and txdp after the models they're for
    static constexpr const char* ms_aSections[NUM_SECTIONS] = {"objs", "tobj", "hier", "anim", "weap", "cars", "peds", "txdp", "2dfx", "path"};

    CIdeTraits()
    {
        m_bSectionLines = true;
    }

    void Reset() override
    {
        m_section = -1;
        m_numPaths = 0;
    }

    bool ParseLine(const std::string& line, CDataEntry& entry) override
    {
        // the sections as the game finds them, by their first letters
        if (m_section == -1)
        {
            for (int32 i = 0; i < NUM_SECTIONS; i++)
            {
                if (!strncmp(line.c_str(), ms_aSections[i], 4))
                    m_section = i;
            }
            return false;
        }
        if (!strncmp(line.c_str(), "end", 3))
        {
            m_section = -1;
            return false;
        }
        return ParseSectionLine(m_section, line, entry);
    }

    bool ParseReadmeLine(eReadmeKind kind, const std::string& line, CDataEntry& entry) override
    {
        Reset();
        switch (kind)
        {
            case README_IDE_CARS:
                return ParseSectionLine(SECTION_CARS, line, entry);
            case README_IDE_PEDS:
                return ParseSectionLine(SECTION_PEDS, line, entry);
            case README_IDE_VEHMODS:
                return ParseSectionLine(SECTION_OBJS, line, entry);
            default:
                return false;
        }
    }

private:
    bool ParseSectionLine(int32 section, const std::string& line, CDataEntry& entry)
    {
        std::vector<std::string> tokens;
        SplitDataTokens(line, tokens);
        if (tokens.empty())
            return false;

        entry.group = ms_aSections[section];
        entry.groupRank = section;
        switch (section)
        {
            case SECTION_TXDP:
                // the child's parent: a child is set once
                entry.key = "txdp:" + LowerDataString(tokens[0]);
                return true;
            case SECTION_2DFX:
                // a model's effect of a type at a place
                if (tokens.size() < 5)
                    return false;
                entry.key = "2dfx:" + NormaliseDataTokens(std::vector<std::string>(tokens.begin(), tokens.begin() + 5));
                return true;
            case SECTION_PATH:
                entry.key = "path:" + DataIndex(m_numPaths++);
                return true;
            default:
                // a model's definition, by its id whichever section it's in
                if (tokens.size() < 2 || !IsDataInteger(tokens[0]))
                    return false;
                entry.key = "id:" + DataIndex(atoi(tokens[0].c_str()));
                return true;
        }
    }

    int32 m_section = -1;
    int32 m_numPaths = 0;
};

class CCarcolsTraits : public CDataTraits
{
public:
    enum
    {
        SECTION_COL,
        SECTION_CAR,
        SECTION_CAR4,
        NUM_SECTIONS
    };
    static constexpr const char* ms_aSections[NUM_SECTIONS] = {"col", "car", "car4"};

    CCarcolsTraits()
    {
        m_bSectionLines = true;
    }

    void Reset() override
    {
        m_section = -1;
        m_numColours = 0;
    }

    bool ParseLine(const std::string& line, CDataEntry& entry) override
    {
        if (m_section == -1)
        {
            for (int32 i = 0; i < NUM_SECTIONS; i++)
            {
                if (line == ms_aSections[i])
                    m_section = i;
            }
            return false;
        }
        if (line == "end")
        {
            m_section = -1;
            return false;
        }
        return ParseSectionLine(m_section, line, entry);
    }

    bool ParseReadmeLine(eReadmeKind kind, const std::string& line, CDataEntry& entry) override
    {
        Reset();
        return ParseSectionLine(kind == README_CARCOLS_CAR4 ? SECTION_CAR4 : SECTION_CAR, line, entry);
    }

private:
    bool ParseSectionLine(int32 section, const std::string& line, CDataEntry& entry)
    {
        std::vector<std::string> tokens;
        SplitDataTokens(line, tokens);
        if (tokens.empty())
            return false;

        entry.group = ms_aSections[section];
        entry.groupRank = section;
        if (section == SECTION_COL)
        {
            // a colour by its index; rockstar's file has a '.' for a ',' in one
            std::string colour = line;
            std::replace(colour.begin(), colour.end(), '.', ' ');
            SplitDataTokens(colour, tokens);
            entry.value = NormaliseDataTokens(tokens);
            entry.rank = m_numColours;
            entry.key = "col:" + DataIndex(m_numColours++);
            return true;
        }
        // a vehicle's colours, car or car4
        entry.key = "veh:" + LowerDataString(tokens[0]);
        return true;
    }

    int32 m_section = -1;
    int32 m_numColours = 0;
};

class CCarmodsTraits : public CDataTraits
{
public:
    enum
    {
        SECTION_WHEEL,
        SECTION_MODS,
        SECTION_LINK,
        NUM_SECTIONS
    };
    static constexpr const char* ms_aSections[NUM_SECTIONS] = {"wheel", "mods", "link"};

    CCarmodsTraits()
    {
        m_bSectionLines = true;
    }

    void Reset() override
    {
        m_section = -1;
    }

    bool ParseLine(const std::string& line, CDataEntry& entry) override
    {
        if (m_section == -1)
        {
            for (int32 i = 0; i < NUM_SECTIONS; i++)
            {
                if (line == ms_aSections[i])
                    m_section = i;
            }
            return false;
        }
        if (line == "end")
        {
            m_section = -1;
            return false;
        }
        return ParseSectionLine(m_section, line, entry);
    }

    bool ParseReadmeLine(eReadmeKind kind, const std::string& line, CDataEntry& entry) override
    {
        return ParseSectionLine(SECTION_MODS, line, entry);
    }

private:
    bool ParseSectionLine(int32 section, const std::string& line, CDataEntry& entry)
    {
        std::vector<std::string> tokens;
        SplitDataTokens(line, tokens);
        if (tokens.size() < 2)
            return false;

        entry.group = ms_aSections[section];
        entry.groupRank = section;
        switch (section)
        {
            case SECTION_WHEEL:
                entry.key = "wheel:" + NormaliseDataTokens(std::vector<std::string>(1, tokens[0]));
                return true;
            case SECTION_MODS:
                entry.key = "mods:" + LowerDataString(tokens[0]);
                return true;
            default:
            {
                // a link either way round is the same link
                std::string first = LowerDataString(tokens[0]);
                std::string second = LowerDataString(tokens[1]);
                if (second < first)
                    std::swap(first, second);
                entry.key = "link:" + first + " " + second;
                return true;
            }
        }
    }

    int32 m_section = -1;
};

class CWeaponTraits : public CDataTraits
{
public:
    CWeaponTraits()
    {
        m_pEndLine = "ENDWEAPONDATA";
    }

    bool ParseLine(const std::string& line, CDataEntry& entry) override
    {
        std::vector<std::string> tokens;
        SplitDataTokens(line, tokens);
        if (tokens.size() < 2)
            return false;

        switch ((unsigned char)line[0])
        {
            case 0xa3:
                entry.key = "weapon:" + LowerDataString(tokens[1]);
                return true;
            case '$':
                if (tokens.size() < 15)
                    return false;
                entry.key = "weapon:" + LowerDataString(tokens[1]) + ":" + tokens[14];
                return true;
            case '%':
                entry.key = "aim:" + tokens[1];
                return true;
            default:
                return false;
        }
    }

    bool ParseReadmeLine(eReadmeKind kind, const std::string& line, CDataEntry& entry) override
    {
        return (unsigned char)line[0] != '%' && ParseLine(line, entry);
    }
};

class CMeleeTraits : public CDataTraits
{
public:
    CMeleeTraits()
    {
        m_pEndLine = "END_MELEE_DATA";
    }

    void Reset() override
    {
        m_block = -1;
        m_numCombos = 0;
        m_line = 0;
    }

    // the levels' block and each combo's, its lines by their place in it
    bool ParseLine(const std::string& line, CDataEntry& entry) override
    {
        if (m_block == -1)
        {
            if (!strncmp(line.c_str(), "START_LEVELS", 12))
                m_block = 0;
            else if (!strncmp(line.c_str(), "START_COMBO", 11))
                m_block = ++m_numCombos;
            else
                return false;
            m_line = 0;
            SetBlock(entry);
            entry.groupPart = 0;
            entry.key = entry.group + ":start";
            return true;
        }

        SetBlock(entry);
        if (!strncmp(line.c_str(), "END_COMBO", 9))
        {
            entry.groupPart = 2;
            entry.key = entry.group + ":end";
            m_block = -1;
            return true;
        }
        entry.rank = ++m_line;
        entry.key = entry.group + ":" + DataIndex(entry.rank);
        return true;
    }

private:
    void SetBlock(CDataEntry& entry)
    {
        entry.group = "block" + DataIndex(m_block);
        entry.groupRank = m_block;
    }

    int32 m_block = -1;
    int32 m_numCombos = 0;
    int32 m_line = 0;
};

class CAnimgrpTraits : public CDataTraits
{
public:
    void Reset() override
    {
        m_group.clear();
        m_line = 0;
    }

    // a group's line, its animations by their place and its "end"
    bool ParseLine(const std::string& line, CDataEntry& entry) override
    {
        std::vector<std::string> tokens;
        SplitDataTokens(line, tokens);

        if (m_group.empty())
        {
            if (tokens.size() < 4)
                return false;
            m_group = LowerDataString(tokens[0]);
            m_line = 0;
            entry.group = m_group;
            entry.groupPart = 0;
            entry.key = m_group + ":group";
            return true;
        }

        entry.group = m_group;
        if (tokens[0] == "end")
        {
            entry.groupPart = 2;
            entry.key = m_group + ":end";
            m_group.clear();
            return true;
        }
        entry.rank = ++m_line;
        entry.key = m_group + ":" + DataIndex(entry.rank);
        return true;
    }

private:
    std::string m_group;
    int32 m_line = 0;
};

class CShoppingTraits : public CDataTraits
{
public:
    void Reset() override
    {
        m_section.clear();
        m_subSection.clear();
        m_line = 0;
    }

    // "section"s in "section"s, each to its "end": prices by their item, the rest by their place
    bool ParseLine(const std::string& line, CDataEntry& entry) override
    {
        std::vector<std::string> tokens;
        SplitDataTokens(line, tokens);

        if (!strncmp(line.c_str(), "section", 7))
        {
            if (tokens.size() < 2 || !m_subSection.empty())
                return false;
            if (m_section.empty())
            {
                m_section = LowerDataString(tokens[1]);
                m_line = 0;
                entry.group = m_section;
                entry.groupPart = 0;
                entry.key = m_section;
                return true;
            }
            m_subSection = LowerDataString(tokens[1]);
            m_line = 0;
            entry.group = m_section;
            entry.subGroup = m_subSection;
            entry.subPart = 0;
            entry.key = m_section + "/" + m_subSection;
            return true;
        }

        if (m_section.empty())
            return false;
        entry.group = m_section;

        if (!strncmp(line.c_str(), "end", 3))
        {
            if (!m_subSection.empty())
            {
                entry.subGroup = m_subSection;
                entry.subPart = 2;
                entry.key = m_section + "/" + m_subSection + "/end";
                m_subSection.clear();
                return true;
            }
            entry.groupPart = 2;
            entry.key = m_section + "/end";
            m_section.clear();
            return true;
        }

        entry.subGroup = m_subSection;
        if (m_section == "prices" && !m_subSection.empty())
        {
            entry.key = m_section + "/" + m_subSection + "/" + LowerDataString(tokens[0]);
            return true;
        }
        entry.rank = ++m_line;
        entry.key = m_section + "/" + m_subSection + "/" + DataIndex(entry.rank);
        return true;
    }

private:
    std::string m_section;
    std::string m_subSection;
    int32 m_line = 0;
};

class CLineTraits : public CDataTraits
{
public:
    enum eKey
    {
        KEY_NAME,                     // the first token
        KEY_NAME_ANY_CASE,            // the first token in any case
        KEY_NAME_AND_ID,              // the first two
        KEY_PLACE,                    // the line's place
        KEY_WATER,                    // a water polygon's corners
    };

    CLineTraits(eKey key, const char* pEndLine = nullptr) : m_key(key)
    {
        m_pEndLine = pEndLine;
    }

    void Reset() override
    {
        m_line = 0;
    }

    bool ParseLine(const std::string& line, CDataEntry& entry) override
    {
        std::vector<std::string> tokens;
        SplitDataTokens(line, tokens);

        switch (m_key)
        {
            case KEY_NAME:
                entry.key = tokens[0];
                return true;
            case KEY_NAME_ANY_CASE:
                entry.key = LowerDataString(tokens[0]);
                return true;
            case KEY_NAME_AND_ID:
                if (tokens.size() < 2)
                    return false;
                entry.key = tokens[0] + " " + NormaliseDataTokens(std::vector<std::string>(1, tokens[1]));
                return true;
            case KEY_PLACE:
                entry.rank = ++m_line;
                entry.key = DataIndex(entry.rank);
                return true;
            case KEY_WATER:
            {
                // as the game, which skips these; a triangle's 21 numbers or a quad's 28, and the flags. a corner's x
                // and y are whole numbers
                if (line[0] == '*' || line[0] == 'p' || tokens.size() < 21)
                    return false;
                int32 numCorners = tokens.size() >= 28 ? 4 : 3;
                for (int32 i = 0; i < numCorners; i++)
                {
                    const std::string* pCorner = &tokens[i * 7];
                    entry.key += DataIndex((int32)atof(pCorner[0].c_str())) + " " + DataIndex((int32)atof(pCorner[1].c_str())) + " " +
                                 NormaliseDataTokens(std::vector<std::string>(1, pCorner[2])) + " ";
                }
                return true;
            }
        }
        return false;
    }

private:
    eKey m_key;
    int32 m_line = 0;
};

static CGtaDatTraits s_gtaDatTraits;
static CHandlingTraits s_handlingTraits;
static CIdeTraits s_ideTraits;
static CCarcolsTraits s_carcolsTraits;
static CCarmodsTraits s_carmodsTraits;
static CWeaponTraits s_weaponTraits;
static CMeleeTraits s_meleeTraits;
static CAnimgrpTraits s_animgrpTraits;
static CShoppingTraits s_shoppingTraits;
static CLineTraits s_objectTraits(CLineTraits::KEY_NAME_ANY_CASE, "*");
static CLineTraits s_streamIniTraits(CLineTraits::KEY_NAME_ANY_CASE);
static CLineTraits s_surfaceTraits(CLineTraits::KEY_PLACE);
static CLineTraits s_surfInfoTraits(CLineTraits::KEY_NAME);
static CLineTraits s_surfAudTraits(CLineTraits::KEY_NAME);
static CLineTraits s_plantsTraits(CLineTraits::KEY_NAME_AND_ID);
static CLineTraits s_pedStatsTraits(CLineTraits::KEY_PLACE);
static CLineTraits s_waterTraits(CLineTraits::KEY_WATER);

// std.data's table less what the game doesn't read: iii and vc's files, and what sa-mp's cut (ar_stats, cargrp,
// pedgrp, ped, popcycle, statdisp, procobj, roadblox and the decision makers)
static const CDataFileInfo s_aDataFiles[] = {
    {"gta.dat", "data/gta.dat", &s_gtaDatTraits},
    {"default.dat", "data/default.dat", &s_gtaDatTraits},
    {"handling.cfg", "data/handling.cfg", &s_handlingTraits},
    {"carcols.dat", "data/carcols.dat", &s_carcolsTraits},
    {"carmods.dat", "data/carmods.dat", &s_carmodsTraits},
    {"weapon.dat", "data/weapon.dat", &s_weaponTraits},
    {"melee.dat", "data/melee.dat", &s_meleeTraits},
    {"animgrp.dat", "data/animgrp.dat", &s_animgrpTraits},
    {"shopping.dat", "data/shopping.dat", &s_shoppingTraits},
    {"object.dat", "data/object.dat", &s_objectTraits},
    {"stream.ini", "stream.ini", &s_streamIniTraits},
    {"surface.dat", "data/surface.dat", &s_surfaceTraits},
    {"surfinfo.dat", "data/surfinfo.dat", &s_surfInfoTraits},
    {"surfaud.dat", "data/surfaud.dat", &s_surfAudTraits},
    {"plants.dat", "data/plants.dat", &s_plantsTraits},
    {"pedstats.dat", "data/pedstats.dat", &s_pedStatsTraits},
    {"water.dat", "data/water.dat", &s_waterTraits},
    {"clothes.dat", "data/clothes.dat", nullptr},
    {"timecyc.dat", "data/timecyc.dat", nullptr},
    {"furnitur.dat", "data/furnitur.dat", nullptr},
    {"fonts.dat", "data/fonts.dat", nullptr},
    {"tracks.dat", "data/paths/tracks.dat", nullptr},
    {"tracks2.dat", "data/paths/tracks2.dat", nullptr},
    {"tracks3.dat", "data/paths/tracks3.dat", nullptr},
    {"tracks4.dat", "data/paths/tracks4.dat", nullptr},
};

const CDataFileInfo* FindDataFileInfo(const char* pFileName)
{
    for (const CDataFileInfo& info : s_aDataFiles)
    {
        if (!strcmp(info.pFileName, pFileName))
            return &info;
    }
    return nullptr;
}

CDataTraits* GetIdeTraits()
{
    return &s_ideTraits;
}

bool DataFileTakesReadme(const char* pFileName, eReadmeKind kind)
{
    switch (kind)
    {
        case README_GTADAT:
            return !strcmp(pFileName, "gta.dat");
        case README_HANDLING:
            return !strcmp(pFileName, "handling.cfg");
        case README_IDE_CARS:
            return !strcmp(pFileName, "vehicles.ide");
        case README_IDE_PEDS:
            return !strcmp(pFileName, "peds.ide");
        case README_IDE_VEHMODS:
            return !strcmp(pFileName, "veh_mods.ide");
        case README_CARCOLS_CAR:
        case README_CARCOLS_CAR4:
            return !strcmp(pFileName, "carcols.dat");
        case README_CARMODS:
            return !strcmp(pFileName, "carmods.dat");
        case README_WEAPON:
            return !strcmp(pFileName, "weapon.dat");
        default:
            return false;
    }
}

eReadmeKind ClassifyReadmeLine(const std::string& line)
{
    static const std::regex gtaDat(R"(^(?:IDE|IPL|IMG|CDIMAGE|COLFILE \d|TEXDICTION|MODELFILE|HIERFILE) \w+[\\/].*\.(?:IDE|IPL|ZON|IMG|COL|TXD|DFF)\s*$)",
                                   std::regex::icase | std::regex::optimize);
    static const std::regex ideCars(DataFormatRegex("%d %s %s %{car|mtruck|quad|heli|f_heli|plane|f_plane|boat|train|bike|bmx|trailer} %s %s %s "
                                                    "%{normal|special|poorfamily|richfamily|executive|worker|big|taxi|moped|motorbike|leisureboat|workerboat|bicycle|ignore} "
                                                    "%d %d %x(?: %d)?(?: %f)?(?: %f)?(?: %d)?"),
                                    std::regex::optimize);
    static const std::regex ideVehMods(DataFormatRegex("%d %{hydralics|stereo|wheel_\\w+|nto_\\w+|bnt_\\w+|chss_\\w+|exh_\\w+|bntl_\\w+|bntr_\\w+|spl_\\w+|wg_l_\\w+|"
                                                       "wg_r_\\w+|fbb_\\w+|bbb_\\w+|lgt_\\w+|rf_\\w+|fbmp_\\w+|rbmp_\\w+|misc_a_\\w+|misc_b_\\w+|misc_c_\\w+} %s %d %d"),
                                       std::regex::optimize);
    static const std::regex idePeds(DataFormatRegex("%d %s %s "
                                                    "%{CIVMALE|CIVFEMALE|COP|GANG\\d+|PLAYER\\d+|PLAYER_NETWORK|PLAYER_UNUSED|DEALER|MEDIC|EMERGENCY|FIREMAN|CRIMINAL|BUM|"
                                                    "PROSTITUTE|SPECIAL|MISSION\\d+} %{STAT_\\w+} %s %x %x %s %d %d %{PED_TYPE_\\w+} %{VOICE_\\w+} %{VOICE_\\w+}"),
                                    std::regex::optimize);
    static const std::regex carcols(R"(^(\w+)\s*(?:((?: (?: \d+){2})+)|((?: (?: \d+){4})+))\s*$)", std::regex::optimize);
    static const std::regex carmods(R"(^(\w+)(?:\s+(?:hydralics|stereo|nto_\w+|bnt_\w+|chss_\w+|exh_\w+|bntl_\w+|bntr_\w+|spl_\w+|wg_l_\w+|wg_r_\w+|fbb_\w+|)"
                                    R"(bbb_\w+|lgt_\w+|rf_\w+|fbmp_\w+|rbmp_\w+|misc_a_\w+|misc_b_\w+|misc_c_\w+))+\s*$)",
                                    std::regex::optimize);
    static const std::string weaponBase = "%c %s %{MELEE|INSTANT_HIT|PROJECTILE|AREA_EFFECT|CAMERA|USE} %f %f %d %d %d";
    static const std::regex weaponMelee(DataFormatRegex((weaponBase + " %{UNARMED|BBALLBAT|KNIFE|GOLFCLUB|SWORD|CHAINSAW|DILDO|FLOWERS} %d %x %s").c_str()), std::regex::optimize);
    static const std::regex weaponGun(DataFormatRegex((weaponBase + " %s %d %d %f %f %f %d %d %f %f %d %d %d %d %d %d %d %x(?: %f)?(?: %f)?(?: %f)?(?: %f)?").c_str()),
                                      std::regex::optimize);

    if (std::regex_match(line, gtaDat))
        return README_GTADAT;
    if (CHandlingTraits::MatchesFormat(line))
        return README_HANDLING;
    if (std::regex_match(line, ideCars))
        return README_IDE_CARS;
    if (std::regex_match(line, ideVehMods))
        return README_IDE_VEHMODS;
    if (std::regex_match(line, idePeds))
        return README_IDE_PEDS;

    std::smatch match;
    if (std::regex_match(line, match, carcols))
        return match[2].length() ? README_CARCOLS_CAR : README_CARCOLS_CAR4;
    if (std::regex_match(line, carmods))
        return README_CARMODS;

    unsigned char first = line[0];
    if ((first == 0xa3 && std::regex_match(line, weaponMelee)) || (first == '$' && std::regex_match(line, weaponGun)))
        return README_WEAPON;
    return README_NONE;
}
