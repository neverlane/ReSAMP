#include "IniFile.h"

#include "Platform/platform.h"
#include "_stl_extensions.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static inline bool IsBlank(char c)
{
    return c == ' ' || c == '\t' || c == '\r';
}

static std::string Trim(const std::string& text, size_t start, size_t end)
{
    while (start < end && IsBlank(text[start]))
        start++;
    while (end > start && IsBlank(text[end - 1]))
        end--;
    return text.substr(start, end - start);
}

void CIniFile::ParseLine(Line& line)
{
    const std::string& text = line.text;
    size_t start = 0;

    line.type = LINE_OTHER;
    line.name.clear();
    line.value.clear();
    line.valueStart = line.valueEnd = 0;
    line.hasValue = false;

    while (start < text.size() && IsBlank(text[start]))
        start++;
    if (start == text.size() || text[start] == ';' || text[start] == '#')
        return;

    if (text[start] == '[')
    {
        size_t close = text.find(']', start);
        if (close == std::string::npos)
            return;
        line.type = LINE_SECTION;
        line.name = Trim(text, start + 1, close);
        return;
    }

    size_t end = text.find_first_of(";#", start);
    if (end == std::string::npos)
        end = text.size();

    size_t equals = text.find('=', start);
    line.type = LINE_KEY;
    if (equals == std::string::npos || equals > end)
    {
        line.name = Trim(text, start, end);
        if (line.name.empty())
            line.type = LINE_OTHER;
        return;
    }

    line.name = Trim(text, start, equals);
    line.hasValue = true;
    size_t valueStart = equals + 1;
    size_t valueEnd = end;
    while (valueStart < valueEnd && IsBlank(text[valueStart]))
        valueStart++;
    while (valueEnd > valueStart && IsBlank(text[valueEnd - 1]))
        valueEnd--;
    line.valueStart = valueStart;
    line.valueEnd = valueEnd;
    line.value = text.substr(valueStart, valueEnd - valueStart);
}

bool CIniFile::Load(const char* pPath)
{
    m_aLines.clear();
    m_bBom = false;
    m_pNewLine = "\r\n";

    FILE* pFile = GameFOpen(pPath, "rb");
    if (!pFile)
        return false;

    std::string data;
    char buffer[4096];
    size_t read;
    while ((read = fread(buffer, 1, sizeof(buffer), pFile)) > 0)
        data.append(buffer, read);
    fclose(pFile);

    size_t start = 0;
    if (data.compare(0, 3, "\xEF\xBB\xBF") == 0)
    {
        m_bBom = true;
        start = 3;
    }
    size_t firstNewLine = data.find('\n', start);
    if (firstNewLine != std::string::npos && (firstNewLine == 0 || data[firstNewLine - 1] != '\r'))
        m_pNewLine = "\n";

    while (start < data.size())
    {
        size_t end = data.find('\n', start);
        if (end == std::string::npos)
            end = data.size();
        Line line;
        line.text = data.substr(start, end - start);
        if (!line.text.empty() && line.text.back() == '\r')
            line.text.pop_back();
        ParseLine(line);
        m_aLines.push_back(line);
        start = end + 1;
    }
    return true;
}

bool CIniFile::Save(const char* pPath) const
{
    std::string data;
    if (m_bBom)
        data = "\xEF\xBB\xBF";
    for (const Line& line : m_aLines)
    {
        data += line.text;
        data += m_pNewLine;
    }

    FILE* pFile = GameFOpen(pPath, "wb");
    if (!pFile)
        return false;
    bool written = fwrite(data.data(), 1, data.size(), pFile) == data.size();
    return fclose(pFile) == 0 && written;
}

const std::string* CIniFile::Get(const char* pSection, const char* pKey) const
{
    bool inSection = false;
    for (const Line& line : m_aLines)
    {
        if (line.type == LINE_SECTION)
            inSection = EqualNoCase(line.name, pSection);
        else if (inSection && line.type == LINE_KEY && EqualNoCase(line.name, pKey))
            return &line.value;
    }
    return NULL;
}

bool CIniFile::Get(const char* pSection, const char* pKey, int32& value) const
{
    const std::string* pValue = Get(pSection, pKey);
    if (!pValue)
        return false;
    char* pEnd;
    long number = strtol(pValue->c_str(), &pEnd, 10);
    if (pEnd == pValue->c_str())
        return false;
    value = (int32)number;
    return true;
}

bool CIniFile::Get(const char* pSection, const char* pKey, float& value) const
{
    const std::string* pValue = Get(pSection, pKey);
    if (!pValue)
        return false;
    char* pEnd;
    float number = strtof(pValue->c_str(), &pEnd);
    if (pEnd == pValue->c_str() || !isfinite(number))
        return false;
    value = number;
    return true;
}

void CIniFile::GetKeys(const char* pSection, KeyList& keys) const
{
    bool inSection = false;
    keys.clear();
    for (const Line& line : m_aLines)
    {
        if (line.type == LINE_SECTION)
            inSection = EqualNoCase(line.name, pSection);
        else if (inSection && line.type == LINE_KEY)
            keys.emplace_back(line.name, line.value);
    }
}

void CIniFile::GetSections(std::vector<std::string>& sections) const
{
    sections.clear();
    for (const Line& line : m_aLines)
    {
        if (line.type != LINE_SECTION)
            continue;
        bool found = false;
        for (const std::string& section : sections)
        {
            if (EqualNoCase(section, line.name.c_str()))
            {
                found = true;
                break;
            }
        }
        if (!found)
            sections.push_back(line.name);
    }
}

bool CIniFile::FindSection(const char* pSection, size_t& header, size_t& end) const
{
    for (size_t i = 0; i < m_aLines.size(); i++)
    {
        if (m_aLines[i].type == LINE_SECTION && EqualNoCase(m_aLines[i].name, pSection))
        {
            header = i;
            end = i + 1;
            while (end < m_aLines.size() && m_aLines[end].type != LINE_SECTION)
                end++;
            return true;
        }
    }
    return false;
}

void CIniFile::AddLine(const char* pSection, const std::string& text)
{
    Line line;
    line.text = text;
    ParseLine(line);

    size_t header, end;
    if (FindSection(pSection, header, end))
    {
        // after the section's last line that isn't blank, so the blank lines between sections stay
        size_t at = end;
        while (at > header + 1 && Trim(m_aLines[at - 1].text, 0, m_aLines[at - 1].text.size()).empty())
            at--;
        m_aLines.insert(m_aLines.begin() + at, line);
        return;
    }

    if (!m_aLines.empty() && !Trim(m_aLines.back().text, 0, m_aLines.back().text.size()).empty())
    {
        Line blank;
        ParseLine(blank);
        m_aLines.push_back(blank);
    }
    Line sectionLine;
    sectionLine.text = std::string("[") + pSection + "]";
    ParseLine(sectionLine);
    m_aLines.push_back(sectionLine);
    m_aLines.push_back(line);
}

void CIniFile::Set(const char* pSection, const char* pKey, const char* pValue)
{
    bool inSection = false;
    for (Line& line : m_aLines)
    {
        if (line.type == LINE_SECTION)
            inSection = EqualNoCase(line.name, pSection);
        else if (inSection && line.type == LINE_KEY && EqualNoCase(line.name, pKey))
        {
            if (line.hasValue)
                line.text.replace(line.valueStart, line.valueEnd - line.valueStart, pValue);
            else
                line.text = std::string(pKey) + " = " + pValue;
            ParseLine(line);
            return;
        }
    }
    AddLine(pSection, std::string(pKey) + " = " + pValue);
}

void CIniFile::Set(const char* pSection, const char* pKey, int32 value)
{
    Set(pSection, pKey, std::to_string(value).c_str());
}

void CIniFile::Set(const char* pSection, const char* pKey, float value, int32 decimals)
{
    char text[64];
    snprintf(text, sizeof(text), "%.*f", decimals, value);
    Set(pSection, pKey, text);
}

void CIniFile::AddKey(const char* pSection, const char* pKey)
{
    size_t header, end;
    if (FindSection(pSection, header, end))
    {
        for (size_t i = header + 1; i < end; i++)
        {
            if (m_aLines[i].type == LINE_KEY && EqualNoCase(m_aLines[i].name, pKey))
                return;
        }
    }
    AddLine(pSection, pKey);
}

void CIniFile::Remove(const char* pSection, const char* pKey)
{
    bool inSection = false;
    for (size_t i = 0; i < m_aLines.size();)
    {
        const Line& line = m_aLines[i];
        if (line.type == LINE_SECTION)
            inSection = EqualNoCase(line.name, pSection);
        else if (inSection && line.type == LINE_KEY && EqualNoCase(line.name, pKey))
        {
            m_aLines.erase(m_aLines.begin() + i);
            continue;
        }
        i++;
    }
}
