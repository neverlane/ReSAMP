# moonloader's built-in libraries, upstream's code as it is
add_library(moonloader_libraries STATIC
	luasocket/auxiliar.c
	luasocket/buffer.c
	luasocket/compat.c
	luasocket/except.c
	luasocket/inet.c
	luasocket/io.c
	luasocket/luasocket.c
	luasocket/mime.c
	luasocket/options.c
	luasocket/select.c
	luasocket/tcp.c
	luasocket/timeout.c
	luasocket/udp.c
	cjson/fpconv.c
	cjson/lua_cjson.c
	cjson/strbuf.c
	md5/des56.c
	md5/ldes56.c
	md5/md5.c
	md5/md5lib.c
	base64/lbase64.c
	lfs/lfs.c
	lpeg/lpcap.c
	lpeg/lpcode.c
	lpeg/lpcset.c
	lpeg/lpprint.c
	lpeg/lptree.c
	lpeg/lpvm.c
	effil/channel.cpp
	effil/function.cpp
	effil/garbage-collector.cpp
	effil/gc-data.cpp
	effil/logger.cpp
	effil/lua-helpers.cpp
	effil/lua-module.cpp
	effil/shared-table.cpp
	effil/stored-object.cpp
	effil/threading.cpp
	lanes/compat.c
	lanes/deep.c
	lanes/keeper.c
	lanes/lanes.c
	lanes/threading.c
	lanes/tools.c
	mimgui/mimgui.cpp
	moonimgui/moonimgui_core.cpp
	moonimgui/moonimgui_draw.cpp
	moonimgui/moonimgui_demo.cpp
	moonimgui/moonimgui.cpp)
target_link_libraries(moonloader_libraries PRIVATE luajit)
set_target_properties(moonloader_libraries PROPERTIES CXX_STANDARD 17 POSITION_INDEPENDENT_CODE ON
	C_VISIBILITY_PRESET hidden CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)
target_include_directories(moonloader_libraries PRIVATE effil/sol)
target_compile_definitions(moonloader_libraries PRIVATE SOL_EXCEPTIONS_SAFE_PROPAGATION)
target_compile_definitions(moonloader_libraries PRIVATE LUASOCKET_API= LFS_EXPORT= LANES_API= EFFIL_NO_EXPORT)
if(WIN32)
	target_sources(moonloader_libraries PRIVATE luasocket/wsocket.c)
	target_compile_definitions(moonloader_libraries PRIVATE _WIN32_WINNT=0x0601 _CRT_SECURE_NO_WARNINGS _WINSOCK_DEPRECATED_NO_WARNINGS
		DISABLE_INVALID_NUMBERS)
	target_link_libraries(moonloader_libraries PRIVATE ws2_32)
else()
	target_sources(moonloader_libraries PRIVATE luasocket/usocket.c)
	target_compile_definitions(moonloader_libraries PRIVATE _GNU_SOURCE)
	find_package(Threads REQUIRED)
	target_link_libraries(moonloader_libraries PRIVATE Threads::Threads)
endif()
if(MSVC)
	target_compile_options(moonloader_libraries PRIVATE /W0)
	set_source_files_properties(cjson/lua_cjson.c PROPERTIES COMPILE_DEFINITIONS strncasecmp=_strnicmp)
else()
	target_compile_options(moonloader_libraries PRIVATE -w)
endif()
