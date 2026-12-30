// mod loader: how each data file is read for merging (std.data's data traits). A file is read into keyed entries; the
// same key in the game's file and the mods' ones is the same piece of data, merged on its own
#pragma once

#include <unordered_map>

#include <string>
#include <vector>

// one keyed piece of a data file: a line, or lines kept as one (a handling line with its boat/bike/plane line)
struct CDataEntry
{
    std::string key;                 // the same across the game's and the mods' files
    std::string value;               // for comparing: lowercase tokens, numbers in one form
    std::string text;                // what's written, lines split by '\n'
    std::string group;               // the section or block it's in, empty for none
    std::string subGroup;            // the block in that one (shopping.dat's)
    int32 groupRank = -1;            // the group's fixed place, -1 for the order it's first seen in
    int32 rank = -1;                 // the entry's fixed place in its group, -1 for the order it's first seen in
    int8 groupPart = 1;              // 0 opens the group, 1 is in it, 2 closes it
    int8 subPart = 1;
};

class CDataStore
{
public:
    void Add(CDataEntry&& entry);            // a key's first entry stays, as the game takes the first of two the same
    void Set(CDataEntry&& entry);
    void Remove(const std::string& key);
    const CDataEntry* Find(const std::string& key) const;
    bool Has(const std::string& key) const
    {
        return m_index.find(key) != m_index.end();
    }
    const std::vector<CDataEntry>& GetEntries() const
    {
        return m_aEntries;
    }
    std::vector<CDataEntry>& GetEntries()
    {
        return m_aEntries;
    }
    void Reindex();            // after the entries were changed in place

private:
    std::vector<CDataEntry> m_aEntries;
    std::unordered_map<std::string, size_t> m_index;
};

// the data lines readme files can have, std.data's readme readers
enum eReadmeKind
{
    README_NONE,
    README_GTADAT,
    README_HANDLING,
    README_IDE_CARS,
    README_IDE_PEDS,
    README_IDE_VEHMODS,
    README_CARCOLS_CAR,
    README_CARCOLS_CAR4,
    README_CARMODS,
    README_WEAPON,
    NUM_README_KINDS
};

class CDataTraits
{
public:
    virtual ~CDataTraits() = default;

    // before a file is read
    virtual void Reset() {}
    // a trimmed line (TrimDataLine) into the entry, which comes with the line as its text and value; false skips it
    virtual bool ParseLine(const std::string& line, CDataEntry& entry) = 0;
    virtual bool ParseReadmeLine(eReadmeKind kind, const std::string& line, CDataEntry& entry)
    {
        Reset();
        return ParseLine(line, entry);
    }
    // the read file before it's merged
    virtual void Finish(CDataStore& store) {}

    const char* m_pEndLine = nullptr;            // the line that ends the data: what follows it isn't read, and it's written at the end
    bool m_bSectionLines = false;                // groups are written as their name's line, the entries and "end"
};

struct CDataFileInfo
{
    const char* pFileName;            // lowercase
    const char* pGamePath;            // lowercase with slashes
    CDataTraits* pTraits;             // NULL for a file a mod's one replaces whole
};

const CDataFileInfo* FindDataFileInfo(const char* pFileName);            // the data file of that name (lowercase), NULL for none
CDataTraits* GetIdeTraits();
bool DataFileTakesReadme(const char* pFileName, eReadmeKind kind);            // whether the file takes readme lines of that kind
eReadmeKind ClassifyReadmeLine(const std::string& line);                      // what data a readme's line is, a trimmed one

// the game's line as datalib's gta3 trim_config_line has it: comments off, ',' and control characters as spaces,
// trimmed
std::string& TrimDataLine(std::string& line);
void SplitDataTokens(const std::string& line, std::vector<std::string>& tokens);
std::string NormaliseDataTokens(const std::vector<std::string>& tokens, size_t first = 0);
std::string LowerDataString(std::string string);
std::string NormaliseDataPath(std::string path);            // a game path for comparing: lowercase, backslashes
