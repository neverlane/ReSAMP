# luajit's makefile steps: minilua runs dynasm over the vm's dasc, buildvm makes the vm's object and the headers the
# library builds from.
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
if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(arm64|aarch64)$")
	set(LUAJIT_DASC ${LUAJIT_SRC}/vm_arm64.dasc)
	list(APPEND LUAJIT_DASM_FLAGS -D HFABI -D VER=80)
else()
	set(LUAJIT_DASC ${LUAJIT_SRC}/vm_x86.dasc)
endif()
if(WIN32)
	list(APPEND LUAJIT_DASM_FLAGS -D WIN)
	set(LUAJIT_VM ${LUAJIT_GEN}/lj_vm.obj)
	set(LUAJIT_VM_MODE peobj)
else()
	set(LUAJIT_VM ${LUAJIT_GEN}/lj_vm.S)
	if(APPLE)
		set(LUAJIT_VM_MODE machasm)
	else()
		set(LUAJIT_VM_MODE elfasm)
	endif()
endif()

add_executable(luajit_minilua ${LUAJIT_SRC}/host/minilua.c)
if(NOT WIN32)
	target_link_libraries(luajit_minilua PRIVATE m)
endif()

add_custom_command(OUTPUT ${LUAJIT_GEN}/buildvm_arch.h
	COMMAND luajit_minilua ${CMAKE_CURRENT_SOURCE_DIR}/luajit/dynasm/dynasm.lua -LN ${LUAJIT_DASM_FLAGS}
		-o ${LUAJIT_GEN}/buildvm_arch.h ${LUAJIT_DASC}
	DEPENDS luajit_minilua ${LUAJIT_DASC}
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
	COMMAND luajit_minilua ${LUAJIT_SRC}/host/genversion.lua ${LUAJIT_SRC}/luajit_rolling.h
		${LUAJIT_GEN}/luajit_relver.txt ${LUAJIT_GEN}/luajit.h
	DEPENDS luajit_minilua ${LUAJIT_SRC}/luajit_rolling.h ${LUAJIT_GEN}/luajit_relver.txt
	VERBATIM)

file(GLOB LUAJIT_BUILDVM_SOURCES ${LUAJIT_SRC}/host/buildvm*.c)
add_executable(luajit_buildvm ${LUAJIT_BUILDVM_SOURCES} ${LUAJIT_GEN}/buildvm_arch.h ${LUAJIT_GEN}/luajit.h)
target_include_directories(luajit_buildvm PRIVATE ${LUAJIT_GEN} ${LUAJIT_SRC} ${CMAKE_CURRENT_SOURCE_DIR}/luajit/dynasm)
target_compile_definitions(luajit_buildvm PRIVATE _CRT_SECURE_NO_DEPRECATE LUAJIT_DISABLE_GC64 LUAJIT_TARGET=LUAJIT_ARCH_${CMAKE_SYSTEM_PROCESSOR})

set(LUAJIT_HEADERS)
foreach(mode bcdef ffdef libdef recdef)
	add_custom_command(OUTPUT ${LUAJIT_GEN}/lj_${mode}.h
		COMMAND luajit_buildvm -m ${mode} -o ${LUAJIT_GEN}/lj_${mode}.h ${LUAJIT_LIB_PATHS}
		DEPENDS luajit_buildvm ${LUAJIT_LIB_PATHS}
		VERBATIM)
	list(APPEND LUAJIT_HEADERS ${LUAJIT_GEN}/lj_${mode}.h)
endforeach()
add_custom_command(OUTPUT ${LUAJIT_GEN}/lj_folddef.h
	COMMAND luajit_buildvm -m folddef -o ${LUAJIT_GEN}/lj_folddef.h ${LUAJIT_SRC}/lj_opt_fold.c
	DEPENDS luajit_buildvm ${LUAJIT_SRC}/lj_opt_fold.c
	VERBATIM)
add_custom_command(OUTPUT ${LUAJIT_VM}
	COMMAND luajit_buildvm -m ${LUAJIT_VM_MODE} -o ${LUAJIT_VM}
	DEPENDS luajit_buildvm
	VERBATIM)

file(GLOB LUAJIT_CORE_SOURCES ${LUAJIT_SRC}/lj_*.c)
add_library(luajit STATIC ${LUAJIT_CORE_SOURCES} ${LUAJIT_LIB_PATHS} ${LUAJIT_SRC}/lib_aux.c ${LUAJIT_SRC}/lib_init.c ${LUAJIT_VM} ${LUAJIT_HEADERS}
	${LUAJIT_GEN}/lj_folddef.h ${LUAJIT_GEN}/luajit.h)
target_include_directories(luajit PUBLIC ${LUAJIT_GEN} ${LUAJIT_SRC})
target_compile_definitions(luajit PUBLIC LUAJIT_DISABLE_GC64 LUAJIT_TARGET=LUAJIT_ARCH_${CMAKE_SYSTEM_PROCESSOR})
# it goes into a plugin
set_target_properties(luajit PROPERTIES POSITION_INDEPENDENT_CODE ON)
if(WIN32)
	target_compile_definitions(luajit PRIVATE _CRT_SECURE_NO_DEPRECATE)
else()
	enable_language(ASM)
	# gcc and clang always emit unwind tables, so luajit unwinds through c++ frames with them
	target_compile_definitions(luajit PRIVATE LUAJIT_UNWIND_EXTERNAL)
	target_link_libraries(luajit PUBLIC m dl)
endif()
