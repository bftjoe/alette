cmake_minimum_required(VERSION 3.25)

project(alette LANGUAGES CXX)

if(NOT CMAKE_CONFIGURATION_TYPES AND NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

set(CMAKE_CXX_STANDARD 26)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(ALETTE_PGO_MODE "OFF" CACHE STRING "PGO build mode")
set_property(CACHE ALETTE_PGO_MODE PROPERTY STRINGS OFF GENERATE USE)

add_executable(alette main.cpp)

target_compile_options(alette PRIVATE
    -fconstexpr-steps=100000000
    -fno-rtti
    -fno-exceptions
    -mbmi
    -mbmi2
    -mpopcnt
    -msse2
    -msse3
    -msse4.1
    -mavx2
    $<$<CONFIG:Debug>:-g>
    $<$<CONFIG:Debug>:-O1>
    $<$<CONFIG:Debug>:-DDEBUG>
    $<$<CONFIG:Release>:-O3>
    $<$<CONFIG:Release>:-fomit-frame-pointer>
    $<$<CONFIG:Release>:-DNDEBUG>
)

target_compile_definitions(alette PRIVATE _CRT_SECURE_NO_WARNINGS)

if(ALETTE_PGO_MODE STREQUAL "GENERATE")
    target_compile_options(alette PRIVATE -fprofile-instr-generate)
    target_link_options(alette PRIVATE -fprofile-instr-generate)
elseif(ALETTE_PGO_MODE STREQUAL "USE")
    if(NOT ALETTE_PGO_PROFILE_DATA)
        message(FATAL_ERROR "ALETTE_PGO_PROFILE_DATA is required for PGO use builds")
    endif()
    target_compile_options(alette PRIVATE "-fprofile-instr-use=${ALETTE_PGO_PROFILE_DATA}")
elseif(NOT ALETTE_PGO_MODE STREQUAL "OFF")
    message(FATAL_ERROR "ALETTE_PGO_MODE must be OFF, GENERATE, or USE")
endif()

add_custom_target(pgo
    COMMAND "${CMAKE_COMMAND}"
        "-DALETTE_SOURCE_DIR=${CMAKE_SOURCE_DIR}"
        "-DALETTE_BINARY_DIR=${CMAKE_BINARY_DIR}"
        "-DALETTE_CMAKE_GENERATOR=${CMAKE_GENERATOR}"
        "-DALETTE_GENERATOR_PLATFORM=${CMAKE_GENERATOR_PLATFORM}"
        "-DALETTE_GENERATOR_TOOLSET=${CMAKE_GENERATOR_TOOLSET}"
        "-DALETTE_CXX_COMPILER=${CMAKE_CXX_COMPILER}"
        "-DALETTE_TOOLCHAIN_FILE=${CMAKE_TOOLCHAIN_FILE}"
        -P "${CMAKE_SOURCE_DIR}/cmake/RunPgo.cmake"
    USES_TERMINAL
    VERBATIM
)
