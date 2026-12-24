# moonloader as a plugin
add_subdirectory(libraries)

add_resamp_plugin(moonloader
	LuaAudio.cpp
	LuaCore.cpp
	LuaDownload.cpp
	LuaGame.cpp
	LuaIni.cpp
	LuaInput.cpp
	LuaJson.cpp
	LuaLibs.cpp
	LuaMemory.cpp
	LuaOpcodes.cpp
	LuaSamp.cpp
	LuaScript.cpp
	LuaSprite.cpp
	MoonLoader.cpp
	libraries/iconv/iconv.cpp
	libraries/mimgui/backend.cpp
	libraries/moonimgui/backend.cpp
	libraries/moonmonet/moonmonet.cpp
	libraries/ssl/https.cpp)

target_link_libraries(moonloader PRIVATE luajit moonloader_libraries CURL::libcurl)

if(WIN32)
	target_compile_definitions(moonloader PRIVATE _WINSOCKAPI_ CURL_STATICLIB)
	target_link_libraries(moonloader PRIVATE iconv winmm ws2_32 crypt32 secur32 bcrypt iphlpapi imm32 shell32)
else()
	find_package(Threads REQUIRED)
	target_link_libraries(moonloader PRIVATE Threads::Threads ${CMAKE_DL_LIBS})
endif()
