// a thread for what has to wait: a file, a socket, a sound's time. The frame's work goes to CJobManager instead
#pragma once

#include <thread>

#include <string>
#include <utility>

enum eThreadPriority
{
    THREADPRIORITY_LOW,            // for what nobody waits for, the frame's threads go first
    THREADPRIORITY_NORMAL,
};

class CThread
{
public:
    // a std::thread of function(args...), named for the debugger and the profiler (linux shows 15 letters). Throws as
    // std::thread does when the system has no more
    template <class F, class... Args>
    static std::thread Start(const char* szName, eThreadPriority priority, F function, Args... args)
    {
        return std::thread(&Run<F, Args...>, std::string(szName), priority, function, std::move(args)...);
    }

private:
    template <class F, class... Args>
    static void Run(std::string name, eThreadPriority priority, F function, Args... args)
    {
        Begin(name.c_str(), priority);
        function(std::move(args)...);
    }
    static void Begin(const char* szName, eThreadPriority priority);
};
