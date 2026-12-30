#include "platform.h"

#include <chrono>
#include <condition_variable>
#include <mach-o/dyld.h>
#include <mach/mach.h>
#include <malloc/malloc.h>
#include <mutex>
#include <pthread.h>
#include <strings.h>
#include <unistd.h>

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <sys/sysctl.h>
#include <sys/ucontext.h>
#include <vector>

// apple's sdk has it, a cross compiler's own headers don't
#if __has_include(<CoreServices/CoreServices.h>)
#define HAVE_FSEVENTS
#include <CoreServices/CoreServices.h>
#endif

bool DebuggerAttached()
{
    int name[4] = {CTL_KERN, KERN_PROC, KERN_PROC_PID, getpid()};
    struct kinfo_proc info;
    size_t size = sizeof(info);
    memset(&info, 0, sizeof(info));
    return sysctl(name, 4, &info, &size, NULL, 0) == 0 && (info.kp_proc.p_flag & P_TRACED) != 0;
}

void SetAppDefaults()
{
#if defined(HAVE_FSEVENTS)
    // sdl turns the accents menu on, with text input always on it came up over held wasd
    CFPreferencesSetAppValue(CFSTR("ApplePressAndHoldEnabled"), kCFBooleanFalse, kCFPreferencesCurrentApplication);
    // the network has to run while the window is covered
    CFPreferencesSetAppValue(CFSTR("NSAppSleepDisabled"), kCFBooleanTrue, kCFPreferencesCurrentApplication);
#endif
}

#if defined(HAVE_FSEVENTS)

struct DirectoryWatcher
{
    FSEventStreamRef stream;
    dispatch_queue_t queue;            // the stream's callback runs there
    std::string path;                  // the real one, fsevents' paths start with it
    std::mutex mutex;
    std::condition_variable changed;
    std::vector<std::string> changes;            // relative paths
    bool lost;                                   // there were too many to tell
    bool gone;
    bool stopped;
};

static const FSEventStreamEventFlags EVENTS_LOST = kFSEventStreamEventFlagMustScanSubDirs | kFSEventStreamEventFlagUserDropped | kFSEventStreamEventFlagKernelDropped;
static const FSEventStreamEventFlags EVENTS_ENTRY = kFSEventStreamEventFlagItemCreated | kFSEventStreamEventFlagItemRemoved | kFSEventStreamEventFlagItemRenamed;

static void OnFileEvents(ConstFSEventStreamRef stream, void* userdata, size_t count, void* eventPaths, const FSEventStreamEventFlags* flags, const FSEventStreamEventId* ids)
{
    DirectoryWatcher* watcher = (DirectoryWatcher*)userdata;
    const char* const* paths = (const char* const*)eventPaths;
    std::lock_guard<std::mutex> lock(watcher->mutex);
    bool any = false;

    for (size_t i = 0; i < count; i++)
    {
        if (flags[i] & kFSEventStreamEventFlagRootChanged)
        {
            watcher->gone = any = true;
            continue;
        }
        if (flags[i] & EVENTS_LOST)
        {
            watcher->lost = any = true;
            continue;
        }
        if ((flags[i] & kFSEventStreamEventFlagItemIsDir) && !(flags[i] & EVENTS_ENTRY))
            continue;

        const char* path = paths[i];
        size_t length = watcher->path.size();
        if (strncasecmp(path, watcher->path.c_str(), length) != 0 || (path[length] != '/' && path[length] != '\0'))
        {
            // named another way, it can't be told
            watcher->lost = any = true;
            continue;
        }
        path += length;
        while (*path == '/')
            path++;
        if (!*path)
            continue;
        watcher->changes.push_back(path);
        any = true;
    }
    if (any)
        watcher->changed.notify_all();
}

DirectoryWatcher* OpenDirectoryWatcher(const char* path)
{
    char resolved[MAX_RESOLVED_PATH];
    char real[PATH_MAX];
    if (!realpath(ResolveGamePath(path, resolved, sizeof(resolved)), real) || GetPathType(real) != PATH_DIRECTORY)
        return NULL;

    CFStringRef folder = CFStringCreateWithFileSystemRepresentation(NULL, real);
    if (!folder)
        return NULL;
    CFArrayRef folders = CFArrayCreate(NULL, (const void**)&folder, 1, &kCFTypeArrayCallBacks);
    CFRelease(folder);

    DirectoryWatcher* watcher = new DirectoryWatcher;
    watcher->path = real;
    watcher->lost = watcher->gone = watcher->stopped = false;

    FSEventStreamContext context = {0, watcher, NULL, NULL, NULL};
    watcher->stream = FSEventStreamCreate(NULL, OnFileEvents, &context, folders, kFSEventStreamEventIdSinceNow, 0.1,
                                          kFSEventStreamCreateFlagFileEvents | kFSEventStreamCreateFlagWatchRoot | kFSEventStreamCreateFlagNoDefer);
    CFRelease(folders);
    if (!watcher->stream)
    {
        delete watcher;
        return NULL;
    }
    watcher->queue = dispatch_queue_create("directory watcher", NULL);
    FSEventStreamSetDispatchQueue(watcher->stream, watcher->queue);
    if (!FSEventStreamStart(watcher->stream))
    {
        FSEventStreamInvalidate(watcher->stream);
        FSEventStreamRelease(watcher->stream);
        dispatch_release(watcher->queue);
        delete watcher;
        return NULL;
    }
    return watcher;
}

eWatchResult WaitDirectoryWatcher(DirectoryWatcher* watcher, int32_t timeoutMs, DirectoryChangeCallback callback, void* userdata)
{
    std::vector<std::string> changes;
    bool lost, gone;
    {
        std::unique_lock<std::mutex> lock(watcher->mutex);
        auto isReady = [watcher] { return watcher->stopped || watcher->gone || watcher->lost || !watcher->changes.empty(); };
        if (timeoutMs < 0)
            watcher->changed.wait(lock, isReady);
        else if (!watcher->changed.wait_for(lock, std::chrono::milliseconds(timeoutMs), isReady))
            return WATCH_TIMEOUT;
        // the stop first, it wins over changes
        if (watcher->stopped)
            return WATCH_STOPPED;
        changes.swap(watcher->changes);
        lost = watcher->lost;
        gone = watcher->gone;
        watcher->lost = false;
    }

    for (const std::string& path : changes)
        callback(userdata, path.c_str());
    if (lost || gone)
        callback(userdata, NULL);
    return gone ? WATCH_FAILED : WATCH_CHANGES;
}

void StopDirectoryWatcher(DirectoryWatcher* watcher)
{
    std::lock_guard<std::mutex> lock(watcher->mutex);
    watcher->stopped = true;
    watcher->changed.notify_all();
}

void CloseDirectoryWatcher(DirectoryWatcher* watcher)
{
    FSEventStreamStop(watcher->stream);
    FSEventStreamInvalidate(watcher->stream);
    FSEventStreamRelease(watcher->stream);
    // a callback may still be running there
    dispatch_sync_f(watcher->queue, NULL, [](void*) {});
    dispatch_release(watcher->queue);
    delete watcher;
}

#else

DirectoryWatcher* OpenDirectoryWatcher(const char* path)
{
    return NULL;
}

eWatchResult WaitDirectoryWatcher(DirectoryWatcher* watcher, int32_t timeoutMs, DirectoryChangeCallback callback, void* userdata)
{
    return WATCH_FAILED;
}

void StopDirectoryWatcher(DirectoryWatcher* watcher) {}

void CloseDirectoryWatcher(DirectoryWatcher* watcher) {}

#endif

static bool GetTaskMemory(task_vm_info_data_t* info)
{
    mach_msg_type_number_t count = TASK_VM_INFO_COUNT;
    memset(info, 0, sizeof(*info));
    return task_info(mach_task_self(), TASK_VM_INFO, (task_info_t)info, &count) == KERN_SUCCESS;
}

int32_t GetNumPhysicalCores()
{
    int32_t cores = 0;
    size_t size = sizeof(cores);
    if (sysctlbyname("hw.physicalcpu", &cores, &size, NULL, 0) != 0 || cores < 1)
        return 1;
    return cores;
}

void SetCurrentThreadName(const char* name)
{
    pthread_setname_np(name);
}

size_t GetMemoryBlockSize(void* memory)
{
    return malloc_size(memory);
}

bool GetProcessMemory(uint64_t* committed, uint64_t* resident)
{
    task_vm_info_data_t info;
    if (!GetTaskMemory(&info))
        return false;
    // the footprint (the activity monitor's memory) stands for windows' committed private bytes
    *committed = info.phys_footprint;
    *resident = info.resident_size;
    return true;
}

bool IsMemoryReadable(const void* memory, size_t size)
{
    // the kernel's copy fails rather than faulting on what can't be read
    char buffer[256];
    const char* p = (const char*)memory;
    while (size > 0)
    {
        vm_size_t chunk = size < sizeof(buffer) ? size : sizeof(buffer);
        vm_size_t copied = 0;
        if (vm_read_overwrite(mach_task_self(), (vm_address_t)p, chunk, (vm_address_t)buffer, &copied) != KERN_SUCCESS || copied != chunk)
            return false;
        p += chunk;
        size -= chunk;
    }
    return true;
}

const char* CrashProcessName()
{
    return getprogname();
}

const void* CrashInstruction(const void* userContext)
{
    const ucontext_t* context = (const ucontext_t*)userContext;
#if defined(ARCH_ARM64)
    return (const void*)context->uc_mcontext->__ss.__pc;
#else
    return (const void*)context->uc_mcontext->__ss.__rip;
#endif
}

void CrashWriteRegisters(FILE* file, const void* userContext)
{
    const auto& r = ((const ucontext_t*)userContext)->uc_mcontext->__ss;
#if defined(ARCH_ARM64)
    for (int i = 0; i < 29; i++)
        fprintf(file, "X%-2d: %016llx%s", i, r.__x[i], i % 3 == 2 ? "\n" : "    ");
    fprintf(file, "FP:  %016llx\n", r.__fp);
    fprintf(file, "LR:  %016llx    SP:  %016llx    PC:  %016llx    CPSR: %08x\n", r.__lr, r.__sp, r.__pc, r.__cpsr);
#else
    fprintf(file, "RAX: %016llx    RBX: %016llx    RCX: %016llx\n", r.__rax, r.__rbx, r.__rcx);
    fprintf(file, "RDX: %016llx    RSI: %016llx    RDI: %016llx\n", r.__rdx, r.__rsi, r.__rdi);
    fprintf(file, "RBP: %016llx    RSP: %016llx    RIP: %016llx\n", r.__rbp, r.__rsp, r.__rip);
    fprintf(file, "R8:  %016llx    R9:  %016llx    R10: %016llx\n", r.__r8, r.__r9, r.__r10);
    fprintf(file, "R11: %016llx    R12: %016llx    R13: %016llx\n", r.__r11, r.__r12, r.__r13);
    fprintf(file, "R14: %016llx    R15: %016llx    RFlags: %08llx\n", r.__r14, r.__r15, r.__rflags);
#endif
}

void CrashWriteModules(FILE* file)
{
    for (uint32_t i = 0; i < _dyld_image_count(); i++)
        fprintf(file, "%s    %p\n", _dyld_get_image_name(i), (const void*)_dyld_get_image_header(i));
}
