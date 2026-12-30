// the keyboard's and the mouse buttons' state by windows virtual-key code (what the gui and sa-mp's code test)
#pragma once

#include "VkCodes.h"

#include <stdint.h>

int16_t AsyncKeyState(int vk);            // GetAsyncKeyState's: 0x8000 while down, bit 0 if it went down since the last call for this key
void NoteKeyPressed(int vk);
void SetInputBlocked(bool keys, bool mouseButtons);
bool IsKeyDown(int vk);            // AsyncKeyState's down bit, without taking the pressed one
void GetKeysDown(bool down[256]);
// a key held or let go as if typed (sampfuncs' SendInput): down in the state until let go, a key's press and
// release go to the game and the gui
void EmulateVirtualKey(int vk, bool down);
int ScancodeToVirtualKey(int scancode);            // the virtual-key code of an sdl scancode, 0 if none
bool IsExtendedScancode(int scancode);             // whether the scancode is one windows flags as extended (lParam bit 24)
