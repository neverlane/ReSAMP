#include "FontFace.h"

#include "../../Core/Charset.h"
#include "../../Core/FileMgr.h"

#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_DRIVER_H
#include FT_MODULE_H
#include FT_OUTLINE_H
#include FT_SFNT_NAMES_H
#include FT_TRUETYPE_IDS_H
#include FT_TRUETYPE_TABLES_H
#include FT_TRUETYPE_TAGS_H

#include <map>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>

#if defined(PLATFORM_WINDOWS)
#include <windows.h>
#else
#include <dirent.h>

#include <sys/stat.h>
#if defined(HAVE_FONTCONFIG)
#include <fontconfig/fontconfig.h>
#endif
#endif

// freetype

static FT_Library s_fontLibrary;

static FT_Library FontLibrary()
{
    if (!s_fontLibrary)
    {
        if (FT_Init_FreeType(&s_fontLibrary))
        {
            s_fontLibrary = nullptr;
            return nullptr;
        }
        // gdi hints its grayscale and mono glyphs fully in both directions and takes hdmx advances, as v35 does
        FT_UInt version = TT_INTERPRETER_VERSION_35;
        FT_Property_Set(s_fontLibrary, "truetype", "interpreter-version", &version);
    }
    return s_fontLibrary;
}

// paths are utf-8, freetype's own stream would open them in the ansi codepage on windows
static FILE* FontOpenFile(const char* path)
{
#if defined(PLATFORM_WINDOWS)
    std::wstring wide;
    for (const char *p = path, *end = path + strlen(path); p < end;)
    {
        wchar_t units[2];
        int count = WideEncode(Utf8Decode(p, end), units);
        wide.append(units, count);
    }
    return _wfopen(wide.c_str(), L"rb");
#else
    return fopen(path, "rb");
#endif
}

static unsigned long FontStreamRead(FT_Stream stream, unsigned long offset, unsigned char* buffer, unsigned long count)
{
    FILE* file = (FILE*)stream->descriptor.pointer;
    // a zero count is a seek, which reports failure with non-zero
    if (fseek(file, (long)offset, SEEK_SET) != 0)
        return count ? 0 : 1;
    if (!count)
        return 0;
    return (unsigned long)fread(buffer, 1, count, file);
}

static void FontStreamClose(FT_Stream stream)
{
    fclose((FILE*)stream->descriptor.pointer);
    delete stream;
}

static FT_Face FontOpenFace(const char* path, int index)
{
    FT_Library library = FontLibrary();
    if (!library)
        return nullptr;
    FILE* file = FontOpenFile(path);
    if (!file)
        return nullptr;
    fseek(file, 0, SEEK_END);
    long size = ftell(file);
    if (size <= 0)
    {
        fclose(file);
        return nullptr;
    }
    // freetype calls close on failure and from FT_Done_Face, which frees the record
    FT_Stream stream = new FT_StreamRec;
    memset(stream, 0, sizeof(*stream));
    stream->size = (unsigned long)size;
    stream->descriptor.pointer = file;
    stream->read = FontStreamRead;
    stream->close = FontStreamClose;
    FT_Open_Args args;
    memset(&args, 0, sizeof(args));
    args.flags = FT_OPEN_STREAM;
    args.stream = stream;
    FT_Face face = nullptr;
    if (FT_Open_Face(library, &args, index, &face))
        return nullptr;
    return face;
}

// font lookup by gdi face name

struct FontFaceInfo
{
    std::string path;
    int index;
    // lowercase legacy family names (name id 1) in every language the font has, what gdi matches
    std::vector<std::string> families;
    int weight;
    bool italic;
};

struct FontSystemFile
{
    std::string path;
    // windows' registry name, lowercase ("arial bold (truetype)"), empty elsewhere
    std::string display;
};

static std::string FontLower(const std::string& text)
{
    std::string out = text;
    for (size_t i = 0; i < out.size(); i++)
        if (out[i] >= 'A' && out[i] <= 'Z')
            out[i] = out[i] - 'A' + 'a';
    return out;
}

static std::string FontNameToUtf8(const FT_SfntName& name)
{
    std::string out;
    char bytes[4];
    if (name.platform_id == TT_PLATFORM_MICROSOFT || name.platform_id == TT_PLATFORM_APPLE_UNICODE)
    {
        for (FT_UInt i = 0; i + 1 < name.string_len; i += 2)
        {
            uint32_t c = (name.string[i] << 8) | name.string[i + 1];
            if (c >= 0xd800 && c <= 0xdbff && i + 3 < name.string_len)
            {
                uint32_t low = (name.string[i + 2] << 8) | name.string[i + 3];
                if (low >= 0xdc00 && low <= 0xdfff)
                {
                    c = 0x10000 + ((c - 0xd800) << 10) + (low - 0xdc00);
                    i += 2;
                }
            }
            out.append(bytes, Utf8Encode(c, bytes));
        }
    }
    else if (name.platform_id == TT_PLATFORM_MACINTOSH && name.encoding_id == TT_MAC_ID_ROMAN)
    {
        for (FT_UInt i = 0; i < name.string_len; i++)
            if (name.string[i] < 0x80)
                out += (char)name.string[i];
    }
    return out;
}

static void FontAddFamily(FontFaceInfo& info, const std::string& family)
{
    if (family.empty())
        return;
    for (size_t i = 0; i < info.families.size(); i++)
        if (info.families[i] == family)
            return;
    info.families.push_back(family);
}

static void FontScanFile(const std::string& path, std::vector<FontFaceInfo>& out)
{
    long count = 1;
    for (long index = 0; index < count; index++)
    {
        FT_Face face = FontOpenFace(path.c_str(), (int)index);
        if (!face)
            return;
        count = face->num_faces;
        FontFaceInfo info;
        info.path = path;
        info.index = (int)index;
        FT_UInt names = FT_Get_Sfnt_Name_Count(face);
        for (FT_UInt n = 0; n < names; n++)
        {
            FT_SfntName name;
            if (FT_Get_Sfnt_Name(face, n, &name) == 0 && name.name_id == TT_NAME_ID_FONT_FAMILY)
                FontAddFamily(info, FontLower(FontNameToUtf8(name)));
        }
        // freetype's family name prefers the typographic one, only for fonts without a name table
        if (info.families.empty() && face->family_name)
            FontAddFamily(info, FontLower(face->family_name));
        TT_OS2* os2 = (TT_OS2*)FT_Get_Sfnt_Table(face, FT_SFNT_OS2);
        info.weight = os2 && os2->version != 0xffff ? os2->usWeightClass : ((face->style_flags & FT_STYLE_FLAG_BOLD) ? 700 : 400);
        if (info.weight > 0 && info.weight < 10)
            info.weight *= 100;
        if (info.weight <= 0)
            info.weight = 400;
        info.italic = (face->style_flags & FT_STYLE_FLAG_ITALIC) != 0;
        bool scalable = FT_IS_SCALABLE(face) != 0;
        FT_Done_Face(face);
        // deviation: gdi's raster fonts (.fon) aren't offered, a face name that only has those falls back
        if (scalable)
            out.push_back(info);
    }
}

static bool FontHasFamily(const FontFaceInfo& info, const std::string& family)
{
    for (size_t i = 0; i < info.families.size(); i++)
        if (info.families[i] == family)
            return true;
    return false;
}

#if defined(PLATFORM_WINDOWS)
static std::string FontWideToUtf8(const wchar_t* text)
{
    std::string out;
    char bytes[4];
    for (const wchar_t* end = text + wcslen(text); text < end;)
        out.append(bytes, Utf8Encode(WideDecode(text, end), bytes));
    return out;
}

static void FontReadRegistry(HKEY root, const std::string& fontsFolder, std::vector<FontSystemFile>& out)
{
    HKEY key;
    if (RegOpenKeyExW(root, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Fonts", 0, KEY_READ, &key) != ERROR_SUCCESS)
        return;
    for (DWORD i = 0;; i++)
    {
        wchar_t name[512], data[1024];
        DWORD nameLength = 512, dataSize = sizeof(data) - sizeof(wchar_t), type = 0;
        LONG result = RegEnumValueW(key, i, name, &nameLength, nullptr, &type, (BYTE*)data, &dataSize);
        if (result == ERROR_NO_MORE_ITEMS)
            break;
        if (result != ERROR_SUCCESS || type != REG_SZ)
            continue;
        data[dataSize / sizeof(wchar_t)] = 0;
        FontSystemFile file;
        file.path = FontWideToUtf8(data);
        // a bare file name lives in the windows fonts folder, per-user fonts are full paths
        if (file.path.find('\\') == std::string::npos && file.path.find('/') == std::string::npos)
            file.path = fontsFolder + "\\" + file.path;
        file.display = FontLower(FontWideToUtf8(name));
        out.push_back(file);
    }
    RegCloseKey(key);
}

static void FontListSystemFiles(std::vector<FontSystemFile>& out)
{
    wchar_t windows[MAX_PATH];
    UINT length = GetWindowsDirectoryW(windows, MAX_PATH);
    std::string fontsFolder = (length && length < MAX_PATH ? FontWideToUtf8(windows) : std::string("C:\\Windows")) + "\\Fonts";
    FontReadRegistry(HKEY_LOCAL_MACHINE, fontsFolder, out);
    FontReadRegistry(HKEY_CURRENT_USER, fontsFolder, out);
}

// FontSubstitutes ("helvetica" -> "arial"), what gdi's mapper consults for names it doesn't have
static bool FontSubstitute(const std::string& family, std::string& substitute)
{
    static std::map<std::string, std::string>* s_substitutes;
    if (!s_substitutes)
    {
        s_substitutes = new std::map<std::string, std::string>;
        HKEY key;
        if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\FontSubstitutes", 0, KEY_READ, &key) == ERROR_SUCCESS)
        {
            for (DWORD i = 0;; i++)
            {
                wchar_t name[512], data[512];
                DWORD nameLength = 512, dataSize = sizeof(data) - sizeof(wchar_t), type = 0;
                LONG result = RegEnumValueW(key, i, name, &nameLength, nullptr, &type, (BYTE*)data, &dataSize);
                if (result == ERROR_NO_MORE_ITEMS)
                    break;
                if (result != ERROR_SUCCESS || type != REG_SZ)
                    continue;
                data[dataSize / sizeof(wchar_t)] = 0;
                // "arial baltic,186" names carry a charset, the face is what's before the comma
                std::string from = FontLower(FontWideToUtf8(name)), to = FontLower(FontWideToUtf8(data));
                from = from.substr(0, from.find(','));
                to = to.substr(0, to.find(','));
                if (!from.empty() && !to.empty() && from != to && !s_substitutes->count(from))
                    (*s_substitutes)[from] = to;
            }
            RegCloseKey(key);
        }
    }
    std::map<std::string, std::string>::const_iterator it = s_substitutes->find(family);
    if (it == s_substitutes->end())
        return false;
    substitute = it->second;
    return true;
}
#else
static void FontListFolder(const std::string& folder, int depth, std::vector<FontSystemFile>& out)
{
    DIR* dir = opendir(folder.c_str());
    if (!dir)
        return;
    while (dirent* entry = readdir(dir))
    {
        std::string name = entry->d_name;
        if (name == "." || name == "..")
            continue;
        std::string path = folder + "/" + name;
        struct stat info;
        if (stat(path.c_str(), &info) != 0)
            continue;
        if (S_ISDIR(info.st_mode))
        {
            if (depth < 8)
                FontListFolder(path, depth + 1, out);
            continue;
        }
        std::string lower = FontLower(name);
        size_t dot = lower.rfind('.');
        std::string extension = dot == std::string::npos ? std::string() : lower.substr(dot);
        if (extension == ".ttf" || extension == ".otf" || extension == ".ttc" || extension == ".otc")
        {
            FontSystemFile file;
            file.path = path;
            out.push_back(file);
        }
    }
    closedir(dir);
}

static void FontListSystemFiles(std::vector<FontSystemFile>& out)
{
#if defined(PLATFORM_MACOS)
    // arial, tahoma and the other microsoft's are in Supplemental
    FontListFolder("/System/Library/Fonts", 0, out);
    FontListFolder("/Library/Fonts", 0, out);
    if (const char* home = getenv("HOME"))
        FontListFolder(std::string(home) + "/Library/Fonts", 0, out);
#else
    FontListFolder("/usr/share/fonts", 0, out);
    FontListFolder("/usr/local/share/fonts", 0, out);
    if (const char* home = getenv("HOME"))
    {
        FontListFolder(std::string(home) + "/.local/share/fonts", 0, out);
        FontListFolder(std::string(home) + "/.fonts", 0, out);
    }
#endif
}
#endif

static std::vector<FontFaceInfo> s_fontPrivateFaces;
static std::map<std::string, std::vector<FontFaceInfo>> s_fontFamilyCache;

static const std::vector<FontSystemFile>& FontSystemFiles()
{
    static std::vector<FontSystemFile>* s_files;
    if (!s_files)
    {
        s_files = new std::vector<FontSystemFile>;
        FontListSystemFiles(*s_files);
    }
    return *s_files;
}

// every system face, opened once when a name isn't found through the registry's names
static const std::vector<FontFaceInfo>& FontSystemIndex()
{
    static std::vector<FontFaceInfo>* s_index;
    if (!s_index)
    {
        s_index = new std::vector<FontFaceInfo>;
        const std::vector<FontSystemFile>& files = FontSystemFiles();
        for (size_t i = 0; i < files.size(); i++)
            FontScanFile(files[i].path, *s_index);
    }
    return *s_index;
}

// "arial bold (truetype)" or "ms gothic & ms ui gothic & ms pgothic (truetype)" names the family
static bool FontDisplayMatches(const std::string& display, const std::string& family)
{
    std::string names = display.substr(0, display.rfind(" ("));
    size_t start = 0;
    while (start <= names.size())
    {
        size_t end = names.find(" & ", start);
        std::string name = names.substr(start, end == std::string::npos ? std::string::npos : end - start);
        if (name.compare(0, family.size(), family) == 0 && (name.size() == family.size() || name[family.size()] == ' '))
            return true;
        if (end == std::string::npos)
            break;
        start = end + 3;
    }
    return false;
}

static const std::vector<FontFaceInfo>& FontFindFamily(const std::string& family)
{
    std::map<std::string, std::vector<FontFaceInfo>>::iterator it = s_fontFamilyCache.find(family);
    if (it != s_fontFamilyCache.end())
        return it->second;
    std::vector<FontFaceInfo>& found = s_fontFamilyCache[family];
    for (size_t i = 0; i < s_fontPrivateFaces.size(); i++)
        if (FontHasFamily(s_fontPrivateFaces[i], family))
            found.push_back(s_fontPrivateFaces[i]);
    if (found.empty())
    {
        std::vector<FontFaceInfo> scanned;
        const std::vector<FontSystemFile>& files = FontSystemFiles();
        for (size_t i = 0; i < files.size(); i++)
            if (!files[i].display.empty() && FontDisplayMatches(files[i].display, family))
                FontScanFile(files[i].path, scanned);
        for (size_t i = 0; i < scanned.size(); i++)
            if (FontHasFamily(scanned[i], family))
                found.push_back(scanned[i]);
    }
    if (found.empty())
    {
        const std::vector<FontFaceInfo>& index = FontSystemIndex();
        for (size_t i = 0; i < index.size(); i++)
            if (FontHasFamily(index[i], family))
                found.push_back(index[i]);
    }
    return found;
}

void FontAddPrivateFile(const char* path)
{
    size_t count = s_fontPrivateFaces.size();
    FontScanFile(path, s_fontPrivateFaces);
    if (s_fontPrivateFaces.size() == count)
        CFileMgr::LogError("font couldn't be loaded: %s", path);
    s_fontFamilyCache.clear();
}

void FontRemovePrivateFile(const char* path)
{
    for (size_t i = 0; i < s_fontPrivateFaces.size();)
    {
        if (s_fontPrivateFaces[i].path == path)
            s_fontPrivateFaces.erase(s_fontPrivateFaces.begin() + i);
        else
            i++;
    }
    s_fontFamilyCache.clear();
}

struct FontMatch
{
    std::string path;
    int index;
    int weight;
};

// gdi's mapper: an upright face nearest the asked weight
static bool FontPickFace(const std::vector<FontFaceInfo>& faces, int weight, FontMatch& match)
{
    const FontFaceInfo* best = nullptr;
    int bestScore = 0;
    for (size_t i = 0; i < faces.size(); i++)
    {
        int score = abs(faces[i].weight - weight) + (faces[i].italic ? 10000 : 0);
        if (!best || score < bestScore)
        {
            best = &faces[i];
            bestScore = score;
        }
    }
    if (!best)
        return false;
    match.path = best->path;
    match.index = best->index;
    match.weight = best->weight;
    return true;
}

// metric compatible stand-ins where the microsoft fonts aren't installed
static const char* const s_fontAliases[][4] = {
    {"arial", "liberation sans", "arimo", "dejavu sans"},
    {"tahoma", "dejavu sans", "liberation sans", "verdana"},
    {"verdana", "dejavu sans", "liberation sans", nullptr},
    {"times new roman", "liberation serif", "tinos", "dejavu serif"},
    {"courier new", "liberation mono", "cousine", "dejavu sans mono"},
    {"consolas", "dejavu sans mono", "liberation mono", "cousine"},
    {"lucida console", "dejavu sans mono", "liberation mono", "cousine"},
};

static bool FontPickAlias(const std::string& family, int weight, FontMatch& match)
{
    for (size_t i = 0; i < sizeof(s_fontAliases) / sizeof(s_fontAliases[0]); i++)
    {
        if (family != s_fontAliases[i][0])
            continue;
        for (int j = 1; j < 4; j++)
            if (s_fontAliases[i][j] && FontPickFace(FontFindFamily(s_fontAliases[i][j]), weight, match))
                return true;
    }
    return false;
}

static bool FontResolve(const char* faceName, int weight, FontMatch& match)
{
    std::string family = FontLower(faceName);
    if (FontPickFace(FontFindFamily(family), weight, match))
        return true;
#if defined(PLATFORM_WINDOWS)
    std::string substitute;
    if (FontSubstitute(family, substitute) && FontPickFace(FontFindFamily(substitute), weight, match))
        return true;
#elif defined(HAVE_FONTCONFIG)
    // fontconfig always has an answer, its own substitution stands in for gdi's mapper
    if (FcInit())
    {
        FcPattern* pattern = FcPatternCreate();
        FcPatternAddString(pattern, FC_FAMILY, (const FcChar8*)faceName);
        FcPatternAddInteger(pattern, FC_WEIGHT, weight > 550 ? FC_WEIGHT_BOLD : FC_WEIGHT_REGULAR);
        FcPatternAddInteger(pattern, FC_SLANT, FC_SLANT_ROMAN);
        FcPatternAddBool(pattern, FC_SCALABLE, FcTrue);
        FcConfigSubstitute(nullptr, pattern, FcMatchPattern);
        FcDefaultSubstitute(pattern);
        FcResult result;
        FcPattern* font = FcFontMatch(nullptr, pattern, &result);
        bool found = false;
        if (font)
        {
            FcChar8* file = nullptr;
            int index = 0, fcWeight = FC_WEIGHT_REGULAR;
            if (FcPatternGetString(font, FC_FILE, 0, &file) == FcResultMatch)
            {
                FcPatternGetInteger(font, FC_INDEX, 0, &index);
                FcPatternGetInteger(font, FC_WEIGHT, 0, &fcWeight);
                match.path = (const char*)file;
                match.index = index;
                match.weight = fcWeight >= FC_WEIGHT_BOLD ? 700 : (fcWeight >= FC_WEIGHT_DEMIBOLD ? 600 : 400);
                found = true;
            }
            FcPatternDestroy(font);
        }
        FcPatternDestroy(pattern);
        if (found)
            return true;
    }
#endif
    if (FontPickAlias(family, weight, match))
        return true;
    // gdi's mapper falls back to arial for an unknown name
    if (family != "arial" && (FontPickFace(FontFindFamily("arial"), weight, match) || FontPickAlias("arial", weight, match)))
        return true;
    return false;
}

bool FontFindFile(const char* faceName, int weight, std::string& path, int& index)
{
    FontMatch match;
    if (!FontResolve(faceName, weight, match))
        return false;
    path = match.path;
    index = match.index;
    return true;
}

// CFontFace

static int FontMulDiv(int a, int b, int c)
{
    if (!c)
        return 0;
    long long product = (long long)a * b;
    long long half = (c < 0 ? -c : c) / 2;
    return (int)((product >= 0) == (c > 0) ? (product + (c > 0 ? half : -half)) / c : (product - (c > 0 ? half : -half)) / c);
}

static int FontBe16(const uint8_t* p)
{
    return (p[0] << 8) | p[1];
}

// the VDMX table gives gdi's ppem for a cell height and the ascent/descent of a size; the records for
// charset 0 are skipped as gdi does (tahoma's). a height under the table's first cell sets limit to its ppem
static bool FontReadVdmx(FT_Face face, int height, int& ppem, int& yMax, int& yMin, int& limit)
{
    FT_ULong length = 0;
    if (FT_Load_Sfnt_Table(face, TTAG_VDMX, 0, nullptr, &length) || length < 6)
        return false;
    std::vector<uint8_t> table(length);
    if (FT_Load_Sfnt_Table(face, TTAG_VDMX, 0, table.data(), &length))
        return false;
    const uint8_t* data = table.data();
    int ratios = FontBe16(data + 4);
    if (6 + ratios * 6 > (int)length)
        return false;
    int offset = -1;
    for (int i = 0; i < ratios; i++)
    {
        const uint8_t* ratio = data + 6 + i * 4;
        if (!ratio[0])
            continue;
        // the screen is square: the any-ratio record or a 1:1 range
        if ((ratio[1] == 0 && ratio[2] == 0 && ratio[3] == 0) || (ratio[1] == 1 && ratio[2] <= 1 && ratio[3] >= 1))
        {
            offset = FontBe16(data + 6 + ratios * 4 + i * 2);
            break;
        }
    }
    if (offset < 0 || offset + 4 > (int)length)
        return false;
    const uint8_t* group = data + offset;
    int records = FontBe16(group), startSize = group[2], endSize = group[3];
    if (offset + 4 + records * 6 > (int)length)
        return false;
    const uint8_t* entries = group + 4;
    if (height > 0)
    {
        for (int i = 0; i < records; i++)
        {
            const uint8_t* entry = entries + i * 6;
            int entryMax = (int16_t)FontBe16(entry + 2), entryMin = (int16_t)FontBe16(entry + 4);
            if (entryMax - entryMin < height)
                continue;
            // the largest size whose cell still fits the height
            if (entryMax - entryMin > height)
            {
                if (i == 0)
                {
                    limit = FontBe16(entry);
                    return false;
                }
                entry -= 6;
            }
            ppem = FontBe16(entry);
            yMax = (int16_t)FontBe16(entry + 2);
            yMin = (int16_t)FontBe16(entry + 4);
            return true;
        }
        return false;
    }
    int size = -height;
    if (size < startSize || size > endSize)
        return false;
    for (int i = 0; i < records; i++)
    {
        const uint8_t* entry = entries + i * 6;
        int entrySize = FontBe16(entry);
        if (entrySize > size)
            return false;
        if (entrySize == size)
        {
            ppem = size;
            yMax = (int16_t)FontBe16(entry + 2);
            yMin = (int16_t)FontBe16(entry + 4);
            return true;
        }
    }
    return false;
}

CFontFace::CFontFace() : m_face(nullptr), m_bSymbol(false), m_bAntialiased(true), m_bSyntheticBold(false)
{
    memset(&m_metrics, 0, sizeof(m_metrics));
}

CFontFace::~CFontFace()
{
    Release();
}

void CFontFace::Release()
{
    if (m_face)
    {
        FT_Done_Face(m_face);
        m_face = nullptr;
    }
    memset(&m_metrics, 0, sizeof(m_metrics));
}

bool CFontFace::Create(int height, int width, int weight, bool symbolCharset, bool antialiased, const char* faceName)
{
    Release();
    FontMatch match;
    if (!FontResolve(faceName && *faceName ? faceName : "Arial", weight, match))
        return false;
    m_face = FontOpenFace(match.path.c_str(), match.index);
    if (!m_face)
        return false;
    m_bSymbol = symbolCharset;
    m_bAntialiased = antialiased;
    // gdi emboldens a face lighter than asked for
    m_bSyntheticBold = weight > 550 && match.weight < 600;

    // unicode is freetype's pick, a symbol font only has its f0xx one
    if (!m_face->charmap)
    {
        for (int i = 0; i < m_face->num_charmaps; i++)
            if (m_face->charmaps[i]->encoding == FT_ENCODING_MS_SYMBOL)
            {
                FT_Set_Charmap(m_face, m_face->charmaps[i]);
                break;
            }
        if (!m_face->charmap && m_face->num_charmaps)
            FT_Set_Charmap(m_face, m_face->charmaps[0]);
    }

    TT_OS2* os2 = (TT_OS2*)FT_Get_Sfnt_Table(m_face, FT_SFNT_OS2);
    TT_HoriHeader* hhea = (TT_HoriHeader*)FT_Get_Sfnt_Table(m_face, FT_SFNT_HHEA);
    bool hasOs2 = os2 && os2->version != 0xffff;
    int unitsPerEm = m_face->units_per_EM ? m_face->units_per_EM : 2048;
    int winAscent, winDescent;
    // gdi reads the win metrics signed: samp's gtaweap3/sampaux3 have a negative descent (65507 = -29)
    // with every glyph above the baseline, unsigned they made a ~2px em
    if (hasOs2 && (int16_t)os2->usWinAscent + (int16_t)os2->usWinDescent > 0)
    {
        winAscent = (int16_t)os2->usWinAscent;
        winDescent = (int16_t)os2->usWinDescent;
    }
    else if (hhea && hhea->Ascender - hhea->Descender > 0)
    {
        winAscent = hhea->Ascender;
        winDescent = -hhea->Descender;
    }
    else
    {
        winAscent = unitsPerEm;
        winDescent = 0;
    }
    // gdi's default for a zero height
    if (height == 0)
        height = 16;

    // negative heights are the em, positive ones the cell (ascent + descent)
    int ppem = 0, yMax = 0, yMin = 0, limit = 0x7fff;
    bool vdmx = FontReadVdmx(m_face, height, ppem, yMax, yMin, limit);
    if (!vdmx && height < 0)
        ppem = -height;
    else if (!vdmx)
    {
        // the largest em whose rounded ascent and descent fit the cell, metrics scaled from the cell in 16.16
        // (measured against gdi: tahoma at 20 is em 16 with 17/3)
        ppem = FontMulDiv(unitsPerEm, height, winAscent + winDescent) + 2;
        if (ppem >= limit)
            ppem = limit - 1;
        while (ppem > 1 && FontMulDiv(winAscent, ppem, unitsPerEm) + FontMulDiv(winDescent, ppem, unitsPerEm) > height)
            ppem--;
    }
    if (ppem < 1)
        ppem = 1;
    // a width scales the em horizontally so the average character is that wide
    int ppemX = ppem;
    if (width > 0 && hasOs2 && os2->xAvgCharWidth > 0)
        ppemX = (int)((long long)width * unitsPerEm / os2->xAvgCharWidth);
    if (ppemX < 1)
        ppemX = 1;
    FT_Set_Pixel_Sizes(m_face, (FT_UInt)ppemX, (FT_UInt)ppem);

    if (vdmx)
    {
        m_metrics.ascent = yMax;
        m_metrics.descent = -yMin;
    }
    else if (height > 0)
    {
        long long scale = ((long long)height << 16) / (winAscent + winDescent);
        m_metrics.ascent = (int)((winAscent * scale + 0x8000) >> 16);
        m_metrics.descent = (int)((winDescent * scale + 0x8000) >> 16);
    }
    else
    {
        m_metrics.ascent = FontMulDiv(winAscent, ppem, unitsPerEm);
        m_metrics.descent = FontMulDiv(winDescent, ppem, unitsPerEm);
    }
    m_metrics.height = m_metrics.ascent + m_metrics.descent;
    m_metrics.internalLeading = m_metrics.height > ppem ? m_metrics.height - ppem : 0;
    if (width > 0)
        m_metrics.aveCharWidth = width;
    else if (hasOs2 && os2->xAvgCharWidth > 0)
        m_metrics.aveCharWidth = FontMulDiv(os2->xAvgCharWidth, ppemX, unitsPerEm);
    else
    {
        FontFaceGlyph glyph;
        m_metrics.aveCharWidth = RenderGlyph('x', glyph) ? glyph.advance : ppemX / 2;
    }
    if (m_bSyntheticBold)
        m_metrics.aveCharWidth++;
    return true;
}

unsigned int CFontFace::GetGlyphIndex(uint32_t codepoint)
{
    FT_UInt index = FT_Get_Char_Index(m_face, codepoint);
    // symbol fonts keep their glyphs in the f0xx private range
    if (!index && m_bSymbol && codepoint < 0x100)
        index = FT_Get_Char_Index(m_face, 0xf000 | codepoint);
    return index;
}

bool CFontFace::RenderGlyph(uint32_t codepoint, FontFaceGlyph& glyph)
{
    memset(&glyph, 0, sizeof(glyph));
    if (!m_face)
        return false;
    if (FT_Load_Glyph(m_face, GetGlyphIndex(codepoint), m_bAntialiased ? FT_LOAD_TARGET_NORMAL : FT_LOAD_TARGET_MONO))
        return false;
    FT_GlyphSlot slot = m_face->glyph;
    glyph.advance = (int)((slot->advance.x + 32) >> 6);
    if (m_bSyntheticBold)
        glyph.advance++;
    if (slot->format != FT_GLYPH_FORMAT_BITMAP && FT_Render_Glyph(slot, m_bAntialiased ? FT_RENDER_MODE_NORMAL : FT_RENDER_MODE_MONO))
        return false;
    const FT_Bitmap& bitmap = slot->bitmap;
    glyph.width = (int)bitmap.width;
    glyph.height = (int)bitmap.rows;
    glyph.pitch = glyph.width;
    glyph.originX = slot->bitmap_left;
    glyph.originY = slot->bitmap_top;
    m_coverage.resize((size_t)glyph.width * glyph.height + 1);
    int pitch = bitmap.pitch < 0 ? -bitmap.pitch : bitmap.pitch;
    for (int y = 0; y < glyph.height; y++)
    {
        const uint8_t* row = bitmap.buffer + (size_t)y * pitch;
        uint8_t* out = m_coverage.data() + (size_t)y * glyph.width;
        for (int x = 0; x < glyph.width; x++)
        {
            switch (bitmap.pixel_mode)
            {
                case FT_PIXEL_MODE_MONO:
                    out[x] = (row[x >> 3] & (0x80 >> (x & 7))) ? 255 : 0;
                    break;
                case FT_PIXEL_MODE_GRAY:
                    out[x] = bitmap.num_grays == 256 || bitmap.num_grays < 2 ? row[x] : (uint8_t)(row[x] * 255 / (bitmap.num_grays - 1));
                    break;
                case FT_PIXEL_MODE_BGRA:
                    out[x] = row[x * 4 + 3];
                    break;
                default:
                    out[x] = 0;
                    break;
            }
        }
    }
    // gdi's simulated bold overstrikes the glyph a pixel to the right
    if (m_bSyntheticBold && glyph.width > 0)
    {
        std::vector<uint8_t> source(m_coverage.begin(), m_coverage.begin() + (size_t)glyph.width * glyph.height);
        int width = glyph.width + 1;
        m_coverage.assign((size_t)width * glyph.height + 1, 0);
        for (int y = 0; y < glyph.height; y++)
            for (int x = 0; x < width; x++)
            {
                int left = x > 0 ? source[(size_t)y * glyph.width + x - 1] : 0;
                int right = x < glyph.width ? source[(size_t)y * glyph.width + x] : 0;
                m_coverage[(size_t)y * width + x] = (uint8_t)(left > right ? left : right);
            }
        glyph.width = glyph.pitch = width;
    }
    glyph.coverage = m_coverage.data();
    return true;
}
