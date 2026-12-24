#pragma once

// the console's lines on the start, as x-ray's log: the build, the command line and the game's folders
void LogStartup(int argc, char** argv);
// the machine: the cpu, the device the engine started on and the ram
void LogRenderDevice();
