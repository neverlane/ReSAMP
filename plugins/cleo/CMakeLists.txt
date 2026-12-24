# cleo as a plugin: runs the scripts of the game's cleo folder
add_resamp_plugin(cleo
	../shared/ScriptArgs.cpp
	Cleo.cpp
	Commands.cpp
	FileSystemOperations.cpp
	IniFiles.cpp
	IntOperations.cpp)
