cmake_minimum_required(VERSION 3.25)
# msvc's symbols by CMAKE_MSVC_DEBUG_INFORMATION_FORMAT, in the libraries that ask for an older cmake too
set(CMAKE_POLICY_DEFAULT_CMP0141 NEW)
# macos: the oldest moltenvk runs on
set(CMAKE_OSX_DEPLOYMENT_TARGET 12.0 CACHE STRING "")
project(gta_sa C CXX)

# Release is what the players get, Mixed is as fast but has our checks (ASSERT, librw's assert), Debug is for the debugger.
# the code sees RELEASE_BUILD, MIXED_BUILD or DEBUG_BUILD
set(GTA_CONFIGS Debug Mixed Release)
get_property(multi_config GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if(multi_config)
	set(CMAKE_CONFIGURATION_TYPES ${GTA_CONFIGS} CACHE STRING "" FORCE)
elseif(NOT CMAKE_BUILD_TYPE)
	set(CMAKE_BUILD_TYPE Debug CACHE STRING "" FORCE)
elseif(NOT CMAKE_BUILD_TYPE IN_LIST GTA_CONFIGS)
	message(FATAL_ERROR "there's no ${CMAKE_BUILD_TYPE} build, only ${GTA_CONFIGS}")
endif()

# macos may build for the other architecture than the machine's
set(target_processor ${CMAKE_SYSTEM_PROCESSOR})
if(APPLE AND CMAKE_OSX_ARCHITECTURES)
	set(target_processor ${CMAKE_OSX_ARCHITECTURES})
endif()
if(NOT WIN32 AND target_processor MATCHES "^(arm64|aarch64)$")
	set(GTA_ARCH arm64)
elseif(CMAKE_SIZEOF_VOID_P EQUAL 8)
	set(GTA_ARCH x64)
else()
	message(FATAL_ERROR "the game is 64-bit only, build it with -A x64")
endif()

# windows only: sdl, openal, curl and the others are dlls next to the game. elsewhere most are the system's anyway
option(GTA_SHARED_LIBS "the libraries as dlls (windows)" OFF)
if(NOT WIN32)
	set(GTA_SHARED_LIBS OFF)
endif()

set(GTA_OUT_DIR ${GTA_ARCH}-vulkan)
if(GTA_SHARED_LIBS)
	# apart from the usual build, the import libraries have the static ones' names
	string(APPEND GTA_OUT_DIR -shared)
endif()
# a mingw build (cross-built from linux) apart from the native one of the same arch: their static libraries differ
if(MINGW)
	set(GTA_OUT_DIR ${GTA_OUT_DIR}-mingw)
endif()

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_SOURCE_DIR}/build/binaries/${GTA_OUT_DIR}/$<CONFIG>)
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_SOURCE_DIR}/build/libraries/${GTA_OUT_DIR}/$<CONFIG>)

# the symbols are made in all three, in a file of their own. x64 is for avx2 cpus
if(MSVC)
	set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
	if(GTA_SHARED_LIBS)
		# one runtime for all of them: iconv's errno and lua's FILE* go from one dll to another
		string(APPEND CMAKE_MSVC_RUNTIME_LIBRARY DLL)
	endif()
	if(NOT CMAKE_MSVC_DEBUG_INFORMATION_FORMAT)
		set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT ProgramDatabase)
	endif()
	add_compile_options(/MP /arch:AVX2)
	set(fast_flags "/O2 /Ob3 /Oi /Ot /Gy /Gw /GS- /GL")
	set(fast_link "/LTCG /OPT:REF /OPT:ICF /INCREMENTAL:NO /DEBUG:FULL")
	set(fast_lib "/LTCG")
elseif(APPLE)
	set(fast_flags "-O3 -g")
	set(fast_link "-Wl,-dead_strip")
else()
	if(GTA_ARCH STREQUAL "x64")
		add_compile_options(-march=x86-64-v3)
	endif()
	set(fast_flags "-O3 -g -fno-semantic-interposition")
	set(fast_link "-Wl,-O1 -Wl,--gc-sections -Wl,--as-needed")
	set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE ON)
	set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_MIXED ON)
endif()
foreach(lang C CXX OBJC)
	set(CMAKE_${lang}_FLAGS_RELEASE "${fast_flags} -DNDEBUG")
	set(CMAKE_${lang}_FLAGS_MIXED "${fast_flags}")
endforeach()
foreach(config RELEASE MIXED)
	set(CMAKE_EXE_LINKER_FLAGS_${config} "${fast_link}")
	set(CMAKE_MODULE_LINKER_FLAGS_${config} "${fast_link}")
	set(CMAKE_SHARED_LINKER_FLAGS_${config} "${fast_link}")
	set(CMAKE_STATIC_LINKER_FLAGS_${config} "${fast_lib}")
endforeach()
if(MSVC)
	# a mixed build is made again and again: only the code that has changed is generated anew
	foreach(kind EXE MODULE SHARED)
		string(REPLACE "/LTCG" "/LTCG:INCREMENTAL" CMAKE_${kind}_LINKER_FLAGS_MIXED "${CMAKE_${kind}_LINKER_FLAGS_MIXED}")
	endforeach()
endif()

set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(BUILD_TESTING OFF CACHE BOOL "" FORCE)

set(GTA_GAME_DIR "" CACHE PATH "the game's folder, the debugger starts there")
set(GTA_DEBUG_ARGS "" CACHE STRING "the debugger's command line")
set_property(DIRECTORY PROPERTY VS_STARTUP_PROJECT gta_sa)

set(THIRDPARTY_DIR ${CMAKE_SOURCE_DIR}/third-party)
set(GTA_SRC_DIR ${CMAKE_SOURCE_DIR}/source)

# the game's and the plugins' warnings. off: unused parameters (a virtual or a callback has them all), nameless structs and unions, alignas' padding
set(GTA_MSVC_WARNINGS /W4 /wd4100 /wd4201 /wd4324)

add_subdirectory(third-party)
add_subdirectory(source)
add_subdirectory(tools/imgzst)

include(plugins/plugin.cmake)
add_subdirectory(plugins/cleo)
add_subdirectory(plugins/sampfuncs)
# built and put next to the game with it
add_dependencies(gta_sa cleo sampfuncs)

# luajit, so moonloader, is x64 windows and linux only
if(TARGET luajit)
	add_subdirectory(plugins/moonloader)
	add_dependencies(gta_sa moonloader)
endif()
