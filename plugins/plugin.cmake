# a plugin of the game's: plugins/<name>.dll2 (.so2) next to it, all it takes from it is include/resamp_plugin.h
function(add_resamp_plugin name)
	add_library(${name} MODULE ${ARGN})
	# the game's sources only for the standalone headers: Core's extensions and Platform/common.h
	target_include_directories(${name} PRIVATE ${CMAKE_SOURCE_DIR}/include ${GTA_SRC_DIR})
	target_compile_definitions(${name} PRIVATE $<UPPER_CASE:$<CONFIG>>_BUILD $<$<CONFIG:Mixed>:NDEBUG>)
	set_target_properties(${name} PROPERTIES
		CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF
		C_VISIBILITY_PRESET hidden CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON
		PREFIX ""
		LIBRARY_OUTPUT_DIRECTORY ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/plugins)
	if(WIN32)
		set_target_properties(${name} PROPERTIES SUFFIX .dll2)
		target_compile_definitions(${name} PRIVATE WIN32 _WINDOWS _CRT_SECURE_NO_WARNINGS)
		if(MSVC)
			target_compile_options(${name} PRIVATE ${GTA_MSVC_WARNINGS})
			target_link_options(${name} PRIVATE /PDBALTPATH:$<TARGET_PDB_FILE_NAME:${name}>)
		endif()
	else()
		set_target_properties(${name} PROPERTIES SUFFIX .so2)
	endif()
endfunction()
