# luajit's makefile steps: minilua runs dynasm over the vm's dasc, buildvm makes the vm's object and the headers the
# library builds from. x64 only (windows and linux)
set(LUAJIT_SRC ${CMAKE_CURRENT_SOURCE_DIR}/luajit/src)
set(LUAJIT_GEN ${CMAKE_CURRENT_BINARY_DIR}/luajit)
file(MAKE_DIRECTORY ${LUAJIT_GEN})

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
	message(FATAL_ERROR "luajit is built for x64 only")
endif()

set(LUAJIT_LIBS lib_base.c lib_math.c lib_bit.c lib_string.c lib_table.c lib_io.c lib_os.c lib_package.c lib_debug.c
	lib_jit.c lib_ffi.c lib_buffer.c)
list(TRANSFORM LUAJIT_LIBS PREPEND ${LUAJIT_SRC}/ OUTPUT_VARIABLE LUAJIT_LIB_PATHS)

set(LUAJIT_DASM_FLAGS -D JIT -D FFI -D ENDIAN_LE -D FPU -D P64)
# not gc64 (msvcbuild's nogc64): moonloader's .luac files are the original 32-bit vm's bytecode, its call frames
# gc64 doesn't load. the lua heap stays in the low 2gb then
set(LUAJIT_DASC ${LUAJIT_SRC}/vm_x86.dasc)
if(WIN32)
	list(APPEND LUAJIT_DASM_FLAGS -D WIN)
	set(LUAJIT_VM ${LUAJIT_GEN}/lj_vm.obj)
	set(LUAJIT_VM_MODE peobj)
else()
	set(LUAJIT_VM ${LUAJIT_GEN}/lj_vm.S)
	set(LUAJIT_VM_MODE elfasm)
endif()

# minilua and buildvm run while building. a mingw cross-compile would make them .exe files the host cannot run,
# so they are host binaries; the luajit library below stays the target's
if(CMAKE_CROSSCOMPILING)
	find_program(LUAJIT_HOST_CC NAMES gcc cc REQUIRED)
	add_custom_command(OUTPUT ${LUAJIT_GEN}/luajit_minilua
		COMMAND ${LUAJIT_HOST_CC} -O2 -o ${LUAJIT_GEN}/luajit_minilua ${LUAJIT_SRC}/host/minilua.c -lm
		DEPENDS ${LUAJIT_SRC}/host/minilua.c
		VERBATIM)
	set(LUAJIT_MINILUA ${LUAJIT_GEN}/luajit_minilua)
else()
	add_executable(luajit_minilua ${LUAJIT_SRC}/host/minilua.c)
	if(NOT WIN32)
		target_link_libraries(luajit_minilua PRIVATE m)
	endif()
	set(LUAJIT_MINILUA luajit_minilua)
endif()

add_custom_command(OUTPUT ${LUAJIT_GEN}/buildvm_arch.h
	COMMAND ${LUAJIT_MINILUA} ${CMAKE_CURRENT_SOURCE_DIR}/luajit/dynasm/dynasm.lua -LN ${LUAJIT_DASM_FLAGS}
		-o ${LUAJIT_GEN}/buildvm_arch.h ${LUAJIT_DASC}
	DEPENDS ${LUAJIT_MINILUA} ${LUAJIT_DASC}
	VERBATIM)

# the rolling release's version is the commit's time
find_package(Git QUIET)
if(GIT_FOUND)
	execute_process(COMMAND ${GIT_EXECUTABLE} show -s --format=%ct
		WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/luajit
		OUTPUT_VARIABLE LUAJIT_RELVER OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
endif()
if(NOT LUAJIT_RELVER)
	set(LUAJIT_RELVER ROLLING)
endif()
file(WRITE ${LUAJIT_GEN}/luajit_relver.txt "${LUAJIT_RELVER}\n")
add_custom_command(OUTPUT ${LUAJIT_GEN}/luajit.h
	COMMAND ${LUAJIT_MINILUA} ${LUAJIT_SRC}/host/genversion.lua ${LUAJIT_SRC}/luajit_rolling.h
		${LUAJIT_GEN}/luajit_relver.txt ${LUAJIT_GEN}/luajit.h
	DEPENDS ${LUAJIT_MINILUA} ${LUAJIT_SRC}/luajit_rolling.h ${LUAJIT_GEN}/luajit_relver.txt
	VERBATIM)

file(GLOB LUAJIT_BUILDVM_SOURCES ${LUAJIT_SRC}/host/buildvm*.c)
if(CMAKE_CROSSCOMPILING)
	add_custom_command(OUTPUT ${LUAJIT_GEN}/luajit_buildvm
		COMMAND ${LUAJIT_HOST_CC} -O2 -DLUAJIT_DISABLE_GC64 -DLUAJIT_OS=LUAJIT_OS_WINDOWS
			-I${LUAJIT_GEN} -I${LUAJIT_SRC} -I${CMAKE_CURRENT_SOURCE_DIR}/luajit/dynasm
			-o ${LUAJIT_GEN}/luajit_buildvm ${LUAJIT_BUILDVM_SOURCES} -lm
		DEPENDS ${LUAJIT_BUILDVM_SOURCES} ${LUAJIT_GEN}/buildvm_arch.h ${LUAJIT_GEN}/luajit.h
		VERBATIM)
	set(LUAJIT_BUILDVM ${LUAJIT_GEN}/luajit_buildvm)
else()
	add_executable(luajit_buildvm ${LUAJIT_BUILDVM_SOURCES} ${LUAJIT_GEN}/buildvm_arch.h ${LUAJIT_GEN}/luajit.h)
	target_include_directories(luajit_buildvm PRIVATE ${LUAJIT_GEN} ${LUAJIT_SRC} ${CMAKE_CURRENT_SOURCE_DIR}/luajit/dynasm)
	target_compile_definitions(luajit_buildvm PRIVATE _CRT_SECURE_NO_DEPRECATE LUAJIT_DISABLE_GC64)
	set(LUAJIT_BUILDVM luajit_buildvm)
endif()

set(LUAJIT_HEADERS)
foreach(mode bcdef ffdef libdef recdef)
	add_custom_command(OUTPUT ${LUAJIT_GEN}/lj_${mode}.h
		COMMAND ${LUAJIT_BUILDVM} -m ${mode} -o ${LUAJIT_GEN}/lj_${mode}.h ${LUAJIT_LIB_PATHS}
		DEPENDS ${LUAJIT_BUILDVM} ${LUAJIT_LIB_PATHS}
		VERBATIM)
	list(APPEND LUAJIT_HEADERS ${LUAJIT_GEN}/lj_${mode}.h)
endforeach()
add_custom_command(OUTPUT ${LUAJIT_GEN}/lj_folddef.h
	COMMAND ${LUAJIT_BUILDVM} -m folddef -o ${LUAJIT_GEN}/lj_folddef.h ${LUAJIT_SRC}/lj_opt_fold.c
	DEPENDS ${LUAJIT_BUILDVM} ${LUAJIT_SRC}/lj_opt_fold.c
	VERBATIM)
add_custom_command(OUTPUT ${LUAJIT_VM}
	COMMAND ${LUAJIT_BUILDVM} -m ${LUAJIT_VM_MODE} -o ${LUAJIT_VM}
	DEPENDS ${LUAJIT_BUILDVM}
	VERBATIM)

file(GLOB LUAJIT_CORE_SOURCES ${LUAJIT_SRC}/lj_*.c)
add_library(luajit ${library_type} ${LUAJIT_CORE_SOURCES} ${LUAJIT_LIB_PATHS} ${LUAJIT_SRC}/lib_aux.c ${LUAJIT_SRC}/lib_init.c ${LUAJIT_VM} ${LUAJIT_HEADERS}
	${LUAJIT_GEN}/lj_folddef.h ${LUAJIT_GEN}/luajit.h)
target_include_directories(luajit PUBLIC ${LUAJIT_GEN} ${LUAJIT_SRC})
target_compile_definitions(luajit PUBLIC LUAJIT_DISABLE_GC64)
# it goes into a plugin
set_target_properties(luajit PROPERTIES POSITION_INDEPENDENT_CODE ON)
if(WIN32)
	target_compile_definitions(luajit PRIVATE _CRT_SECURE_NO_DEPRECATE)
	if(GTA_SHARED_LIBS)
		target_compile_definitions(luajit PRIVATE LUA_BUILD_AS_DLL)
	endif()
else()
	enable_language(ASM)
	# gcc and clang always emit unwind tables, so luajit unwinds through c++ frames with them
	target_compile_definitions(luajit PRIVATE LUAJIT_UNWIND_EXTERNAL)
	target_link_libraries(luajit PUBLIC m dl)
endif()
