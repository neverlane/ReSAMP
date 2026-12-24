# sampfuncs' script commands as a plugin, on their own: cleo isn't needed for them
add_resamp_plugin(sampfuncs
	../shared/ScriptArgs.cpp
	Dialogs.cpp
	Downloads.cpp
	Memory.cpp
	RakNet.cpp
	Render.cpp
	Samp.cpp
	SampFuncs.cpp
	Screen.cpp
	Scripts.cpp)

target_link_libraries(sampfuncs PRIVATE CURL::libcurl)

if(WIN32)
	target_compile_definitions(sampfuncs PRIVATE _WINSOCKAPI_ CURL_STATICLIB)
	target_link_libraries(sampfuncs PRIVATE ws2_32 crypt32 secur32 bcrypt iphlpapi)
else()
	find_package(Threads REQUIRED)
	target_link_libraries(sampfuncs PRIVATE Threads::Threads)
endif()
