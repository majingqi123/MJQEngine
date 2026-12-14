cmake_minimum_required(VERSION 3.27)

project(MJQEngine
    VERSION 0.1.0
    DESCRIPTION "General-purpose real-time 3D engine runtime"
    LANGUAGES C CXX
)

option(MJQ_BUILD_SHARED "Build MJQEngine as a single shared library" OFF)
option(MJQ_BUILD_TESTS "Build MJQEngine unit tests" ${PROJECT_IS_TOP_LEVEL})
option(MJQ_BUILD_EXAMPLES "Build MJQEngine examples" ${PROJECT_IS_TOP_LEVEL})
set(MJQ_EXTERNAL_APP_DIR "" CACHE PATH "Optional path to an external application project for source-level debugging")
set(MJQ_REQUIRED_WINDOWS_SDK "" CACHE STRING "Optional required Windows SDK version (empty = do not enforce)")

if(PROJECT_IS_TOP_LEVEL)
    if(NOT DEFINED CMAKE_CXX_EXTENSIONS)
        set(CMAKE_CXX_EXTENSIONS OFF)
    endif()
    if(NOT DEFINED CMAKE_MSVC_RUNTIME_LIBRARY)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
    endif()
    if(NOT DEFINED CMAKE_COMPILE_WARNING_AS_ERROR)
        set(CMAKE_COMPILE_WARNING_AS_ERROR ON)
    endif()
    if(NOT DEFINED CMAKE_EXPORT_COMPILE_COMMANDS)
        set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
    endif()
    if(NOT DEFINED CMAKE_RUNTIME_OUTPUT_DIRECTORY)
        set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<CONFIG>")
    endif()
    if(NOT DEFINED CMAKE_LIBRARY_OUTPUT_DIRECTORY)
        set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib/$<CONFIG>")
    endif()
    if(NOT DEFINED CMAKE_ARCHIVE_OUTPUT_DIRECTORY)
        set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib/$<CONFIG>")
    endif()
endif()

list(APPEND CMAKE_MODULE_PATH "${PROJECT_SOURCE_DIR}/CMake")

include(CompilerOptions)
include(Dependencies)
include(PackageConfig)

mjq_verify_windows_sdk()
mjq_apply_global_utf8()
mjq_setup_compiler_option_targets()
mjq_add_third_party_dependencies()

add_subdirectory(Source)

if(MJQ_BUILD_EXAMPLES)
    add_subdirectory(Examples)
endif()

if(MJQ_BUILD_TESTS)
    enable_testing()
    add_subdirectory(Tests)
endif()

if(PROJECT_IS_TOP_LEVEL AND MJQ_EXTERNAL_APP_DIR)
    cmake_path(ABSOLUTE_PATH MJQ_EXTERNAL_APP_DIR
        BASE_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
        NORMALIZE
        OUTPUT_VARIABLE _mjq_external_app_dir
    )
    if(NOT EXISTS "${_mjq_external_app_dir}/CMakeLists.txt")
        message(FATAL_ERROR "MJQ_EXTERNAL_APP_DIR='${_mjq_external_app_dir}' (resolved relative to '${CMAKE_CURRENT_SOURCE_DIR}' if relative) does not contain a CMakeLists.txt file.")
    endif()
    message(STATUS "Mounting external debug application: ${_mjq_external_app_dir}")
    block(SCOPE_FOR VARIABLES)
        set(CMAKE_COMPILE_WARNING_AS_ERROR OFF)
        add_subdirectory("${_mjq_external_app_dir}" "${CMAKE_CURRENT_BINARY_DIR}/_external_app")
    endblock()
endif()

if(PROJECT_IS_TOP_LEVEL)
    mjq_configure_package_install()
endif()
