# Plugin API

What a plugin gets from the game. The declarations and the finer points are in [resamp_plugin.h](../include/resamp_plugin.h); how to build and install a plugin is in [plugins.md](plugins.md).

## Rules

- Everything is called on the game's thread, and only there. The exceptions are `IConsole::Print` and `IFiles::ResolvePath`.
- No STL types and no exceptions cross between the game and a plugin.
- Strings are `const char*` and last until the call returns, unless the header says otherwise. Copy what you keep.
- What the game made is given back with its `Release`, never deleted.
- Paths are in the system's charset, SA-MP's texts in the server's, the console and the clipboard in UTF-8.

## IPlugin

What the plugin implements. Only `GetName` and `OnLoad` are required.

| Method | When |
|---|---|
| `GetName` | the name the console shows |
| `OnLoad` | once, before the game is loaded. Keep the `IReSAMP*`. False refuses to work |
| `OnNewGame` | a game is about to load, the first one too |
| `OnFrame` | each frame, in the menu too: the pads are read, the world isn't processed yet |
| `OnGuiDraw` | SA-MP's screen is drawn, its cursor and the plugins' windows aren't yet. Not while the menu is open |
| `OnPresent` | the frame is drawn but not shown yet, the place to draw |
| `OnMessage` | a window message in Windows' numbers, on Linux too. True keeps it from the game |
| `OnNetMessage` | an RPC or a packet, sent or received, and may be changed. False drops it |
| `OnDialogResponse` | a dialog of `ISampScreen::ShowDialog` was answered |
| `OnScriptsStart` | a new game's scripts and their memory are ready |
| `OnScriptsProcessed` | the frame's scripts ran |
| `OnScriptEnded` | a script ended, its struct is still there |
| `OnScriptsStop` | the scripts ended and their memory goes: before a new game, and after `OnShutdown` |
| `OnShutdown` | the game quits |

## IReSAMP

The game, given to `OnLoad`. Besides the interfaces below it has `GetApiVersion`, `GetGameDirectory`, `IsPaused`, `IsMenuOpen` and `GetTimeStep` (1 at 50 fps).

| Getter | Interface | What it's for |
|---|---|---|
| `GetConsole` | `IConsole` | printing, console commands |
| `GetScripts` | `IScripts` | script commands (opcodes), scripts, global variables |
| `GetScriptMemory` | `IScriptMemory` | the 32-bit memory scripts see |
| `GetFiles` | `IFiles` | the game's paths, folders |
| `GetText` | `IText` | charsets, the game's texts (GXT) and messages |
| `GetEntities` | `IEntities` | what peds, vehicles and objects have in common: position, velocity, model, collision |
| `GetPeds` | `IPeds` | health, weapons, getting in and out of vehicles, animations, bones |
| `GetVehicles` | `IVehicles` | health, colours, locks, tuning, who's in it |
| `GetCamera` | `ICamera` | where it is, fixing, moving and shaking it |
| `GetWorld` | `IWorld` | line of sight, the ground, the waypoint, blips, the time, the weather, gravity, explosions, models |
| `GetAudio` | `IAudio` | audio streams, 3D ones too |
| `GetInput` | `IInput` | keys, the pad, the cursor, the clipboard |
| `GetRender` | `IRender` | the screen, textures, 2D drawing |
| `GetSamp` | `ISamp` | chat commands, players, the server, RPCs, packets and bit streams |
| `GetSampScreen` | `ISampScreen` | the chat, the scoreboard, dialogs, 3D texts, textdraws |
| `GetGui` | `IGui` | windows with controls, fonts |

## Script commands

Most of what the game can do is reached through its script commands, CLEO's and SAMPFUNCS' included while their plugins are there. `IScripts::CreateThread` makes a script of the plugin's own; it returns null before the first `OnFrame`. `Call` runs one command and tells `RESAMP_CALL_TRUE`, `RESAMP_CALL_FALSE` or `RESAMP_CALL_FAILED`.

```cpp
float x, y, z;
int32_t ped = resamp->GetEntities()->GetPlayerPed();
const ReSAMPArg args[] = {ReSAMPArg::Int(ped), ReSAMPArg::Out(&x), ReSAMPArg::Out(&y), ReSAMPArg::Out(&z)};
thread->Call(0x00A0, args, 4); // get_char_coordinates
```

| Argument | What it is |
|---|---|
| `Int`, `Float` | a number |
| `Label` | a short name, up to 15 characters |
| `String` | a text of any length |
| `Global` | a global variable by its index |
| `Out` | the command's result, an `int32_t` or a `float` |
| `OutLabel` | a short name as the result, up to 8 characters |
| `End` | ends the list of a command that takes any number of arguments |

The commands that don't work are in [unsupported-opcodes.md](unsupported-opcodes.md).

`IScriptMemory` is for the commands that take or return an address: `Allocate` gives one, `GetPointer` the memory behind it. `Map` gives an address to memory of the plugin's own. A new game empties it.

### Commands of your own

`IScripts::RegisterCommand` takes an opcode from 0A8C to 7FFF; if two plugins take the same one, the last has it. The handler gets the script that runs it, has to read all of the command's arguments and store all of its results:

```cpp
static IScripts* s_scripts;

// 2000=2,%2d% = twice %1d%
static int8_t RESAMP_CALL CmdTwice(ReSAMPScript* script)
{
    s_scripts->CollectParams(script, 1);
    s_scripts->GetParams()[0] *= 2;
    s_scripts->StoreParams(script, 1);
    return 0; // 1 waits for the next frame
}

// in OnLoad
s_scripts = resamp->GetScripts();
s_scripts->RegisterCommand(0x2000, CmdTwice, false);
```

`CreateScript` starts a script from its compiled code, `RunCallback` runs a script from a label there and then. [plugins/cleo](../plugins/cleo) is built on these.

## Commands

`IConsole::AddCommand` adds one to the console and `ISamp::AddChatCommand` one to the chat, its name lowercase and without the slash. Both return false if the name is taken. The handler gets the `user` or `owner` pointer it was added with, the command's name and what follows it.

## Entities

Peds, vehicles and objects go by the handles the script commands use, -1 is none. To walk through all of them:

```cpp
IEntities* entities = resamp->GetEntities();
for (int32_t i = 0; i < entities->GetNumSlots(RESAMP_ENTITY_VEHICLE); i++)
{
    int32_t vehicle = entities->GetHandle(RESAMP_ENTITY_VEHICLE, i);
    if (vehicle == -1)
        continue;
    // ...
}
```

`IPeds::Create`, `IVehicles::Create` and `IEntities::CreateObject` make new ones, and `IEntities::Destroy` takes away only those. They have to be called once the game is loaded, from `OnFrame` for example; before that they return -1. A new game destroys them all.

```cpp
const float position[3] = {1507.0f, -1669.0f, 14.0f};
int32_t vehicle = resamp->GetVehicles()->Create(411, position, 90.0f);
int32_t ped = resamp->GetPeds()->Create(280, position, 90.0f);
resamp->GetPeds()->PutInVehicle(ped, vehicle, 0);
```

All of it happens on this side only. The server doesn't know of what a plugin created, and what's changed on the server's own peds and vehicles lasts until their next sync.

## Camera

`SetPosition` and then `LookAt` fix the camera, `Move` and `Turn` take it from one point to another, `Follow` puts it behind another ped or vehicle. `Restore` gives it back to the player.

## Drawing

From `OnPresent`, between `Begin` and `End`: `DrawTriangles` takes vertices in the window's pixels with 0xAARRGGBB colours, with a texture or without one, and `DrawPrimitive` the other kinds of primitives. `IGui::DrawString` writes with a font `LoadFont` made. `CreateTexture` makes a texture from pixels and `LoadTexture` from a PNG, BMP or JPEG file's data; `ReleaseTexture` gives it back. `WorldToScreen` tells where a point of the world is on the screen.

## Network

`OnNetMessage` gets the message's type (`RESAMP_NET_SEND_RPC`, `RESAMP_NET_SEND_PACKET`, `RESAMP_NET_RECEIVE_RPC`, `RESAMP_NET_RECEIVE_PACKET`), its id and the handle of its bit stream, good only while the event lasts. `ISamp` reads and writes the bit stream; `CreateBitStream`, `SendRpc` and `SendPacket` are for messages of the plugin's own, `ReceiveRpc` and `ReceivePacket` act as if the server sent one. A message sent from `OnNetMessage` doesn't come to it again. Call `ResetBitStream` first to read from the start: another plugin may have read it.

## Versions

`RESAMP_API_VERSION` is 0 while the API is in the making, and a plugin has to be built with the game's own header. From 1 on older plugins will load in newer games: new methods go last in their class.
