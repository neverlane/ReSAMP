#include "startuplog.h"

#include "../Core/FileMgr.h"
#include "../GUI/console.h"
#include "../ModLoader/ModLoader.h"
#include "app.h"

#include <SDL3/SDL.h>
#include <buildinfo.h>
#include <chrono>

#include <ctime>
#include <string>

#if defined(_M_X64) || defined(_M_IX86) || defined(__x86_64__) || defined(__i386__)
#define HAVE_CPUID
#ifdef _MSC_VER
#include <intrin.h>
#else
#include <cpuid.h>
#endif
#endif

#if defined(__APPLE__)
#include <sys/sysctl.h>
#endif

namespace
{
using Days = std::chrono::duration<int32, std::ratio<86400>>;

// the first build's day, the number counts the days since
const int32 FIRST_BUILD_YEAR = 2006;
const int32 FIRST_BUILD_MONTH = 5;
const int32 FIRST_BUILD_DAY = 9;

const char* const aMonthNames[12] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
} // namespace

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

static void GetCpuName(char* name, size_t size)
{
    snprintf(name, size, "unknown");
#if defined(__APPLE__)
    // the arm64 ones have no cpuid, the kernel knows the name for all of them
    size_t len = size;
    if (sysctlbyname("machdep.cpu.brand_string", name, &len, NULL, 0) == 0 && len > 1)
        return;
    snprintf(name, size, "unknown");
#endif
#ifdef HAVE_CPUID
    uint32 regs[13] = {};
#ifdef _MSC_VER
    int info[4];
    __cpuid(info, 0x80000000);
    if ((uint32)info[0] < 0x80000004)
        return;
    for (int32 i = 0; i < 3; i++)
        __cpuid((int*)&regs[i * 4], 0x80000002 + i);
#else
    if (__get_cpuid_max(0x80000000, NULL) < 0x80000004)
        return;
    for (int32 i = 0; i < 3; i++)
        __get_cpuid(0x80000002 + i, &regs[i * 4], &regs[i * 4 + 1], &regs[i * 4 + 2], &regs[i * 4 + 3]);
#endif
    // intel's has spaces ahead
    const char* brand = (const char*)regs;
    while (*brand == ' ')
        brand++;
    if (*brand)
        snprintf(name, size, "%s", brand);
#endif
}

void LogStartup(int argc, char** argv)
{
#ifdef NDEBUG
    const char* config = "Release";
#else
    const char* config = "Debug";
#endif
#ifdef _WIN32
    const char* system = "Windows";
#elif defined(__APPLE__)
    const char* system = "macOS";
#else
    const char* system = "Linux";
#endif
#ifdef RW_VULKAN
    const char* renderer = "Vulkan";
#elif defined(RW_METAL)
    const char* renderer = "Metal";
#else
    const char* renderer = "OpenGL";
#endif
    CConsole::Print("gta_sa %s build %d, %s %d %d (%s %d-bit, %s)", config, GetBuildNumber(), aMonthNames[BUILD_MONTH - 1], BUILD_DAY, BUILD_YEAR, system, (int)sizeof(void*) * 8,
                    renderer);
    CConsole::Print("commit[%s] branch[%s]", BUILD_COMMIT, BUILD_BRANCH);

    // the server's password stays out of the log
    std::string commandLine;
    for (int32 i = 1; i < argc; i++)
    {
        if (!commandLine.empty())
            commandLine += ' ';
        bool bHidden = i > 1 && strcmp(argv[i - 1], "-z") == 0;
        commandLine += bHidden ? "***" : argv[i];
    }
    CConsole::Print("command line: %s", commandLine.c_str());
    CConsole::Print("");

    CConsole::Print("* game folder: %s", CFileMgr::GetRootDirectory());
    CConsole::Print("* user files: %s", InitUserDirectories());
    if (CModLoader::IsPresent())
        CConsole::Print("* mod loader: %s, %d mods", CModLoader::GetRootPath().c_str(), (int)CModLoader::GetActiveMods().size());
}

void LogRenderDevice()
{
    char cpuName[64];
    GetCpuName(cpuName, sizeof(cpuName));
    CConsole::Print("");
    CConsole::Print("* CPU: %s", cpuName);
#ifdef RW_VULKAN
    rw::vk::DeviceInfo info;
    rw::vk::getDeviceInfo(&info);
    CConsole::Print("* GPU [vendor:%04X]-[device:%04X]: %s", info.vendorId, info.deviceId, info.name);
    // vulkan.h's VK_API_VERSION_ packing, the header isn't in the game's
    CConsole::Print("* driver: %s, vulkan %u.%u.%u", info.driver, (info.apiVersion >> 22) & 0x7F, (info.apiVersion >> 12) & 0x3FF, info.apiVersion & 0xFFF);
    CConsole::Print("* video memory: %u mb", (uint32)(info.memory / (1024 * 1024)));
#elif defined(RW_GL3)
    rw::gl3::DeviceInfo info;
    rw::gl3::getDeviceInfo(&info);
    CConsole::Print("* GPU: %s (%s)", info.name ? info.name : "unknown", info.vendor ? info.vendor : "unknown");
    CConsole::Print("* driver: opengl %s", info.version ? info.version : "unknown");
#endif
    CConsole::Print("* RAM: %d mb", SDL_GetSystemRAM());
    CConsole::Print("");
}
