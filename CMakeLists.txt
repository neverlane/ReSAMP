cmake_minimum_required(VERSION 3.24)
# macos: the oldest moltenvk runs on
set(CMAKE_OSX_DEPLOYMENT_TARGET 12.0 CACHE STRING "")
project(gta_sa C CXX)

if(NOT CMAKE_CONFIGURATION_TYPES AND NOT CMAKE_BUILD_TYPE)
	set(CMAKE_BUILD_TYPE Debug CACHE STRING "" FORCE)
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
	set(GTA_ARCH x86)
endif()

if(APPLE)
	# moltenvk; gl3 is apple's opengl, with angle's in angle/ when they are there
	set(GTA_RENDERER VULKAN CACHE STRING "librw's backend: GL3, VULKAN or METAL")
else()
	set(GTA_RENDERER GL3 CACHE STRING "librw's backend: GL3, VULKAN or METAL")
endif()
set_property(CACHE GTA_RENDERER PROPERTY STRINGS GL3 VULKAN METAL)

# keep each renderer's binaries and libraries separate
set(GTA_OUT_DIR ${GTA_ARCH})
if(GTA_RENDERER STREQUAL "VULKAN")
	set(GTA_OUT_DIR ${GTA_ARCH}-vulkan)
elseif(GTA_RENDERER STREQUAL "METAL")
	if(NOT CMAKE_SYSTEM_NAME STREQUAL "Darwin")
		message(FATAL_ERROR "GTA_RENDERER=METAL requires macOS")
	endif()
	enable_language(OBJCXX)
	set(GTA_OUT_DIR ${GTA_ARCH}-metal)
endif()

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_SOURCE_DIR}/build/binaries/${GTA_OUT_DIR}/$<CONFIG>)
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_SOURCE_DIR}/build/libraries/${GTA_OUT_DIR}/$<CONFIG>)

if(MSVC)
	set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
	add_compile_options(/MP)
endif()

set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(BUILD_TESTING OFF CACHE BOOL "" FORCE)

set(GTA_GAME_DIR "" CACHE PATH "the game's folder, the debugger starts there")
set(GTA_DEBUG_ARGS "" CACHE STRING "the debugger's command line")
set_property(DIRECTORY PROPERTY VS_STARTUP_PROJECT gta_sa)

set(THIRDPARTY_DIR ${CMAKE_SOURCE_DIR}/third-party)
set(GTA_SRC_DIR ${CMAKE_SOURCE_DIR}/source)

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
