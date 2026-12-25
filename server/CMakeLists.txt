cmake_minimum_required(VERSION 3.24 FATAL_ERROR)
cmake_policy(SET CMP0115 NEW)
set(CMAKE_POLICY_VERSION_MINIMUM "3.5" CACHE STRING "" FORCE)
cmake_policy(SET CMP0091 NEW)
#==============================================================================#
set(PLUGIN_NAME "brownturbo-scoreboard")
set(PLUGIN_VERSION_MAJOR 0)
set(PLUGIN_VERSION_MINOR 1)
set(PLUGIN_VERSION_PATCH 0)
set(PLUGIN_VERSION_BUILD 3)
set(PLUGIN_PHASE "alpha")
#==============================================================================#
project(${PLUGIN_NAME} LANGUAGES C CXX VERSION ${PLUGIN_VERSION_MAJOR}.${PLUGIN_VERSION_MINOR}.${PLUGIN_VERSION_PATCH}.${PLUGIN_VERSION_BUILD})

set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreadedDLL" CACHE STRING "" FORCE)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${PROJECT_SOURCE_DIR}/bin)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${PROJECT_SOURCE_DIR}/bin)

set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(DEFINED CMAKE_C_COMPILER_ID)
    if(NOT CMAKE_C_COMPILER_ID STREQUAL "GNU" AND NOT CMAKE_C_COMPILER_ID STREQUAL "MSVC")
        message(FATAL_ERROR "Unsupported CMAKE_C_COMPILER_ID: '${CMAKE_C_COMPILER_ID}'...")
    endif()
elseif(DEFINED CMAKE_CXX_COMPILER_ID)
    if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND NOT CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
        message(FATAL_ERROR "Unsupported CMAKE_CXX_COMPILER_ID: '${CMAKE_CXX_COMPILER_ID}'...")
    endif()
endif()
if(DEFINED CMAKE_GENERATOR)
    if(NOT CMAKE_GENERATOR STREQUAL "Unix Makefiles" AND
       NOT CMAKE_GENERATOR STREQUAL "Ninja" AND
       NOT CMAKE_GENERATOR MATCHES "(Visual Studio)[A-Za-z0-9 ]+")
        message(FATAL_ERROR "Unsupported CMAKE_GENERATOR: '${CMAKE_GENERATOR}'...")
    endif()
endif()
if (NOT DEFINED CMAKE_CXX_STANDARD)
    set(CMAKE_CXX_STANDARD 20)
elseif (CMAKE_CXX_STANDARD LESS 20)
    message(FATAL_ERROR "CMAKE_CXX_STANDARD has been set to '${CMAKE_CXX_STANDARD}' which is lower than the minimum required standard (c++20).")
endif()
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "component MUST be compiled as 32-bit (x86).")
endif()
#==============================================================================#
add_definitions(-DHAVE_STDINT_H=1 -DHAVE_I64=1 -DPAWN_CELL_SIZE=32)

add_library(${PLUGIN_NAME} SHARED src/ScoreboardComponent.cpp src/ScoreboardNatives.cpp)
target_compile_features(${PLUGIN_NAME} PRIVATE cxx_std_20)

target_include_directories(${PLUGIN_NAME} PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${CMAKE_CURRENT_SOURCE_DIR}/../shared"
)

add_subdirectory(${CMAKE_SOURCE_DIR}/deps/omp-sdk)
target_include_directories(${PLUGIN_NAME} SYSTEM PUBLIC ${CMAKE_SOURCE_DIR}/deps/omp-sdk/include)

file(GLOB PawnNatives_HDR "${CMAKE_SOURCE_DIR}/deps/pawn-natives/*.hpp" "${CMAKE_SOURCE_DIR}/deps/pawn-natives/Internal/*.hpp")
add_library(PawnNatives OBJECT ${PawnNatives_HDR})
set_target_properties(PawnNatives PROPERTIES LINKER_LANGUAGE CXX)
if(DEFINED UNIX)
    target_compile_options(PawnNatives PRIVATE -m32 -fPIC)
    target_link_options(PawnNatives PRIVATE -m32)
endif()
target_include_directories(PawnNatives
    SYSTEM PUBLIC
        ${CMAKE_SOURCE_DIR}/deps/pawn-natives
    INTERFACE
        $<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}/deps>
        $<INSTALL_INTERFACE:>
)
target_link_libraries(PawnNatives PRIVATE OMP-SDK)

file(GLOB AMX_SRC "${CMAKE_SOURCE_DIR}/deps/amx/*.c")
if(DEFINED UNIX)
    file(GLOB AMXL_SRC "${CMAKE_SOURCE_DIR}/deps/amx/linux/*.c")
endif()
file(GLOB AMX_HDR "${CMAKE_SOURCE_DIR}/deps/amx/*.h")
if(DEFINED UNIX)
    file(GLOB AMXL_HDR "${CMAKE_SOURCE_DIR}/deps/amx/linux/*.h")
endif()
add_library(AMX ${AMX_SRC} ${AMXL_SRC} ${AMX_HDR} ${AMXL_HDR})
set_target_properties(AMX PROPERTIES LINKER_LANGUAGE CXX)
if(DEFINED UNIX)
target_compile_options(AMX PRIVATE -m32 -w -fPIC -Wno-error=incompatible-pointer-types -Wno-error=int-conversion -Wno-error=implicit-function-declaration -Wno-error=implicit-int)
target_link_options(AMX PRIVATE -m32)
endif()
target_include_directories(AMX
    SYSTEM PUBLIC
        ${CMAKE_SOURCE_DIR}/deps/amx
    INTERFACE
        $<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}/deps>
        $<INSTALL_INTERFACE:include>
)

file(GLOB RakNet_SRC "${CMAKE_SOURCE_DIR}/deps/RakNet/*.cpp")
file(GLOB RakNetE_SRC "${CMAKE_SOURCE_DIR}/deps/RakNet/Encoding/*.cpp")
file(GLOB RakNet_HDR "${CMAKE_SOURCE_DIR}/deps/RakNet/*.hpp")
file(GLOB RakNetE_HDR "${CMAKE_SOURCE_DIR}/deps/RakNet/Encoding/*.hpp")
add_library(RakNet ${RakNet_SRC} ${RakNetE_SRC} ${RakNet_HDR} ${RakNetE_HDR})
set_target_properties(RakNet PROPERTIES LINKER_LANGUAGE CXX)
if(DEFINED UNIX)
target_compile_options(RakNet PRIVATE -m32 -fPIC)
target_link_options(RakNet PRIVATE -m32)
endif()
target_include_directories(RakNet SYSTEM PUBLIC ${CMAKE_SOURCE_DIR}/deps/RakNet)
target_link_libraries(RakNet PRIVATE OMP-SDK)
target_include_directories(RakNet
    SYSTEM PUBLIC
        ${CMAKE_SOURCE_DIR}/deps/RakNet
    INTERFACE
        $<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}/deps/RakNet>
        $<INSTALL_INTERFACE:>
)

find_package(unofficial-sqlite3 CONFIG REQUIRED)
target_link_libraries(${PLUGIN_NAME} PRIVATE
    OMP-SDK
    PawnNatives
    AMX
    RakNet
    unofficial::sqlite3::sqlite3
)

if(DEFINED UNIX)
    add_definitions(-DLINUX -DENABLE_BINRELOC -D_GLIBCXX_USE_CXX11_ABI=0)

    if(CMAKE_SYSTEM_PROCESSOR MATCHES "(x86_64)|(x64)|(X64)|(amd64)|(AMD64)" OR CMAKE_SIZEOF_VOID_P EQUAL 8)
        set_property(TARGET ${PLUGIN_NAME} PROPERTY FIND_LIBRARY_USE_LIB64_PATHS OFF)
    endif()
    target_compile_options(${PLUGIN_NAME} PRIVATE
        -m32
        -Wall
        -Wextra
        -Werror
        -Wnull-dereference
        -Wpointer-arith
        -Wcast-align
        -Wwrite-strings
        -Wduplicated-cond
        -Wshift-overflow=2
        -Wformat=2
        -Wtrampolines
        -Wvector-operation-performance
        -Wno-old-style-cast
        -Wno-unused-parameter
        -Wno-attributes
        -Wno-ignored-qualifiers
        -Wno-sign-compare
        -Wno-volatile
        -Wno-type-limits
        -Wno-format-zero-length
        -Wno-array-bounds
        -Wno-stringop-overread
        -Wno-stringop-overflow
        -Wno-stringop-truncation
    )
    target_link_options(${PLUGIN_NAME} PRIVATE
        -m32
    )
    option(ENABLE_ASAN "Enable AddressSanitizer (requires LD_PRELOAD on uninstrumented hosts)" OFF)
    if(ENABLE_ASAN)
        target_compile_options(${PLUGIN_NAME} PRIVATE -fsanitize=address,leak)
        target_link_options(${PLUGIN_NAME} PRIVATE -fsanitize=address,leak -static-libasan)
    endif()
	set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -Wl,-rpath='$ORIGIN'")
elseif(DEFINED WIN32)
	if(NOT CMAKE_GENERATOR_PLATFORM STREQUAL "Win32")
		message(FATAL_ERROR "Building for Windows requires -A Win32 flag.")
    endif()

    set_property(TARGET ${PLUGIN_NAME} PROPERTY POSITION_INDEPENDENT_CODE Off)
	add_definitions(
		-D_CRT_SECURE_NO_WARNINGS
        -DHAVE_STDINT_H
		-D_WINSOCK_DEPRECATED_NO_WARNINGS
		-DWin32_LEAN_AND_MEAN
        -DWIN32_LEAN_AND_MEAN
		-D_CRT_DECLARE_NONSTDC_NAMES
		-D_CRT_NONSTDC_NO_WARNINGS
        -DWin32
        -D_Win32
        -D__STDC__
        -DWINDOWS_IGNORE_PACKING_MISMATCH
	)
    if(DEFINED CMAKE_CXX_COMPILER_ID)
        set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} /W4 /MP /EHsc /utf-8 /wd4820 /wd4625 /wd5026 /wd4626 /wd5027 /wd4464 /wd4365 /wd4514 /wd5045 /wd4710 /wd4711")
        if(CMAKE_BUILD_TYPE STREQUAL "Debug" OR CMAKE_BUILD_TYPE STREQUAL "RelWithDebInfo" OR BUILD_TESTING)
        set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} /fsanitize=address")
        endif()
        set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} /MT")
        set(CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG} /MTd")
        set(CMAKE_CXX_FLAGS_RELWITHDEBINFO "${CMAKE_CXX_FLAGS_RELWITHDEBINFO} /MTd")
    elseif(DEFINED CMAKE_C_COMPILER_ID)
        set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} /Zp4 /Wall /MP /analyze /EHsc /utf-8")
        if(CMAKE_BUILD_TYPE STREQUAL "Debug" OR CMAKE_BUILD_TYPE STREQUAL "RelWithDebInfo" OR BUILD_TESTING)
        set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} /fsanitize=address")
        endif()
        set(CMAKE_C_FLAGS_RELEASE "${CMAKE_C_FLAGS_RELEASE} /MT")
        set(CMAKE_C_FLAGS_DEBUG "${CMAKE_C_FLAGS_DEBUG} /MTd")
        set(CMAKE_C_FLAGS_RELWITHDEBINFO "${CMAKE_C_FLAGS_RELWITHDEBINFO} /MTd")
        set(CMAKE_SHARED_LINKER_FLAGS "/NOLOGO /MACHINE:X86 /INCREMENTAL:NO /NODEFAULTLIB:Win32RT")
    endif()
	# link runtime statically
    if(STATIC_BUILD)
        set(CMAKE_Win32_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
    endif()
endif()

set_target_properties(${PLUGIN_NAME} PROPERTIES
    PREFIX ""
    OUTPUT_NAME ${PLUGIN_NAME}
)

configure_file("${CMAKE_SOURCE_DIR}/../pluginconfig.h.in" "${CMAKE_SOURCE_DIR}/pluginconfig.h")

if(DEFINED WIN32)
    if (CMAKE_BUILD_TYPE STREQUAL "Debug" OR CMAKE_BUILD_TYPE STREQUAL "RelWithDebInfo" OR BUILD_TESTING)
        set(DLL_TRGT "${CMAKE_SOURCE_DIR}/vcpkg_installed/x86-windows/debug/bin")
    else()
        set(DLL_TRGT "${CMAKE_SOURCE_DIR}/vcpkg_installed/x86-windows/bin")
    endif()
    add_custom_command(TARGET ${PLUGIN_NAME} POST_BUILD
        COMMAND ${CMAKE_COMMAND}
            "-DTRGT=${DLL_TRGT}"
            "-DDEST=${CMAKE_RUNTIME_OUTPUT_DIRECTORY}"
            -P "${CMAKE_SOURCE_DIR}/CopyRuntimeDlls.cmake"
        COMMAND_EXPAND_LISTS
        VERBATIM
        COMMENT "Resolving and copying runtime DLL dependencies for ${PLUGIN_NAME}..."
    )
endif()
