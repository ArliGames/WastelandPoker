# Offline CMake build for the Wasteland Poker F4SE plugin.
#
# The upstream template builds with xmake (see xmake.lua), but xmake fetches its
# packages from github.com, which this machine's build sandbox cannot reach.
# This file builds the same sources with plain CMake + MSVC, using vendored copies:
#   lib/commonlibf4                      libxse/commonlibf4      @ 5bf0ee911e9a4218638617271940cc4103a52e97
#   lib/commonlibf4/lib/commonlib-shared libxse/commonlib-shared @ def5f6c93db28d20307d8e55a62118fc1c4f0b6c
#   extern/spdlog                        gabime/spdlog v1.16.0   @ 486b55554f11c9cccc913e11a87085b2a91f706f
#
# Build (from a "x64 Native Tools" prompt, or let CMake find MSVC):
#   cmake -S . -B build -G "Visual Studio 17 2022" -A x64
#   cmake --build build --config Release

cmake_minimum_required(VERSION 3.24)
project(WastelandPoker VERSION 1.1.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE ON)

# --- plugin metadata (mirrors the xmake commonlibf4.plugin rule) -------------
set(PLUGIN_NAME        "WastelandPoker")
set(PLUGIN_AUTHOR      "ArliGames")
set(PLUGIN_DESCRIPTION "A buildable poker table for settlements in Fallout 4")

# --- spdlog (compiled, std::format, wchar support) ---------------------------
set(SPDLOG_USE_STD_FORMAT ON CACHE BOOL "" FORCE)
set(SPDLOG_WCHAR_SUPPORT  ON CACHE BOOL "" FORCE)
set(SPDLOG_BUILD_SHARED   OFF CACHE BOOL "" FORCE)
add_subdirectory(extern/spdlog EXCLUDE_FROM_ALL)

# --- shared compile flags (from commonlib-shared xmake.lua) ------------------
# build 175: no folder of this computer in the DLL (they have the Windows user's name in them): /d1trimfile for the paths in checks (no backslash at its end: that swallows the quote and the switch after it), /PDBALTPATH below
file(TO_NATIVE_PATH "${CMAKE_CURRENT_SOURCE_DIR}" WIN_SOURCE_DIR)
add_library(commonlib_flags INTERFACE)
target_compile_options(commonlib_flags INTERFACE
    /EHsc /permissive- /utf-8
    /bigobj /cgthreads8 /diagnostics:caret /external:W0
    /fp:contract /fp:except- /guard:cf-
    /Zc:enumTypes /Zc:preprocessor /Zc:templateScope /Zc:__cplusplus
    /wd4200 /wd4201 /wd4324
    /we4715
    /MP
    "/d1trimfile:${WIN_SOURCE_DIR}"
)

# --- commonlib-shared --------------------------------------------------------
set(CLS_DIR ${CMAKE_CURRENT_SOURCE_DIR}/lib/commonlibf4/lib/commonlib-shared)
file(GLOB_RECURSE CLS_SOURCES CONFIGURE_DEPENDS ${CLS_DIR}/src/*.cpp)
add_library(commonlib-shared STATIC ${CLS_SOURCES})
target_include_directories(commonlib-shared PUBLIC ${CLS_DIR}/include)
target_link_libraries(commonlib-shared PUBLIC
    commonlib_flags spdlog::spdlog
    advapi32 bcrypt d3d11 d3dcompiler dbghelp dxgi ole32 shell32 user32 version ws2_32)
target_precompile_headers(commonlib-shared PRIVATE ${CLS_DIR}/src/REX/PCH.h)

# --- commonlibf4 -------------------------------------------------------------
set(CLF4_DIR ${CMAKE_CURRENT_SOURCE_DIR}/lib/commonlibf4)
file(GLOB_RECURSE CLF4_SOURCES CONFIGURE_DEPENDS ${CLF4_DIR}/src/*.cpp)
add_library(commonlibf4 STATIC ${CLF4_SOURCES})
target_include_directories(commonlibf4 PUBLIC ${CLF4_DIR}/include)
target_link_libraries(commonlibf4 PUBLIC commonlib-shared)
target_precompile_headers(commonlibf4 PRIVATE ${CLF4_DIR}/include/F4SE/Impl/PCH.h)

# --- generated plugin version block + resource -------------------------------
set(COMMONLIB_PLUGIN_NAME        ${PLUGIN_NAME})
set(COMMONLIB_PLUGIN_AUTHOR      ${PLUGIN_AUTHOR})
set(COMMONLIB_PLUGIN_CONTACT     "")
set(COMMONLIB_PLUGIN_DESCRIPTION ${PLUGIN_DESCRIPTION})
set(COMMONLIB_PLUGIN_LICENSE     "GPL-3.0 License")
set(COMMONLIB_PLUGIN_VERSION       ${PROJECT_VERSION})
set(COMMONLIB_PLUGIN_VERSION_MAJOR ${PROJECT_VERSION_MAJOR})
set(COMMONLIB_PLUGIN_VERSION_MINOR ${PROJECT_VERSION_MINOR})
set(COMMONLIB_PLUGIN_VERSION_PATCH ${PROJECT_VERSION_PATCH})
set(COMMONLIB_PLUGIN_XSE_VERSION_MAJOR 0)
set(COMMONLIB_PLUGIN_XSE_VERSION_MINOR 0)
set(COMMONLIB_PLUGIN_XSE_VERSION_PATCH 0)
set(COMMONLIB_PROJECT_NAME          ${PROJECT_NAME})
set(COMMONLIB_PROJECT_VERSION       ${PROJECT_VERSION})
set(COMMONLIB_PROJECT_VERSION_MAJOR ${PROJECT_VERSION_MAJOR})
set(COMMONLIB_PROJECT_VERSION_MINOR ${PROJECT_VERSION_MINOR})
set(COMMONLIB_PROJECT_VERSION_PATCH ${PROJECT_VERSION_PATCH})
# Address Library on, sig scanning off, struct layout dependent (template defaults).
set(COMMONLIBF4_OPTION_SIG_SCANNING     false)
set(COMMONLIBF4_OPTION_ADDRESS_LIBRARY  true)
set(COMMONLIBF4_OPTION_NO_STRUCT_USE    false)
set(COMMONLIBF4_OPTION_LAYOUT_DEPENDENT true)

configure_file(${CLF4_DIR}/res/commonlibf4-plugin.cpp.in ${CMAKE_CURRENT_BINARY_DIR}/gen/commonlibf4-plugin.cpp)
configure_file(${CLS_DIR}/res/commonlib-plugin.rc.in      ${CMAKE_CURRENT_BINARY_DIR}/gen/commonlib-plugin.rc)

# --- the plugin --------------------------------------------------------------
file(GLOB_RECURSE PLUGIN_SOURCES CONFIGURE_DEPENDS src/*.cpp src/*.h)
add_library(${PROJECT_NAME} SHARED
    ${PLUGIN_SOURCES}
    ${CMAKE_CURRENT_BINARY_DIR}/gen/commonlibf4-plugin.cpp
    ${CMAKE_CURRENT_BINARY_DIR}/gen/commonlib-plugin.rc)
target_include_directories(${PROJECT_NAME} PRIVATE src)
target_link_libraries(${PROJECT_NAME} PRIVATE commonlibf4 xinput gdi32)
# Platform.cpp includes <Windows.h>; keep it away from the CommonLibF4 PCH
set_source_files_properties(src/Platform.cpp PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
set_source_files_properties(src/CrashLog.cpp PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
target_precompile_headers(${PROJECT_NAME} PRIVATE src/pch.h)
target_compile_options(${PROJECT_NAME} PRIVATE /W4)
target_link_options(${PROJECT_NAME} PRIVATE
    "$<$<CONFIG:Release>:/OPT:REF;/OPT:ICF;/DEBUG:FULL;/PDBALTPATH:${PROJECT_NAME}.pdb>")

# Optional: set FO4_PLUGINS_DIR to copy the DLL after each build, e.g.
#   -DFO4_PLUGINS_DIR="C:/Program Files (x86)/Steam/steamapps/common/Fallout 4/Data/F4SE/Plugins"
set(FO4_PLUGINS_DIR "" CACHE PATH "Copy the built DLL here after build (empty = off)")
if(FO4_PLUGINS_DIR)
    add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:${PROJECT_NAME}> "${FO4_PLUGINS_DIR}")
endif()
