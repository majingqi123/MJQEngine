# CMake/CompilerOptions.cmake
# Defines internal compiler warning/conformance option targets and Windows SDK checks.

include_guard(GLOBAL)

function(mjq_verify_windows_sdk)
    if(WIN32 AND MJQ_REQUIRED_WINDOWS_SDK)
        set(_mjq_actual_sdk "$ENV{WindowsSDKVersion}")
        string(REGEX REPLACE "[/\\\\]+$" "" _mjq_actual_sdk "${_mjq_actual_sdk}")
        if(NOT _mjq_actual_sdk)
            message(FATAL_ERROR
                "MJQ_REQUIRED_WINDOWS_SDK='${MJQ_REQUIRED_WINDOWS_SDK}' is configured, "
                "but environment variable WindowsSDKVersion is empty. "
                "Initialize the MSVC environment via vcvarsall.bat x64 ${MJQ_REQUIRED_WINDOWS_SDK}."
            )
        elseif(NOT _mjq_actual_sdk STREQUAL MJQ_REQUIRED_WINDOWS_SDK)
            message(FATAL_ERROR
                "Windows SDK mismatch: required '${MJQ_REQUIRED_WINDOWS_SDK}', "
                "active environment reports '${_mjq_actual_sdk}'."
            )
        endif()
    endif()
endfunction()

function(mjq_apply_global_utf8)
    if(PROJECT_IS_TOP_LEVEL)
        if(CMAKE_C_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
            add_compile_options($<$<COMPILE_LANGUAGE:C>:/utf-8>)
        endif()
        if(CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
            add_compile_options($<$<COMPILE_LANGUAGE:CXX>:/utf-8>)
        endif()
    endif()
endfunction()

function(mjq_setup_compiler_option_targets)
    if(NOT TARGET MJQBuildOptions)
        add_library(MJQBuildOptions INTERFACE)
        if(CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
            target_compile_options(MJQBuildOptions INTERFACE
                $<$<COMPILE_LANGUAGE:CXX>:/W4>
                $<$<COMPILE_LANGUAGE:CXX>:/Zc:__cplusplus>
                $<$<COMPILE_LANGUAGE:CXX>:/Zc:preprocessor>
            )
        elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
            target_compile_options(MJQBuildOptions INTERFACE
                $<$<COMPILE_LANGUAGE:CXX>:-Wall>
                $<$<COMPILE_LANGUAGE:CXX>:-Wextra>
                $<$<COMPILE_LANGUAGE:CXX>:-Wpedantic>
            )
        endif()
    endif()

    if(NOT TARGET MJQPlatformOptions)
        add_library(MJQPlatformOptions INTERFACE)
        if(WIN32)
            target_compile_definitions(MJQPlatformOptions INTERFACE
                NOMINMAX
                WIN32_LEAN_AND_MEAN
                UNICODE
                _UNICODE
            )
        endif()
    endif()
endfunction()

