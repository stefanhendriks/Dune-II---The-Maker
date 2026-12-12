cmake_minimum_required(VERSION 3.21)

project(d2tm)

find_program(CCACHE_PROGRAM ccache)
if(CCACHE_PROGRAM AND NOT CMAKE_CXX_COMPILER_LAUNCHER)
  set(CMAKE_C_COMPILER_LAUNCHER ${CCACHE_PROGRAM})
  set(CMAKE_CXX_COMPILER_LAUNCHER ${CCACHE_PROGRAM})
endif()

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    message(STATUS "No build type selected, defaulting to Debug")
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

message(STATUS "Build type: ${CMAKE_BUILD_TYPE}")

if(DEFINED ENV{ENV_D2TM_VERSION})
    set(D2TM_VERSION "$ENV{ENV_D2TM_VERSION}")
elseif(DEFINED ENV{GITHUB_SHA})
    set(D2TM_VERSION "$ENV{GITHUB_SHA}")
else()
    set(D2TM_VERSION "unset")
endif()

message(STATUS "D2TM-Version determined to be: ${D2TM_VERSION}")

string(TIMESTAMP D2TM_BUILD_DATETIME "Built at %d-%m-%Y %H:%M:%S")

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/src/include/config.h.in"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/include/config.h"
)

add_library(cpp_stacktrace INTERFACE)

# The game needs SDL3_ttf, the unit tests do not. `-DD2TM_BUILD_GAME=OFF` configures without SDL3_ttf and leaves
# the game out of the default build target, so only d2tm_tests (and the seedgen tests) are built.
option(D2TM_BUILD_GAME "Build the game executable (needs SDL3_ttf)" ON)

# --- SDL3 detection -----------------------------------------------------------

if(APPLE)
    message(STATUS "Using pkg-config to locate SDL3 libraries on macOS")

    find_package(PkgConfig REQUIRED)

    # brew's sdl3-mixer requires fluidsynth, which requires the keg-only readline. Without readline on the
    # pkg-config path, pkg-config cannot resolve sdl3-mixer and its link flags (-lSDL3_mixer) come out empty.
    foreach(READLINE_PC_DIR /opt/homebrew/opt/readline/lib/pkgconfig /usr/local/opt/readline/lib/pkgconfig)
        if(EXISTS "${READLINE_PC_DIR}")
            set(ENV{PKG_CONFIG_PATH} "$ENV{PKG_CONFIG_PATH}:${READLINE_PC_DIR}")
        endif()
    endforeach()

    pkg_check_modules(SDL3       REQUIRED sdl3)
    pkg_check_modules(SDL3_IMAGE REQUIRED sdl3-image)
    if(D2TM_BUILD_GAME)
        pkg_check_modules(SDL3_TTF REQUIRED sdl3-ttf)
    endif()
    pkg_check_modules(SDL3_MIXER REQUIRED sdl3-mixer)

    if(EXISTS "/opt/homebrew/bin/brew")
        set(HOMEBREW_PREFIX "/opt/homebrew")
    else()
        set(HOMEBREW_PREFIX "/usr/local")
    endif()

    set(CMAKE_PREFIX_PATH
        "${HOMEBREW_PREFIX}"
        "${HOMEBREW_PREFIX}/opt/lapack"
        "${HOMEBREW_PREFIX}/opt/openblas"
    )

    include_directories(
        ${SDL3_INCLUDE_DIRS}
        ${SDL3_IMAGE_INCLUDE_DIRS}
        ${SDL3_TTF_INCLUDE_DIRS}
        ${SDL3_MIXER_INCLUDE_DIRS}
    )

    link_directories(
        ${SDL3_LIBRARY_DIRS}
        ${SDL3_IMAGE_LIBRARY_DIRS}
        ${SDL3_TTF_LIBRARY_DIRS}
        ${SDL3_MIXER_LIBRARY_DIRS}
    )

else()
    message(STATUS "Using CMake's find_package to locate SDL3 libraries")

    find_package(SDL3       REQUIRED)
    find_package(SDL3_image REQUIRED)
    find_package(SDL3_mixer REQUIRED)
    if(D2TM_BUILD_GAME)
        find_package(SDL3_ttf REQUIRED)
        set(D2TM_TTF_LIBS SDL3_ttf)
    endif()

    link_libraries(SDL3 ${D2TM_TTF_LIBS} SDL3_mixer SDL3_image)
endif()

# --- Sources & tests ----------------------------------------------------------

add_subdirectory(src)

enable_testing()
add_subdirectory(tests)

# --- Executable ---------------------------------------------------------------

if(WIN32)
    set(D2TM_PLATFORM_SOURCES Script.rc)
endif()

if(D2TM_BUILD_GAME)
    add_executable(${PROJECT_NAME} ${D2TM_SRC} ${D2TM_PLATFORM_SOURCES})
else()
    # still defined (the platform settings below configure it and cpp_stacktrace), but never built by default
    add_executable(${PROJECT_NAME} EXCLUDE_FROM_ALL ${D2TM_SRC} ${D2TM_PLATFORM_SOURCES})
endif()

# Coverage report (see tests/CMakeLists.txt): compile the game with --coverage too, so lcov can build a zero
# baseline over all of src/ and the percentage is not limited to the files the unit tests happen to compile.
if(D2TM_COVERAGE)
    target_compile_options(${PROJECT_NAME} PRIVATE --coverage -O0 -g)
    target_link_options(${PROJECT_NAME} PRIVATE --coverage)
endif()

target_include_directories(${PROJECT_NAME}
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${CMAKE_CURRENT_SOURCE_DIR}/src/include
        /usr/local/include
)

# --- Compile options ----------------------------------------------------------

set(D2TM_COMMON_WARNINGS
    -Wall
    -Wextra
    -Wpedantic
    -Wzero-as-null-pointer-constant
    -Wextra-semi
)

# Treat warnings as errors on CI (GitHub Actions sets CI=true) so nothing slips
# past a PR build, but not for local development builds by default, so a dirty
# in-progress local build isn't blocked by them. Opt in locally with
# `cmake .. -DD2TM_WERROR=ON` to reproduce the CI build's strictness.
option(D2TM_WERROR "Treat warnings as errors, like CI does" OFF)
if(DEFINED ENV{CI} OR D2TM_WERROR)
    list(APPEND D2TM_COMMON_WARNINGS -Werror)
endif()

if(APPLE)
    target_compile_definitions(${PROJECT_NAME} PRIVATE D2TM_CLANG=1)

    set(ALL_SDL_LIBS ${SDL3_LIBRARIES} ${SDL3_IMAGE_LIBRARIES} ${SDL3_TTF_LIBRARIES} ${SDL3_MIXER_LIBRARIES})
    list(REMOVE_DUPLICATES ALL_SDL_LIBS)
    target_link_libraries(${PROJECT_NAME} PRIVATE ${ALL_SDL_LIBS})

    target_compile_options(${PROJECT_NAME}
        PRIVATE
            ${D2TM_OPTMIZATION}
            ${D2TM_COMMON_WARNINGS}
            -Wno-unused-private-field
    )

elseif(UNIX)
    target_compile_options(${PROJECT_NAME}
        PRIVATE
            ${D2TM_OPTMIZATION}
            ${D2TM_COMMON_WARNINGS}
            -Wno-dangling-reference
            -Wuseless-cast
            -Wredundant-tags
    )

    if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        target_link_libraries(cpp_stacktrace INTERFACE stdc++exp)
    else()
        find_library(LIBSTDCXXEXP stdc++exp)
        if(LIBSTDCXXEXP)
            target_link_libraries(cpp_stacktrace INTERFACE ${LIBSTDCXXEXP})
        else()
            target_compile_definitions(cpp_stacktrace INTERFACE DISABLE_D2TM_STACKTRACE)
        endif()
    endif()

else()
    target_compile_options(${PROJECT_NAME}
        PRIVATE
            ${D2TM_OPTMIZATION}
            ${D2TM_COMMON_WARNINGS}
            -Wno-dangling-reference
            -Wuseless-cast
            -Wredundant-tags
    )

    target_link_libraries(${PROJECT_NAME}
        PRIVATE
            -static-libgcc
            -static-libstdc++
            -lmingw32
            -lSDL3
            -mwindows
    )

    # std::stacktrace needs libstdc++exp (GCC 14+); disable it if the toolchain doesn't ship it.
    find_library(LIBSTDCXXEXP stdc++exp)
    if(LIBSTDCXXEXP)
        target_link_libraries(cpp_stacktrace INTERFACE ${LIBSTDCXXEXP})
    else()
        target_compile_definitions(cpp_stacktrace INTERFACE DISABLE_D2TM_STACKTRACE)
    endif()

    # /DEBUG is MSVC-only; MinGW's ld treats it as an input file. MinGW gets debug info from -g.
    if(MSVC)
        target_link_options(cpp_stacktrace INTERFACE $<$<CONFIG:Debug>:/DEBUG>)
    endif()
endif()

target_link_libraries(${PROJECT_NAME} PRIVATE cpp_stacktrace)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
