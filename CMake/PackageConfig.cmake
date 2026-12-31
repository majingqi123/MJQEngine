# CMake/PackageConfig.cmake
# Configures install rules and CMakePackageConfigHelpers export for MJQEngine SDK.

include_guard(GLOBAL)

function(mjq_configure_package_install)
    include(GNUInstallDirs)
    include(CMakePackageConfigHelpers)

    set(_mjq_install_cmakedir "${CMAKE_INSTALL_LIBDIR}/cmake/MJQEngine")
    set(_mjq_install_datadir "${CMAKE_INSTALL_DATADIR}/MJQEngine")
    set(_mjq_install_shadersdir "${CMAKE_INSTALL_DATADIR}/MJQEngine/Shaders")
    if(MJQ_BUILD_SHARED)
        set(MJQ_CONFIG_IS_SHARED "ON")
    else()
        set(MJQ_CONFIG_IS_SHARED "OFF")
    endif()

    set(_mjq_export_targets MJQEngine)
    if(NOT MJQ_BUILD_SHARED)
        list(APPEND _mjq_export_targets MJQCore MJQPlatform MJQRHI MJQDebug MJQResource MJQScene MJQRenderer MJQRuntime)
    endif()

    install(
        TARGETS ${_mjq_export_targets}
        EXPORT MJQEngineTargets
        RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
        LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
        ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    )

    install(
        DIRECTORY "${PROJECT_SOURCE_DIR}/Source/Core/Include/"
        DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
        FILES_MATCHING PATTERN "*.hpp" PATTERN "*.h"
    )

    install(
        DIRECTORY "${PROJECT_SOURCE_DIR}/Source/Platform/Include/"
        DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
        FILES_MATCHING PATTERN "*.hpp" PATTERN "*.h"
    )

    install(
        DIRECTORY "${PROJECT_SOURCE_DIR}/Source/RHI/Include/"
        DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
        FILES_MATCHING PATTERN "*.hpp" PATTERN "*.h"
    )

    install(
        DIRECTORY "${PROJECT_SOURCE_DIR}/Source/Debug/Include/"
        DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
        FILES_MATCHING PATTERN "*.hpp" PATTERN "*.h"
    )

    install(
        DIRECTORY "${PROJECT_SOURCE_DIR}/Source/Resource/Include/"
        DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
        FILES_MATCHING PATTERN "*.hpp" PATTERN "*.h"
    )

    install(
        DIRECTORY "${PROJECT_SOURCE_DIR}/Source/Scene/Include/"
        DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
        FILES_MATCHING PATTERN "*.hpp" PATTERN "*.h"
    )

    install(
        DIRECTORY "${PROJECT_SOURCE_DIR}/Source/Renderer/Include/"
        DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
        FILES_MATCHING PATTERN "*.hpp" PATTERN "*.h"
    )

    install(
        DIRECTORY "${PROJECT_SOURCE_DIR}/Source/Runtime/Include/"
        DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
        FILES_MATCHING PATTERN "*.hpp" PATTERN "*.h"
    )

    install(
        FILES "${PROJECT_BINARY_DIR}/GeneratedInclude/MJQ/EngineExport.h"
        DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/MJQ"
    )

    if(EXISTS "${PROJECT_SOURCE_DIR}/Assets")
        install(
            DIRECTORY "${PROJECT_SOURCE_DIR}/Assets/"
            DESTINATION "${CMAKE_INSTALL_DATADIR}/MJQEngine/Assets"
            PATTERN ".gitkeep" EXCLUDE
        )
    endif()

    if(EXISTS "${PROJECT_SOURCE_DIR}/Shaders")
        install(
            DIRECTORY "${PROJECT_SOURCE_DIR}/Shaders/"
            DESTINATION "${CMAKE_INSTALL_DATADIR}/MJQEngine/Shaders"
            PATTERN ".gitkeep" EXCLUDE
        )
    endif()

    install(
        EXPORT MJQEngineTargets
        FILE MJQEngineTargets.cmake
        NAMESPACE MJQ::
        DESTINATION "${_mjq_install_cmakedir}"
    )

    write_basic_package_version_file(
        "${CMAKE_CURRENT_BINARY_DIR}/MJQEngineConfigVersion.cmake"
        VERSION "${PROJECT_VERSION}"
        COMPATIBILITY SameMajorVersion
    )

    configure_package_config_file(
        "${PROJECT_SOURCE_DIR}/CMake/MJQEngineConfig.cmake.in"
        "${CMAKE_CURRENT_BINARY_DIR}/MJQEngineConfig.cmake"
        INSTALL_DESTINATION "${_mjq_install_cmakedir}"
        PATH_VARS _mjq_install_datadir _mjq_install_shadersdir
    )

    install(
        FILES
            "${CMAKE_CURRENT_BINARY_DIR}/MJQEngineConfig.cmake"
            "${CMAKE_CURRENT_BINARY_DIR}/MJQEngineConfigVersion.cmake"
        DESTINATION "${_mjq_install_cmakedir}"
    )
endfunction()
