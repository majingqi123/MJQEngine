include(GNUInstallDirs)
include(GenerateExportHeader)

set(CMAKE_DEBUG_POSTFIX "d")

set(_mjq_core_headers
    "${CMAKE_CURRENT_SOURCE_DIR}/Core/Include/MJQ/Core/Assert.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/Core/Include/MJQ/Core/BuildInfo.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/Core/Include/MJQ/Core/Core.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/Core/Include/MJQ/Core/Error.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/Core/Include/MJQ/Core/Format.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/Core/Include/MJQ/Core/Handle.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/Core/Include/MJQ/Core/Log.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/Core/Include/MJQ/Core/Math/Geometry.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/Core/Include/MJQ/Core/Math/Math.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/Core/Include/MJQ/Core/Math/MathCommon.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/Core/Include/MJQ/Core/Math/Matrix.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/Core/Include/MJQ/Core/Math/Quaternion.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/Core/Include/MJQ/Core/Math/Vector.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/Core/Include/MJQ/Core/Memory.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/Core/Include/MJQ/Core/NativeWindowHandle.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/Core/Include/MJQ/Core/Result.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/Core/Include/MJQ/Core/Types.h"
)

set(_mjq_core_sources
    "${CMAKE_CURRENT_SOURCE_DIR}/Core/Src/Assert.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Core/Src/BuildInfo.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Core/Src/Error.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Core/Src/Log.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Core/Src/Math/MathCheck.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Core/Src/Memory.cpp"
)

set(_mjq_generated_include_dir "${PROJECT_BINARY_DIR}/GeneratedInclude")
set(_mjq_export_header "${_mjq_generated_include_dir}/MJQ/EngineExport.h")

if(MJQ_BUILD_SHARED)
    add_library(MJQCore OBJECT
        ${_mjq_core_headers}
        ${_mjq_core_sources}
    )
    set_target_properties(MJQCore PROPERTIES
        POSITION_INDEPENDENT_CODE ON
        CXX_EXTENSIONS OFF
        CXX_VISIBILITY_PRESET hidden
        VISIBILITY_INLINES_HIDDEN ON
    )
    target_compile_definitions(MJQCore PRIVATE MJQ_ENGINE_EXPORTS)
    target_compile_features(MJQCore PUBLIC cxx_std_20)
    target_include_directories(MJQCore
        PUBLIC
            "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Core/Include>"
            "$<BUILD_INTERFACE:${_mjq_generated_include_dir}>"
            "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>"
    )
    target_link_libraries(MJQCore
        PRIVATE
            "$<BUILD_INTERFACE:MJQBuildOptions>"
    )

    add_library(MJQEngine SHARED)
    set_target_properties(MJQEngine PROPERTIES
        EXPORT_NAME Engine
        DEFINE_SYMBOL MJQ_ENGINE_EXPORTS
        CXX_EXTENSIONS OFF
        CXX_VISIBILITY_PRESET hidden
        VISIBILITY_INLINES_HIDDEN ON
    )
    target_compile_features(MJQEngine PUBLIC cxx_std_20)
    target_include_directories(MJQEngine
        PUBLIC
            "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Core/Include>"
            "$<BUILD_INTERFACE:${_mjq_generated_include_dir}>"
            "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>"
    )
    target_link_libraries(MJQEngine
        PRIVATE
            "$<BUILD_INTERFACE:MJQCore>"
            "$<BUILD_INTERFACE:MJQBuildOptions>"
    )

    generate_export_header(MJQEngine
        BASE_NAME MJQ_ENGINE
        EXPORT_MACRO_NAME MJQ_ENGINE_API
        EXPORT_FILE_NAME "${_mjq_export_header}"
        STATIC_DEFINE MJQENGINE_STATIC_DEFINE
    )

    add_library(MJQ::Core ALIAS MJQCore)
    add_library(MJQ::Engine ALIAS MJQEngine)
else()
    add_library(MJQCore STATIC
        ${_mjq_core_headers}
        ${_mjq_core_sources}
    )
    set_target_properties(MJQCore PROPERTIES
        EXPORT_NAME Core
        CXX_EXTENSIONS OFF
    )
    target_compile_features(MJQCore PUBLIC cxx_std_20)
    target_compile_definitions(MJQCore PUBLIC MJQENGINE_STATIC_DEFINE)
    target_include_directories(MJQCore
        PUBLIC
            "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Core/Include>"
            "$<BUILD_INTERFACE:${_mjq_generated_include_dir}>"
            "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>"
    )
    target_link_libraries(MJQCore
        PRIVATE
            "$<BUILD_INTERFACE:MJQBuildOptions>"
    )

    generate_export_header(MJQCore
        BASE_NAME MJQ_ENGINE
        EXPORT_MACRO_NAME MJQ_ENGINE_API
        EXPORT_FILE_NAME "${_mjq_export_header}"
        STATIC_DEFINE MJQENGINE_STATIC_DEFINE
    )

    add_library(MJQEngine INTERFACE)
    set_target_properties(MJQEngine PROPERTIES
        EXPORT_NAME Engine
    )
    target_link_libraries(MJQEngine INTERFACE MJQCore)

    add_library(MJQ::Core ALIAS MJQCore)
    add_library(MJQ::Engine ALIAS MJQEngine)
endif()
