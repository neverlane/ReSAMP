#include "platform.h"

#include <SDL3/SDL.h>
#include <dirent.h>
#include <dlfcn.h>
#include <execinfo.h>
#include <fcntl.h>
#include <mach/mach.h>
#include <poll.h>
#include <signal.h>
#include <setjmp.h>
#include <sys/event.h>
#include <sys/stat.h>
#include <sys/sysctl.h>
#include <unistd.h>

#include <string>
#include <unordered_map>

bool DebuggerAttached()
{
    int mib[4] = {CTL_KERN, KERN_PROC, KERN_PROC_PID, getpid()};
    struct kinfo_proc info{};
    size_t size = sizeof(info);
    if (sysctl(mib, 4, &info, &size, NULL, 0) != 0)
        return false;
    return (info.kp_proc.p_flag & P_TRACED) != 0;
}

struct DirectoryWatcher
{
    int kq;
    int stopRead;
    int stopWrite;
    int dir;
    std::string path;
};

DirectoryWatcher* OpenDirectoryWatcher(const char* path)
{
    char resolved[MAX_RESOLVED_PATH];
    path = ResolveGamePath(path, resolved, sizeof(resolved));
    int dir = open(path, O_RDONLY);
    if (dir < 0)
        return NULL;
    int kq = kqueue();
    int stopPipe[2];
    int stop = pipe(stopPipe) == 0 ? 0 : -1;
    if (kq < 0 || stop < 0)
    {
        if (kq >= 0) close(kq);
        if (stop >= 0) { close(stopPipe[0]); close(stopPipe[1]); }
        close(dir);
        return NULL;
    }
    struct kevent events[2];
    EV_SET(&events[0], dir, EVFILT_VNODE, EV_ADD | EV_CLEAR, NOTE_WRITE | NOTE_DELETE | NOTE_RENAME | NOTE_ATTRIB, 0, NULL);
    EV_SET(&events[1], stopPipe[0], EVFILT_READ, EV_ADD, 0, 0, NULL);
    if (kevent(kq, events, 2, NULL, 0, NULL) < 0)
    {
        close(kq); close(stop); close(dir); return NULL;
    }
    DirectoryWatcher* watcher = new DirectoryWatcher;
    watcher->kq = kq;
    watcher->stopRead = stopPipe[0];
    watcher->stopWrite = stopPipe[1];
    watcher->dir = dir;
    watcher->path = path;
    return watcher;
}

eWatchResult WaitDirectoryWatcher(DirectoryWatcher* watcher, int32_t timeoutMs, DirectoryChangeCallback callback, void* userdata)
{
    struct kevent event;
    struct timespec timeout;
    struct timespec* ptimeout = NULL;
    if (timeoutMs >= 0)
    {
        timeout.tv_sec = timeoutMs / 1000;
        timeout.tv_nsec = (timeoutMs % 1000) * 1000000;
        ptimeout = &timeout;
    }
    int result = kevent(watcher->kq, NULL, 0, &event, 1, ptimeout);
    if (result == 0)
        return WATCH_TIMEOUT;
    if (result < 0)
        return WATCH_FAILED;
    if ((int)event.ident == watcher->stopRead)
        return WATCH_STOPPED;
    callback(userdata, NULL);
    return WATCH_CHANGES;
}

void StopDirectoryWatcher(DirectoryWatcher* watcher)
{
    uint8_t one = 1;
    write(watcher->stopWrite, &one, sizeof(one));
}

void CloseDirectoryWatcher(DirectoryWatcher* watcher)
{
    close(watcher->kq);
    close(watcher->stopRead);
    close(watcher->stopWrite);
    close(watcher->dir);
    delete watcher;
}

bool GetProcessMemory(uint64_t* committed, uint64_t* resident)
{
    mach_task_basic_info_data_t info{};
    mach_msg_type_number_t count = MACH_TASK_BASIC_INFO_COUNT;
    if (task_info(mach_task_self(), MACH_TASK_BASIC_INFO, (task_info_t)&info, &count) != KERN_SUCCESS)
        return false;
    *committed = info.virtual_size;
    *resident = info.resident_size;
    return true;
}

bool IsMemoryReadable(const void* memory, size_t size)
{
    if (!size) return true;
    mach_msg_type_number_t readSize = 0;
    vm_offset_t data = 0;
    kern_return_t result = vm_read(mach_task_self(), (vm_address_t)memory, size, &data, &readSize);
    if (result == KERN_SUCCESS) vm_deallocate(mach_task_self(), data, readSize);
    return result == KERN_SUCCESS && readSize == size;
}

size_t GetProcessMemoryUsage()
{
    uint64_t committed = 0, resident = 0;
    return GetProcessMemory(&committed, &resident) ? (size_t)resident : 0;
}

void SetDebugOutputHandler(DebugOutputProc) {}

static char s_crashPath[GAME_MAX_PATH];

static void CrashHandler(int signalNumber, siginfo_t* info, void*)
{
    FILE* file = fopen(s_crashPath, "a");
    if (file)
    {
        fprintf(file, "\n%s caught signal %d at %p\n", getprogname(), signalNumber, info->si_addr);
        void* frames[64];
        int count = backtrace(frames, 64);
        backtrace_symbols_fd(frames, count, fileno(file));
        fclose(file);
    }
    ::signal(signalNumber, SIG_DFL);
    raise(signalNumber);
}

void InstallCrashHandler(const char* path)
{
    if (!path || s_crashPath[0]) return;
    SDL_strlcpy(s_crashPath, path, sizeof(s_crashPath));
    struct sigaction action{};
    action.sa_sigaction = CrashHandler;
    action.sa_flags = SA_SIGINFO;
    sigemptyset(&action.sa_mask);
    sigaction(SIGSEGV, &action, NULL);
    sigaction(SIGBUS, &action, NULL);
    sigaction(SIGILL, &action, NULL);
    sigaction(SIGFPE, &action, NULL);
    sigaction(SIGABRT, &action, NULL);
}

static thread_local sigjmp_buf* s_guard;
static void GuardHandler(int) { siglongjmp(*s_guard, 1); }

bool RunGuarded(void (*proc)(void*), void* data)
{
    struct sigaction action{}, oldSegv{}, oldBus{};
    action.sa_handler = GuardHandler;
    sigemptyset(&action.sa_mask);
    sigaction(SIGSEGV, &action, &oldSegv);
    sigaction(SIGBUS, &action, &oldBus);
    sigjmp_buf jump;
    sigjmp_buf* old = s_guard;
    s_guard = &jump;
    bool result = true;
    if (sigsetjmp(jump, 1) == 0) proc(data); else result = false;
    s_guard = old;
    sigaction(SIGSEGV, &oldSegv, NULL);
    sigaction(SIGBUS, &oldBus, NULL);
    return result;
}
