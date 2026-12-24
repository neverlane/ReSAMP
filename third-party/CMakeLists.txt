set(CMAKE_FOLDER third-party)
set(CMAKE_FIND_PACKAGE_TARGETS_GLOBAL ON)

if(WIN32 OR APPLE)
	set(SDL_SHARED OFF CACHE BOOL "" FORCE)
	set(SDL_STATIC ON CACHE BOOL "" FORCE)
	set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
	set(SDL_INSTALL OFF CACHE BOOL "" FORCE)
	add_subdirectory(SDL EXCLUDE_FROM_ALL)

	# ogg and vorbis still declare cmake_minimum_required < 3.5
	set(CMAKE_POLICY_VERSION_MINIMUM 3.5)
	set(INSTALL_DOCS OFF CACHE BOOL "" FORCE)
	set(INSTALL_PKG_CONFIG_MODULE OFF CACHE BOOL "" FORCE)
	set(INSTALL_CMAKE_PACKAGE_MODULE OFF CACHE BOOL "" FORCE)
	add_subdirectory(ogg EXCLUDE_FROM_ALL)
	# vorbis' FindOgg picks up the ogg target above
	set(OGG_INCLUDE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/ogg/include CACHE PATH "" FORCE)
	set(OGG_LIBRARY Ogg::ogg CACHE STRING "" FORCE)
	add_subdirectory(vorbis EXCLUDE_FROM_ALL)
	unset(CMAKE_POLICY_VERSION_MINIMUM)
	add_library(Vorbis::vorbisfile ALIAS vorbisfile)

	foreach(dependency ZLIB BZIP2 PNG HARFBUZZ BROTLI)
		set(FT_DISABLE_${dependency} ON CACHE BOOL "" FORCE)
	endforeach()
	add_subdirectory(freetype EXCLUDE_FROM_ALL)
	add_library(Freetype::Freetype ALIAS freetype)
endif()

if(WIN32)
	foreach(option BUILD_CURL_EXE BUILD_LIBCURL_DOCS BUILD_MISC_DOCS ENABLE_CURL_MANUAL BUILD_EXAMPLES CURL_ENABLE_EXPORT_TARGET
			CURL_USE_LIBPSL CURL_USE_LIBSSH2 CURL_USE_GSSAPI CURL_ZLIB CURL_BROTLI CURL_ZSTD USE_NGHTTP2 USE_LIBIDN2 ENABLE_ARES CURL_USE_OPENSSL)
		set(${option} OFF CACHE BOOL "" FORCE)
	endforeach()
	foreach(protocol DICT FILE FTP GOPHER IMAP IPFS LDAP LDAPS MQTT POP3 RTSP SMB SMTP TELNET TFTP WEBSOCKETS)
		set(CURL_DISABLE_${protocol} ON CACHE BOOL "" FORCE)
	endforeach()
	set(CURL_USE_SCHANNEL ON CACHE BOOL "" FORCE)
	add_subdirectory(curl EXCLUDE_FROM_ALL)

	add_library(iconv STATIC
		iconv/lib/iconv.c
		iconv/libcharset/lib/localcharset.c)
	target_compile_definitions(iconv PRIVATE BUILDING_LIBICONV BUILDING_LIBCHARSET LIBDIR="" _CRT_SECURE_NO_WARNINGS)
	target_include_directories(iconv PUBLIC iconv PRIVATE iconv/lib iconv/libcharset/include)
elseif(APPLE)
	# the system's
	find_package(CURL REQUIRED)
	find_package(Iconv REQUIRED)
else()
	find_package(SDL3 CONFIG REQUIRED)
	find_package(CURL REQUIRED)
	find_package(Freetype REQUIRED)
	find_package(Fontconfig REQUIRED)
	find_package(PkgConfig REQUIRED)
	pkg_check_modules(VORBISFILE REQUIRED GLOBAL IMPORTED_TARGET vorbisfile)
	add_library(Vorbis::vorbisfile ALIAS PkgConfig::VORBISFILE)
endif()

set(LIBTYPE STATIC CACHE STRING "" FORCE)
foreach(option ALSOFT_UTILS ALSOFT_EXAMPLES ALSOFT_TESTS ALSOFT_INSTALL ALSOFT_INSTALL_CONFIG ALSOFT_INSTALL_HRTF_DATA
		ALSOFT_INSTALL_AMBDEC_PRESETS ALSOFT_INSTALL_EXAMPLES ALSOFT_INSTALL_UTILS ALSOFT_UPDATE_BUILD_VERSION ALSOFT_EAX
		ALSOFT_ENABLE_MODULES)
	set(${option} OFF CACHE BOOL "" FORCE)
endforeach()
# msvc refuses /O2 with the debug flags' /RTC1, so openal is added without it
set(_debug_c_flags "${CMAKE_C_FLAGS_DEBUG}")
set(_debug_cxx_flags "${CMAKE_CXX_FLAGS_DEBUG}")
string(REGEX REPLACE "/RTC[1csu]+" "" CMAKE_C_FLAGS_DEBUG "${CMAKE_C_FLAGS_DEBUG}")
string(REGEX REPLACE "/RTC[1csu]+" "" CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG}")
add_subdirectory(openal-soft EXCLUDE_FROM_ALL)
set(CMAKE_C_FLAGS_DEBUG "${_debug_c_flags}")
set(CMAKE_CXX_FLAGS_DEBUG "${_debug_cxx_flags}")
# its mixer thread has to keep up in real time, hrtf especially, so optimised in debug too
target_compile_options(OpenAL PRIVATE
	$<$<CONFIG:Debug>:$<$<CXX_COMPILER_ID:MSVC>:/O2>>
	$<$<CONFIG:Debug>:$<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-O2>>
)

if(APPLE)
	# efx.h takes FLT_MIN and FLT_MAX from it, the c++ library there brings none
	target_compile_options(OpenAL PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:SHELL:-include cfloat>")
endif()

set(LIBRW_PLATFORM ${GTA_RENDERER} CACHE STRING "" FORCE)
if(GTA_RENDERER STREQUAL "GL3")
	set(LIBRW_GL3_GFXLIB SDL3 CACHE STRING "" FORCE)
endif()
set(LIBRW_TOOLS OFF CACHE BOOL "" FORCE)
set(LIBRW_INSTALL OFF CACHE BOOL "" FORCE)
if(WIN32 OR APPLE)
	# satisfies librw's find_package(SDL3) with the sdl target above
	file(WRITE ${CMAKE_FIND_PACKAGE_REDIRECTS_DIR}/sdl3-config.cmake "")
endif()
add_subdirectory(librw EXCLUDE_FROM_ALL)

add_library(librwgta STATIC
	librwgta/src/buildingpipe.cpp
	librwgta/src/collisions.cpp
	librwgta/src/colourcodepipe.cpp
	librwgta/src/gtaplg.cpp
	librwgta/src/leedspipe.cpp
	librwgta/src/rsps2.cpp
	librwgta/src/rsxbox.cpp)
target_include_directories(librwgta PUBLIC librwgta/src)
target_link_libraries(librwgta PUBLIC librw)

set(RAKNET_BUILD_SAMPLES OFF CACHE BOOL "" FORCE)
add_subdirectory(RakNet EXCLUDE_FROM_ALL)

# luajit, moonloader's lua scripts. Its vm is x64's without gc64, macos has no memory in the low 2 gb for that
if(GTA_ARCH STREQUAL "x64" AND NOT APPLE)
	include(luajit.cmake)
endif()

# the compressed images (.img.zst), and tools/imgzst which packs them
file(GLOB zstd_sources zstd/lib/common/*.c zstd/lib/compress/*.c zstd/lib/decompress/*.c)
add_library(zstd STATIC ${zstd_sources})
target_include_directories(zstd PUBLIC zstd/lib)
# the assembly is for gcc and clang only
target_compile_definitions(zstd PRIVATE ZSTD_DISABLE_ASM ZSTD_LEGACY_SUPPORT=0)

# tracy profiler, connect with the tracy gui; off: its zones compile to nothing
option(GTA_TRACY "build with the tracy profiler client" OFF)
set(TRACY_ENABLE ${GTA_TRACY} CACHE BOOL "" FORCE)
set(TRACY_ON_DEMAND ON CACHE BOOL "" FORCE)
add_subdirectory(tracy EXCLUDE_FROM_ALL)
# the enabled client under its own name, as every build dir shares one library folder
if(GTA_TRACY)
	set_target_properties(TracyClient PROPERTIES OUTPUT_NAME TracyClientEnabled)
endif()
# gpu zones in the vulkan backend
target_link_libraries(librw PRIVATE Tracy::TracyClient)

# dear imgui, the in-game settings menu: the core, its sdl3 input and the renderer's backend
add_library(imgui STATIC
	imgui/imgui.cpp
	imgui/imgui_draw.cpp
	imgui/imgui_tables.cpp
	imgui/imgui_widgets.cpp
	imgui/backends/imgui_impl_sdl3.cpp)
target_include_directories(imgui PUBLIC imgui imgui/backends)
target_link_libraries(imgui PUBLIC SDL3::SDL3)
if(GTA_RENDERER STREQUAL "VULKAN")
	# librw's volk loads vulkan, the backend calls through its pointers
	target_sources(imgui PRIVATE imgui/backends/imgui_impl_vulkan.cpp)
	target_compile_definitions(imgui PUBLIC IMGUI_IMPL_VULKAN_USE_VOLK)
	target_link_libraries(imgui PUBLIC librw_vkdeps)
elseif(GTA_RENDERER STREQUAL "METAL")
	target_sources(imgui PRIVATE imgui/backends/imgui_impl_metal.mm)
	set_source_files_properties(imgui/backends/imgui_impl_metal.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
	target_link_libraries(imgui PUBLIC "-framework Metal" "-framework QuartzCore" "-framework Foundation")
else()
	target_sources(imgui PRIVATE imgui/backends/imgui_impl_opengl3.cpp)
	if(APPLE)
		set_source_files_properties(imgui/backends/imgui_impl_opengl3.cpp PROPERTIES
			COMPILE_DEFINITIONS IMGUI_IMPL_OPENGL_LOADER_CUSTOM
			COMPILE_OPTIONS "-include;${CMAKE_CURRENT_SOURCE_DIR}/librw/src/gl/glad/glad.h")
		target_link_libraries(imgui PRIVATE librw)
	endif()
endif()

# no warnings from the libraries: their own warning flags are dropped and replaced with /W0 (-w elsewhere)
function(silence_warnings dir)
	get_property(targets DIRECTORY ${dir} PROPERTY BUILDSYSTEM_TARGETS)
	foreach(target ${targets})
		get_target_property(type ${target} TYPE)
		if(type STREQUAL "INTERFACE_LIBRARY" OR type STREQUAL "UTILITY")
			continue()
		endif()
		get_target_property(options ${target} COMPILE_OPTIONS)
		if(options)
			list(FILTER options EXCLUDE REGEX "^(/W[0-4]|/Wall|/WX|/we[0-9]+|/w[0-9][0-9]+|-W.*)$")
			# a generator expression of several -W flags is split by the list, its opening goes too or it stays unclosed
			list(FILTER options EXCLUDE REGEX ":-W")
			set_target_properties(${target} PROPERTIES COMPILE_OPTIONS "${options}")
		endif()
		if(MSVC)
			target_compile_options(${target} PRIVATE /W0)
		else()
			target_compile_options(${target} PRIVATE -w)
		endif()
	endforeach()
	get_property(subdirs DIRECTORY ${dir} PROPERTY SUBDIRECTORIES)
	foreach(subdir ${subdirs})
		silence_warnings(${subdir})
	endforeach()
endfunction()
silence_warnings(${CMAKE_CURRENT_SOURCE_DIR})
