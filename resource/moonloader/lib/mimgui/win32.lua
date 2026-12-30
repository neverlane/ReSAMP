-- This file is part of mimgui project
-- Licensed under the MIT License
-- Copyright (c) 2024, FYP <https://github.com/THE-FYP>

local mod = {}
local ffi = require 'ffi'

-- moonloader: the dpi from the game, no user32 or shcore on linux
ffi.cdef [[
    typedef unsigned long DWORD;
    typedef void *HWND, *HMONITOR, *HDC;
    typedef unsigned int UINT;
    typedef long HRESULT;
    typedef const char *LPCTSTR;
    typedef const void *LPCVOID;
    typedef signed __int64 INT64, *PINT64;
    typedef unsigned int UINT_PTR, *PUINT_PTR;
    typedef int LONG_PTR, *PLONG_PTR;
    typedef UINT_PTR WPARAM;
    typedef LONG_PTR LPARAM;
    typedef LONG_PTR LRESULT;

    float ImGui_ImplWin32_GetDpiScale(HWND hwnd);
]]

local lib = ffi.os == 'Windows' and ffi.load('moonloader.dll2') or ffi.C

function mod.GetDpiScaleForMonitor(monitor)
    return lib.ImGui_ImplWin32_GetDpiScale(nil)
end

function mod.GetDpiScaleForWindow(hwnd)
    return lib.ImGui_ImplWin32_GetDpiScale(hwnd)
end

return mod
