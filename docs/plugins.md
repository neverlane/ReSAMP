# Plugins

The game loads every `*.dll2` (Windows) or `*.so2` (Linux, macOS) in the game's own folder, then in its `plugins` folder, then in `plugins` next to the executable if that is elsewhere, each in the order of their names. Subfolders and other files are left alone. Of files with the same name only the first is loaded. `.asi` plugins don't work: they are built for the original's 32-bit memory.

Three come with the game, in `plugins`. None needs another, and the game runs without them:

| File | What's gone without it |
|---|---|
| `cleo.dll2` | the scripts of the `cleo` folder and CLEO's opcodes |
| `sampfuncs.dll2` | SAMPFUNCS' opcodes, for the CLEO and the Lua scripts that use them |
| `moonloader.dll2` | the Lua scripts. Not on macOS yet: its LuaJIT is built for x64 Windows and Linux only |

## Writing one

Include [resamp_plugin.h](../include/resamp_plugin.h), derive a class from `IPlugin` and name it in `RESAMP_PLUGIN` in one of the files:

```cpp
#include <resamp_plugin.h>

class CMyPlugin final : public IPlugin
{
public:
    const char* GetName() override { return "my plugin"; }

    bool OnLoad(IReSAMP* resamp) override
    {
        resamp->GetConsole()->Print("* hello");
        return true;
    }
};

RESAMP_PLUGIN(CMyPlugin)
```

[plugins/example.cpp](../plugins/example.cpp) goes further: a console and a chat command, a script command and drawing. The whole API is in [api.md](api.md).

## Building

It has to be of the game's architecture: an x64 game loads x64 plugins only. From the repository's folder, in Visual Studio's x64 command prompt:

```
cl /std:c++17 /O2 /EHsc /LD /I include plugins\example.cpp /Fe:example.dll2
```

On Linux and macOS:

```
g++ -std=c++17 -O2 -shared -fPIC -fvisibility=hidden -I include plugins/example.cpp -o example.so2
```

Put the result in the game's folder or its `plugins` folder and start the game.

## If it doesn't load

The console and its log tell about each file, `*` when it loaded and `!` when it didn't:

| Message | Why |
|---|---|
| `didn't load` | not a library, of another architecture, or a library it needs is missing |
| `isn't a ReSAMP plugin` | there's no `RESAMP_PLUGIN` in it |
| `is for api N, the game has M` | built with another version's header, build it again |
| `skipped` | the game's folder has a plugin of the same name, remove one of them |
| `refused to load` | its `OnLoad` returned false |

The API is still version 0, in the making: build a plugin with the header of the very game it's for. Version 0 is not checked for differences, so an old plugin may crash after the header changes.

A plugin is native code with all of the game's rights. Install only those you trust.
