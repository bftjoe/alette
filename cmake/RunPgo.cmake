find_program(LLVM_PROFDATA_EXECUTABLE llvm-profdata REQUIRED)

set(pgo_dir "${ALETTE_BINARY_DIR}/pgo-data")
set(profile_raw "${pgo_dir}/default.profraw")
set(profile_data "${pgo_dir}/alette.profdata")
set(generate_dir "${pgo_dir}/generate")
set(use_dir "${pgo_dir}/use")

file(MAKE_DIRECTORY "${pgo_dir}")
file(REMOVE "${profile_raw}" "${profile_data}")

function(configure_pgo_build build_dir mode)
    set(configure_command
        "${CMAKE_COMMAND}"
        -S "${ALETTE_SOURCE_DIR}"
        -B "${build_dir}"
        -G "${ALETTE_CMAKE_GENERATOR}"
        "-DCMAKE_CXX_COMPILER=${ALETTE_CXX_COMPILER}"
        "-DCMAKE_BUILD_TYPE=Release"
        "-DALETTE_PGO_MODE=${mode}"
        "-DALETTE_PGO_PROFILE_DATA=${profile_data}"
    )
    if(ALETTE_GENERATOR_PLATFORM)
        list(APPEND configure_command -A "${ALETTE_GENERATOR_PLATFORM}")
    endif()
    if(ALETTE_GENERATOR_TOOLSET)
        list(APPEND configure_command -T "${ALETTE_GENERATOR_TOOLSET}")
    endif()
    if(ALETTE_TOOLCHAIN_FILE)
        list(APPEND configure_command "-DCMAKE_TOOLCHAIN_FILE=${ALETTE_TOOLCHAIN_FILE}")
    endif()

    execute_process(
        COMMAND ${configure_command}
        RESULT_VARIABLE result
    )
    if(NOT result EQUAL 0)
        message(FATAL_ERROR "Failed to configure the PGO ${mode} build")
    endif()

    execute_process(
        COMMAND "${CMAKE_COMMAND}" --build "${build_dir}" --config Release --target alette
        RESULT_VARIABLE result
    )
    if(NOT result EQUAL 0)
        message(FATAL_ERROR "Failed to build the PGO ${mode} executable")
    endif()
endfunction()

function(find_built_alette build_dir output_var)
    if(WIN32)
        set(executable_name "alette.exe")
    else()
        set(executable_name "alette")
    endif()
    file(GLOB_RECURSE executables LIST_DIRECTORIES FALSE "${build_dir}/${executable_name}")
    list(LENGTH executables executable_count)
    if(NOT executable_count EQUAL 1)
        message(FATAL_ERROR "Expected one ${executable_name} executable in ${build_dir}")
    endif()
    list(GET executables 0 executable)
    set(${output_var} "${executable}" PARENT_SCOPE)
endfunction()

configure_pgo_build("${generate_dir}" "GENERATE")
find_built_alette("${generate_dir}" instrumented_executable)

execute_process(
    COMMAND "${CMAKE_COMMAND}" -E env "LLVM_PROFILE_FILE=${profile_raw}" "${instrumented_executable}" bench
    RESULT_VARIABLE result
)
if(NOT result EQUAL 0)
    message(FATAL_ERROR "The instrumented benchmark failed")
endif()

execute_process(
    COMMAND "${LLVM_PROFDATA_EXECUTABLE}" merge "-output=${profile_data}" "${profile_raw}"
    RESULT_VARIABLE result
)
if(NOT result EQUAL 0)
    message(FATAL_ERROR "Failed to merge PGO profile data")
endif()

configure_pgo_build("${use_dir}" "USE")
find_built_alette("${use_dir}" optimized_executable)

if(WIN32)
    set(pgo_output "${ALETTE_BINARY_DIR}/alette-pgo.exe")
else()
    set(pgo_output "${ALETTE_BINARY_DIR}/alette-pgo")
endif()
file(COPY_FILE "${optimized_executable}" "${pgo_output}" ONLY_IF_DIFFERENT)
file(REMOVE "${profile_raw}" "${profile_data}")

message(STATUS "PGO executable created: ${pgo_output}")
