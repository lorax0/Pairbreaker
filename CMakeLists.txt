cmake_minimum_required(VERSION 3.25)

project(Pairbreaker
    VERSION 1.0.0
    DESCRIPTION "Five-in-a-row board game with captures and an alpha-beta bot"
    LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(PAIRBREAKER_BUILD_TESTS "Build the unit tests" ${PROJECT_IS_TOP_LEVEL})
option(PAIRBREAKER_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)
option(PAIRBREAKER_SANITIZE "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
option(PAIRBREAKER_FUZZ "Build the libFuzzer targets (Clang only)" OFF)
option(PAIRBREAKER_COVERAGE "Build with coverage instrumentation (GCC or Clang)" OFF)

add_library(pairbreaker_warnings INTERFACE)
if(MSVC)
    target_compile_options(pairbreaker_warnings INTERFACE /W4 /permissive- /utf-8)
    if(PAIRBREAKER_WARNINGS_AS_ERRORS)
        target_compile_options(pairbreaker_warnings INTERFACE /WX)
    endif()
else()
    target_compile_options(pairbreaker_warnings INTERFACE
        -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wsign-conversion
        -Wnon-virtual-dtor -Wold-style-cast -Wimplicit-fallthrough)
    if(PAIRBREAKER_WARNINGS_AS_ERRORS)
        target_compile_options(pairbreaker_warnings INTERFACE -Werror)
    endif()
endif()

if(PAIRBREAKER_SANITIZE AND NOT MSVC)
    add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all)
    add_link_options(-fsanitize=address,undefined)
endif()

if(PAIRBREAKER_COVERAGE AND NOT MSVC)
    add_compile_options(--coverage -O0 -g)
    add_link_options(--coverage)
endif()

add_subdirectory(src/core)

if(EMSCRIPTEN)
    add_subdirectory(src/web)
else()
    add_subdirectory(src/cli)
    add_subdirectory(tools)
endif()

if(PAIRBREAKER_FUZZ)
    add_subdirectory(fuzz)
endif()

if(PAIRBREAKER_BUILD_TESTS AND NOT EMSCRIPTEN)
    enable_testing()
    add_subdirectory(tests)
endif()
