#include "platform.h"

#include <dirent.h>
#include <link.h>
#include <malloc.h>
#include <poll.h>
#include <pthread.h>
#include <sched.h>
#include <ucontext.h>
#include <unistd.h>
#include <unordered_map>

#include <algorithm>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <sys/eventfd.h>
#include <sys/inotify.h>
#include <sys/stat.h>
#include <sys/uio.h>
#include <vector>

bool DebuggerAttached()
{
    // a tracer's pid in the process's status
    FILE* file = fopen("/proc/self/status", "r");
    char line[256];
    bool traced = false;

    if (!file)
        return false;
    while (fgets(line, sizeof(line), file))
    {
        if (strncmp(line, "TracerPid:", 10) == 0)
        {
            traced = atoi(line + 10) != 0;
            break;
        }
    }
    fclose(file);
    return traced;
}

struct DirectoryWatcher
{
    int notify;            // the inotify instance
    int stop;              // an eventfd, readable once stopped
    std::string path;
    // the watched folders by their watch, with their paths in the folder ("" for itself)
    std::unordered_map<int, std::string> folders;
    bool scanned;            // the subfolders are watched from the first wait, on the waiting thread
};

static const uint32_t WATCH_EVENTS = IN_CREATE | IN_DELETE | IN_MODIFY | IN_ATTRIB | IN_MOVED_FROM | IN_MOVED_TO | IN_DELETE_SELF | IN_MOVE_SELF | IN_ONLYDIR;
// folders this deep at most (a link back up stops there)
static const int WATCH_MAX_DEPTH = 32;

// a folder and its subfolders, links followed as ReadDirectory does
static void WatchFolder(DirectoryWatcher* watcher, const std::string& relPath, int depth)
{
    std::string full = relPath.empty() ? watcher->path : watcher->path + "/" + relPath;
    int wd = inotify_add_watch(watcher->notify, full.c_str(), WATCH_EVENTS);
    if (wd < 0)
        return;
    watcher->folders[wd] = relPath;
    if (depth >= WATCH_MAX_DEPTH)
        return;

    DIR* dir = opendir(full.c_str());
    if (!dir)
        return;
    while (struct dirent* found = readdir(dir))
    {
        if (!strcmp(found->d_name, ".") || !strcmp(found->d_name, ".."))
            continue;
        bool isDirectory = found->d_type == DT_DIR;
        if (found->d_type == DT_LNK || found->d_type == DT_UNKNOWN)
        {
            struct stat info;
            isDirectory = stat((full + "/" + found->d_name).c_str(), &info) == 0 && S_ISDIR(info.st_mode);
        }
        if (isDirectory)
            WatchFolder(watcher, relPath.empty() ? std::string(found->d_name) : relPath + "/" + found->d_name, depth + 1);
    }
    closedir(dir);
}

static void UnwatchFolder(DirectoryWatcher* watcher, const std::string& relPath)
{
    for (auto it = watcher->folders.begin(); it != watcher->folders.end();)
    {
        const std::string& path = it->second;
        if (path.compare(0, relPath.size(), relPath) == 0 && (path.size() == relPath.size() || path[relPath.size()] == '/'))
        {
            inotify_rm_watch(watcher->notify, it->first);
            it = watcher->folders.erase(it);
        }
        else
            ++it;
    }
}

DirectoryWatcher* OpenDirectoryWatcher(const char* path)
{
    char resolved[MAX_RESOLVED_PATH];
    path = ResolveGamePath(path, resolved, sizeof(resolved));
    int notify = inotify_init1(IN_NONBLOCK | IN_CLOEXEC);
    if (notify < 0)
        return NULL;
    int stop = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
    int wd = stop >= 0 ? inotify_add_watch(notify, path, WATCH_EVENTS) : -1;
    if (wd < 0)
    {
        if (stop >= 0)
            close(stop);
        close(notify);
        return NULL;
    }
    DirectoryWatcher* watcher = new DirectoryWatcher;
    watcher->notify = notify;
    watcher->stop = stop;
    watcher->path = path;
    watcher->folders[wd] = "";
    watcher->scanned = false;
    return watcher;
}

eWatchResult WaitDirectoryWatcher(DirectoryWatcher* watcher, int32_t timeoutMs, DirectoryChangeCallback callback, void* userdata)
{
    if (!watcher->scanned)
    {
        watcher->scanned = true;
        WatchFolder(watcher, "", 0);
    }

    // the stop first, it wins over changes
    struct pollfd fds[2] = {{watcher->stop, POLLIN, 0}, {watcher->notify, POLLIN, 0}};
    int ready = poll(fds, 2, timeoutMs < 0 ? -1 : timeoutMs);
    if (ready < 0)
        return errno == EINTR ? WATCH_TIMEOUT : WATCH_FAILED;
    if (ready == 0)
        return WATCH_TIMEOUT;
    if (fds[0].revents)
        return WATCH_STOPPED;
    if (fds[1].revents & (POLLERR | POLLNVAL))
        return WATCH_FAILED;

    alignas(struct inotify_event) char buffer[16384];
    bool gone = false;
    for (;;)
    {
        // until there's nothing left (EAGAIN)
        ssize_t length = read(watcher->notify, buffer, sizeof(buffer));
        if (length <= 0)
            break;
        for (const char* p = buffer; p < buffer + length;)
        {
            const struct inotify_event* event = (const struct inotify_event*)p;
            p += sizeof(struct inotify_event) + event->len;

            if (event->mask & IN_Q_OVERFLOW)
            {
                // changes were lost, folders made meanwhile too
                callback(userdata, NULL);
                WatchFolder(watcher, "", 0);
                continue;
            }
            auto it = watcher->folders.find(event->wd);
            if (it == watcher->folders.end())
                continue;
            if (event->mask & IN_IGNORED)
            {
                gone = gone || it->second.empty();
                watcher->folders.erase(it);
                continue;
            }
            // a subfolder's going comes from its parent
            if (event->mask & (IN_DELETE_SELF | IN_MOVE_SELF))
            {
                gone = gone || it->second.empty();
                continue;
            }
            if (!event->len)
                continue;

            std::string relPath = it->second.empty() ? std::string(event->name) : it->second + "/" + event->name;
            if (event->mask & IN_ISDIR)
            {
                if (event->mask & IN_ATTRIB)
                    continue;
                if (event->mask & IN_MOVED_FROM)
                    UnwatchFolder(watcher, relPath);
                if (event->mask & (IN_CREATE | IN_MOVED_TO))
                    WatchFolder(watcher, relPath, (int)std::count(relPath.begin(), relPath.end(), '/') + 1);
            }
            callback(userdata, relPath.c_str());
        }
    }
    if (gone)
    {
        callback(userdata, NULL);
        return WATCH_FAILED;
    }
    return WATCH_CHANGES;
}

void StopDirectoryWatcher(DirectoryWatcher* watcher)
{
    uint64_t one = 1;
    ssize_t written = write(watcher->stop, &one, sizeof(one));
    (void)written;
}

void CloseDirectoryWatcher(DirectoryWatcher* watcher)
{
    close(watcher->notify);
    close(watcher->stop);
    delete watcher;
}

int32_t GetNumPhysicalCores()
{
    cpu_set_t set;
    CPU_ZERO(&set);
    if (sched_getaffinity(0, sizeof(set), &set) != 0)
        return 1;

    // a core's threads have the same list of siblings
    std::vector<std::string> cores;
    for (int cpu = 0; cpu < CPU_SETSIZE; cpu++)
    {
        if (!CPU_ISSET(cpu, &set))
            continue;
        char text[256];
        snprintf(text, sizeof(text), "/sys/devices/system/cpu/cpu%d/topology/thread_siblings_list", cpu);
        FILE* file = fopen(text, "r");
        // unknown, it counts as a core of its own
        if (!file || !fgets(text, sizeof(text), file))
            snprintf(text, sizeof(text), "cpu%d", cpu);
        if (file)
            fclose(file);
        if (std::find(cores.begin(), cores.end(), text) == cores.end())
            cores.push_back(text);
    }
    return cores.empty() ? 1 : (int32_t)cores.size();
}

void SetCurrentThreadName(const char* name)
{
    char text[16];
    snprintf(text, sizeof(text), "%s", name);
    pthread_setname_np(pthread_self(), text);
}

size_t GetMemoryBlockSize(void* memory)
{
    return malloc_usable_size(memory);
}

bool GetProcessMemory(uint64_t* committed, uint64_t* resident)
{
    // statm's pages: size resident shared text lib data dt
    FILE* file = fopen("/proc/self/statm", "r");
    if (!file)
        return false;
    unsigned long long size, pages, shared, text, lib, data;
    int fields = fscanf(file, "%llu %llu %llu %llu %llu %llu", &size, &pages, &shared, &text, &lib, &data);
    fclose(file);
    if (fields != 6)
        return false;
    uint64_t pageSize = (uint64_t)sysconf(_SC_PAGESIZE);
    // data and stack stand for windows' committed private bytes
    *committed = data * pageSize;
    *resident = pages * pageSize;
    return true;
}

bool IsMemoryReadable(const void* memory, size_t size)
{
    if (size == 0)
        return true;
    // the kernel's copy fails rather than faulting on what can't be read
    char buffer[256];
    const char* p = (const char*)memory;
    while (size > 0)
    {
        size_t chunk = size < sizeof(buffer) ? size : sizeof(buffer);
        struct iovec local = {buffer, chunk};
        struct iovec remote = {(void*)p, chunk};
        if (process_vm_readv(getpid(), &local, 1, &remote, 1, 0) != (ssize_t)chunk)
            return false;
        p += chunk;
        size -= chunk;
    }
    return true;
}

const char* CrashProcessName()
{
    return program_invocation_short_name;
}

const void* CrashInstruction(const void* userContext)
{
#if defined(ARCH_X64)
    return (const void*)((const ucontext_t*)userContext)->uc_mcontext.gregs[REG_RIP];
#else
    (void)userContext;
    return NULL;
#endif
}

void CrashWriteRegisters(FILE* file, const void* userContext)
{
#if defined(ARCH_X64)
    const greg_t* r = ((const ucontext_t*)userContext)->uc_mcontext.gregs;
    fprintf(file, "RAX: %016llx    RBX: %016llx    RCX: %016llx\n", r[REG_RAX], r[REG_RBX], r[REG_RCX]);
    fprintf(file, "RDX: %016llx    RSI: %016llx    RDI: %016llx\n", r[REG_RDX], r[REG_RSI], r[REG_RDI]);
    fprintf(file, "RBP: %016llx    RSP: %016llx    RIP: %016llx\n", r[REG_RBP], r[REG_RSP], r[REG_RIP]);
    fprintf(file, "R8:  %016llx    R9:  %016llx    R10: %016llx\n", r[REG_R8], r[REG_R9], r[REG_R10]);
    fprintf(file, "R11: %016llx    R12: %016llx    R13: %016llx\n", r[REG_R11], r[REG_R12], r[REG_R13]);
    fprintf(file, "R14: %016llx    R15: %016llx    EFlags: %08llx\n", r[REG_R14], r[REG_R15], r[REG_EFL]);
#else
    (void)file;
    (void)userContext;
#endif
}

static int CrashWriteModule(struct dl_phdr_info* info, size_t size, void* data)
{
    fprintf((FILE*)data, "%s    %p\n", info->dlpi_name[0] ? info->dlpi_name : program_invocation_short_name, (void*)info->dlpi_addr);
    return 0;
}

void CrashWriteModules(FILE* file)
{
    dl_iterate_phdr(CrashWriteModule, file);
}
