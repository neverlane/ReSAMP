// imgui 1.72 and cimgui's c api over it, the functions mimgui's ffi calls are the plugin's exports
#include "mimgui.h"

namespace mimgui
{
#include "cimgui/imgui/imgui.cpp"
#include "cimgui/imgui/imgui_draw.cpp"
#include "cimgui/imgui/imgui_widgets.cpp"
#include "cimgui/imgui/imgui_demo.cpp"
// cimgui.h marks them on windows alone
#ifndef _WIN32
#pragma GCC visibility push(default)
#endif
#include "cimgui/cimgui.cpp"
#ifndef _WIN32
#pragma GCC visibility pop
#endif
}
