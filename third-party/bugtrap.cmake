# bugtrap, openxray's fork: windows' crash window with the stack, the minidump and the report to save. It's made to be a
# dll, a static one is started by source/Core/Platform/CrashWindow.cpp
set(BUGTRAP_DIR ${CMAKE_CURRENT_SOURCE_DIR}/BugTrap)
file(GLOB BUGTRAP_SOURCES ${BUGTRAP_DIR}/source/Client/*.cpp ${BUGTRAP_DIR}/source/zlib/src/*.c)
# .net's
list(FILTER BUGTRAP_SOURCES EXCLUDE REGEX "/(AssemblyInfo|BugTrapNet|NetThunks|SymEngineNet)\\.cpp$")
add_library(BugTrap ${library_type} EXCLUDE_FROM_ALL ${BUGTRAP_SOURCES})
target_include_directories(BugTrap PUBLIC ${BUGTRAP_DIR}/include PRIVATE ${BUGTRAP_DIR}/source/zlib/include)
target_compile_definitions(BugTrap PRIVATE BUGTRAP_EXPORTS UNICODE _UNICODE _CRT_NONSTDC_NO_WARNINGS _CRT_SECURE_NO_WARNINGS)
target_link_libraries(BugTrap PUBLIC ws2_32 comctl32 shlwapi version wininet)

if(GTA_SHARED_LIBS)
	target_sources(BugTrap PRIVATE ${BUGTRAP_DIR}/source/Client/BugTrap.rc)
	return()
endif()

# its header knows only dllexport and dllimport
target_compile_definitions(BugTrap INTERFACE BUGTRAP_EXPORTS BUGTRAP_STATIC)

# its dialogs go into the exe's resources by gta_sa.rc, its version isn't the game's
set(BUGTRAP_RC ${CMAKE_CURRENT_BINARY_DIR}/bugtrap_rc/bugtrap.rc)
file(READ ${BUGTRAP_DIR}/source/Client/BugTrap.rc rc)
string(REPLACE "VS_VERSION_INFO VERSIONINFO" "2 VERSIONINFO" rc "${rc}")
string(REPLACE "\"res\\\\" "\"${BUGTRAP_DIR}/source/Client/res/" rc "${rc}")
foreach(header resource.h VersionInfoString.h)
	string(REPLACE "#include \"${header}\"" "#include \"${BUGTRAP_DIR}/source/Client/${header}\"" rc "${rc}")
endforeach()
file(CONFIGURE OUTPUT ${BUGTRAP_RC} CONTENT "${rc}" @ONLY)
target_include_directories(BugTrap INTERFACE ${CMAKE_CURRENT_BINARY_DIR}/bugtrap_rc)
