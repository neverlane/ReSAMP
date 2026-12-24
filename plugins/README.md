# Plugins

A plugin is a library the game loads at startup from its own folder or from `plugins` in it: `.dll2` on Windows, `.so2` on Linux and macOS. It's written in C++ against one header, [include/resamp_plugin.h](../include/resamp_plugin.h), and links nothing of the game's.

- [example.cpp](example.cpp): a small plugin that shows the basics. It isn't part of the build.
- [cleo](cleo): CLEO 4.4.4, runs the scripts of the `cleo` folder.
- [sampfuncs](sampfuncs): SAMPFUNCS 5.7.1's opcodes.
- [moonloader](moonloader): MoonLoader 0.26.5.
- [shared](shared): how CLEO's and SAMPFUNCS' commands read their arguments.

The three are built with the game into its `plugins` folder. None needs another.

How to write, build and install one: [docs/plugins.md](../docs/plugins.md). What the API has: [docs/api.md](../docs/api.md).
