#include "StartupLog.h"

#include "../Core/Charset.h"
#include "../Core/Console.h"
#include "../Core/CpuInfo.h"
#include "../Core/Exceptions.h"
#include "../Core/FileMgr.h"
#include "../Core/Log.h"
#include "../Core/Platform/platform.h"
#include "../Core/Threading/JobManager.h"
#include "../ModLoader/ModLoader.h"

#include <SDL3/SDL.h>
#include <buildinfo.h>
#include <chrono>
#include <stdexcept>

#include <ctime>
#include <stdlib.h>
#include <string.h>
#include <string>

using Days = std::chrono::duration<int32, std::ratio<86400>>;

// the first build's day, the number counts the days since
const int32 FIRST_BUILD_YEAR = 2006;
const int32 FIRST_BUILD_MONTH = 5;
const int32 FIRST_BUILD_DAY = 9;

const char* const aMonthNames[12] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};

// console.log, console2.log and on for the copies that run at once
static std::string AcquireLogPath()
{
    std::string name = "console.log";
    for (int32 i = 2; !AcquireName(("ReSAMP " + name).c_str()); i++)
        name = "console" + std::to_string(i) + ".log";
    return std::string(CFileMgr::GetUserDirectory()) + PATH_SEPARATOR_STRING + name;
}

// "crash [fault|fatal|throw|abort]": tries the handler out
static void CmdCrash(const char* params)
{
    if (!strcmp(params, "fatal"))
        FatalError("crash command: a fatal error");
    if (!strcmp(params, "throw"))
        throw std::runtime_error("crash command: a thrown exception");
    if (!strcmp(params, "abort"))
        abort();
    volatile int* volatile pNull = nullptr;
    *pNull = 0;
}

void StartLog()
{
    std::string path = AcquireLogPath();
    CLog::Open(path.c_str());
    ExceptionsInstall(path.c_str(), "GTA: San Andreas");
    CConsole::AddCommand("crash", "crash the game to test the crash handler: crash [fault|fatal|throw|abort]", CmdCrash, true);
}

// the days since the first build's, noon keeps a daylight saving shift off the day
static int32 GetBuildNumber()
{
    std::tm first = {};
    first.tm_year = FIRST_BUILD_YEAR - 1900;
    first.tm_mon = FIRST_BUILD_MONTH - 1;
    first.tm_mday = FIRST_BUILD_DAY;
    first.tm_hour = 12;
    std::tm build = first;
    build.tm_year = BUILD_YEAR - 1900;
    build.tm_mon = BUILD_MONTH - 1;
    build.tm_mday = BUILD_DAY;
    auto days = std::chrono::system_clock::from_time_t(std::mktime(&build)) - std::chrono::system_clock::from_time_t(std::mktime(&first));
    return std::chrono::round<Days>(days).count();
}

void LogStartup(int argc, char** argv)
{
#if defined(RELEASE_BUILD)
    const char* config = "Release";
#elif defined(MIXED_BUILD)
    const char* config = "Mixed";
#else
    const char* config = "Debug";
#endif
#ifdef PLATFORM_WINDOWS
    const char* system = "Windows";
#elif defined(PLATFORM_MACOS)
    const char* system = "macOS";
#elif defined(PLATFORM_ANDROID)
    const char* system = "Android";
#else
    const char* system = "Linux";
#endif
    CLog::Print("gta_sa %s build %d, %s %d %d (%s %d-bit, Vulkan)", config, GetBuildNumber(), aMonthNames[BUILD_MONTH - 1], BUILD_DAY, BUILD_YEAR, system, (int)sizeof(void*) * 8);
    CLog::Print("commit[%s] branch[%s]", BUILD_COMMIT, BUILD_BRANCH);

    std::string commandLine;
    for (int32 i = 1; i < argc; i++)
    {
        if (!commandLine.empty())
            commandLine += ' ';
        bool bHidden = i > 1 && strcmp(argv[i - 1], "-z") == 0;
        commandLine += bHidden ? "***" : argv[i];
    }
    CLog::Print("command line: %s", commandLine.c_str());
    CLog::Print("");

    char path[GAME_MAX_PATH * UTF8_MAX_CHAR + 1];
    SystemToUtf8(CFileMgr::GetRootDirectory(), path, sizeof(path));
    CLog::Print("* game folder: %s", path);
    SystemToUtf8(CFileMgr::GetUserDirectory(), path, sizeof(path));
    CLog::Print("* user files: %s", path);
    if (CModLoader::IsPresent())
    {
        SystemToUtf8(CModLoader::GetRootPath().c_str(), path, sizeof(path));
        CLog::Print("* mod loader: %s, %d mods", path, (int)CModLoader::GetActiveMods().size());
    }
}

void LogRenderDevice()
{
    CLog::Print("");
    CLog::Print("* CPU: %s, %d threads", CCpuInfo::GetName(), CCpuInfo::GetNumThreads());
    CLog::Print("* workers: %d", CJobManager::GetNumThreads() - 1);
    if (*CCpuInfo::GetInstructionSets())
        CLog::Print("* instruction sets: %s", CCpuInfo::GetInstructionSets());
    rw::vk::DeviceInfo info;
    rw::vk::getDeviceInfo(&info);
    CLog::Print("* GPU [vendor:%04X]-[device:%04X]: %s", info.vendorId, info.deviceId, info.name);
    // vulkan.h's VK_API_VERSION_ packing, the header isn't in the game's
    CLog::Print("* driver: %s, vulkan %u.%u.%u", info.driver, (info.apiVersion >> 22) & 0x7F, (info.apiVersion >> 12) & 0x3FF, info.apiVersion & 0xFFF);
    CLog::Print("* video memory: %u mb", (uint32)(info.memory / (1024 * 1024)));
    CLog::Print("* RAM: %d mb", SDL_GetSystemRAM());
    CLog::Print("");
}
