cmake_minimum_required(VERSION 3.24)
project(EnderalAllTogether VERSION 1.0.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")

set(BUILD_TESTS OFF CACHE BOOL "" FORCE)
add_subdirectory(extern/CommonLibSSE-NG)
include(extern/CommonLibSSE-NG/cmake/CommonLibSSE.cmake)

add_commonlibsse_plugin(${PROJECT_NAME}
    AUTHOR "Nutman"
    NAME "EnderalAllTogether"
    VERSION ${PROJECT_VERSION}
    USE_ADDRESS_LIBRARY
    SOURCES
        src/main.cpp
        src/Net.cpp
        src/GlobalSync.cpp
        src/SharedValues.cpp
        src/Party.cpp
        src/ObjectiveSync.cpp
        src/Voice.cpp
        src/LineScripts.cpp
        src/Work.cpp
        src/Keys.cpp
        src/Vision.cpp
        src/SceneLog.cpp
        src/NpcLog.cpp)

target_compile_definitions(${PROJECT_NAME} PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)

# The commit, for the log: which build a player runs.
execute_process(COMMAND git describe --always --dirty --exclude=*
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    OUTPUT_VARIABLE EAT_BUILD OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
if(NOT EAT_BUILD)
    set(EAT_BUILD "unknown")
endif()
set_source_files_properties(src/main.cpp PROPERTIES COMPILE_DEFINITIONS "EAT_BUILD=\"${EAT_BUILD}\"")
# Compiled once and reused by every source (it was force-included and compiled again for each).
target_precompile_headers(${PROJECT_NAME} PRIVATE src/PCH.h)
