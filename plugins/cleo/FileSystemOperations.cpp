// cleo's FileSystemOperations plugin, on std::filesystem
#include "Cleo.h"

#include <filesystem>
#include <system_error>

namespace fs = std::filesystem;

static fs::path ReadPath(CScript* pScript)
{
    char path[MAX_STRING_ARG + 1];
    char resolved[MAX_RESOLVED_PATH];
    ReadStringArg(pScript, path, sizeof(path));
    return fs::path(ResolvePath(path, resolved, sizeof(resolved)));
}

// 0B00=1,delete_file %1d% //IF and SET
static int8 CmdDeleteFile(CScript* pScript)
{
    fs::path path = ReadPath(pScript);
    std::error_code error;
    // DeleteFile takes no folder, nor a read-only file
    bool bResult = fs::is_regular_file(path, error) && fs::remove(path, error);
    SetCondition(pScript, bResult);
    return 0;
}

// 0B01=2,delete_directory %1d% with_all_files_and_subdirectories %2d% //IF and SET
static int8 CmdDeleteDirectory(CScript* pScript)
{
    fs::path path = ReadPath(pScript);
    bool bAll = ReadInt(pScript) != 0;
    std::error_code error;
    bool bResult = false;
    if (fs::is_directory(path, error))
    {
        if (bAll)
            bResult = fs::remove_all(path, error) > 0 && !error;
        else
            bResult = fs::remove(path, error);
    }
    SetCondition(pScript, bResult);
    return 0;
}

// MoveFile: not over something that's there
static bool Move(const fs::path& from, const fs::path& to)
{
    std::error_code error;
    if (fs::exists(to, error))
        return false;
    fs::rename(from, to, error);
    return !error;
}

// 0B02=2,move_file %1d% to %2d% //IF and SET
static int8 CmdMoveFile(CScript* pScript)
{
    fs::path from = ReadPath(pScript);
    fs::path to = ReadPath(pScript);
    std::error_code error;
    bool bResult = fs::is_regular_file(from, error) && Move(from, to);
    SetCondition(pScript, bResult);
    return 0;
}

// 0B03=2,move_directory %1d% to %2d% //IF and SET
static int8 CmdMoveDirectory(CScript* pScript)
{
    fs::path from = ReadPath(pScript);
    fs::path to = ReadPath(pScript);
    std::error_code error;
    bool bResult = fs::is_directory(from, error) && Move(from, to);
    SetCondition(pScript, bResult);
    return 0;
}

// 0B04=2,copy_file %1d% to %2d% //IF and SET
static int8 CmdCopyFile(CScript* pScript)
{
    fs::path from = ReadPath(pScript);
    fs::path to = ReadPath(pScript);
    std::error_code error;
    bool bResult = fs::is_regular_file(from, error) && fs::copy_file(from, to, fs::copy_options::overwrite_existing, error);
    SetCondition(pScript, bResult);
    return 0;
}

// 0B05=2,copy_directory %1d% to %2d% //IF and SET
static int8 CmdCopyDirectory(CScript* pScript)
{
    fs::path from = ReadPath(pScript);
    fs::path to = ReadPath(pScript);
    std::error_code error;
    // the new folder has to be made, as the plugin's CreateDirectory did
    bool bResult = fs::is_directory(from, error) && fs::create_directory(to, error);
    if (bResult)
    {
        fs::copy(from, to, fs::copy_options::recursive | fs::copy_options::overwrite_existing, error);
        bResult = !error;
    }
    SetCondition(pScript, bResult);
    return 0;
}

void RegisterFileSystemOperationsCommands()
{
    g_scripts->RegisterCommand(0x0B00, CmdDeleteFile, false);
    g_scripts->RegisterCommand(0x0B01, CmdDeleteDirectory, false);
    g_scripts->RegisterCommand(0x0B02, CmdMoveFile, false);
    g_scripts->RegisterCommand(0x0B03, CmdMoveDirectory, false);
    g_scripts->RegisterCommand(0x0B04, CmdCopyFile, false);
    g_scripts->RegisterCommand(0x0B05, CmdCopyDirectory, false);
}
