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

set(_mjq_platform_headers
    "${CMAKE_CURRENT_SOURCE_DIR}/Platform/Include/MJQ/Platform/FileSystem.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/Platform/Include/MJQ/Platform/InputState.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/Platform/Include/MJQ/Platform/InputTypes.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/Platform/Include/MJQ/Platform/Platform.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/Platform/Include/MJQ/Platform/PlatformError.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/Platform/Include/MJQ/Platform/PlatformSystem.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/Platform/Include/MJQ/Platform/Time.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/Platform/Include/MJQ/Platform/Window.h"
)

set(_mjq_platform_sources
    "${CMAKE_CURRENT_SOURCE_DIR}/Platform/Src/FileSystem.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Platform/Src/InputState.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Platform/Src/PlatformError.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Platform/Src/PlatformInternal.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/Platform/Src/PlatformSystem.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Platform/Src/Time.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Platform/Src/Window.cpp"
)

if(WIN32)
    list(APPEND _mjq_platform_sources
        "${CMAKE_CURRENT_SOURCE_DIR}/Platform/Src/Platform/Win32/FileSystemWin32.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/Platform/Src/Platform/Win32/TimeWin32.cpp"
    )
endif()

set(_mjq_rhi_headers
    "${CMAKE_CURRENT_SOURCE_DIR}/RHI/Include/MJQ/RHI/Barrier.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/RHI/Include/MJQ/RHI/CommandList.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/RHI/Include/MJQ/RHI/Device.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/RHI/Include/MJQ/RHI/Pipeline.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/RHI/Include/MJQ/RHI/RenderPass.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/RHI/Include/MJQ/RHI/Resources.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/RHI/Include/MJQ/RHI/RHI.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/RHI/Include/MJQ/RHI/RhiError.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/RHI/Include/MJQ/RHI/RhiHandles.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/RHI/Include/MJQ/RHI/RhiTypes.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/RHI/Include/MJQ/RHI/SwapChain.h"
)

set(_mjq_rhi_sources
    "${CMAKE_CURRENT_SOURCE_DIR}/RHI/Src/CommandEncoder.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/RHI/Src/CommandList.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/RHI/Src/CommandListInternal.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/RHI/Src/OpenGL/OpenGL43Ops.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/RHI/Src/OpenGL/OpenGL45Ops.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/RHI/Src/OpenGL/OpenGLDevice.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/RHI/Src/OpenGL/OpenGLDevice.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/RHI/Src/OpenGL/OpenGLOps.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/RHI/Src/OpenGL/OpenGLResources.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/RHI/Src/OpenGL/OpenGLSubmit.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/RHI/Src/OpenGL/WglContextWin32.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/RHI/Src/OpenGL/WglContextWin32.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/RHI/Src/RhiError.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/RHI/Src/RhiTypes.cpp"
)

set(_mjq_debug_headers
    "${CMAKE_CURRENT_SOURCE_DIR}/Debug/Include/MJQ/Debug/Debug.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/Debug/Include/MJQ/Debug/DebugContext.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/Debug/Include/MJQ/Debug/DebugDrawTypes.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/Debug/Include/MJQ/Debug/DebugError.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/Debug/Include/MJQ/Debug/DebugStatsTypes.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/Debug/Include/MJQ/Debug/DebugTypes.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/Debug/Include/MJQ/Debug/ScopedTimer.h"
)

set(_mjq_debug_sources
    "${CMAKE_CURRENT_SOURCE_DIR}/Debug/Src/DebugContext.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Debug/Src/DebugDraw.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Debug/Src/DebugError.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Debug/Src/DebugInternal.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/Debug/Src/DebugStats.cpp"
)

set(_mjq_resource_headers
    "${CMAKE_CURRENT_SOURCE_DIR}/Resource/Include/MJQ/Resource/Resource.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/Resource/Include/MJQ/Resource/ResourceData.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/Resource/Include/MJQ/Resource/ResourceError.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/Resource/Include/MJQ/Resource/ResourceHandles.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/Resource/Include/MJQ/Resource/ResourceManager.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/Resource/Include/MJQ/Resource/ResourceTypes.h"
)

set(_mjq_resource_sources
    "${CMAKE_CURRENT_SOURCE_DIR}/Resource/Src/ResourceError.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Resource/Src/ResourceInternal.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/Resource/Src/ResourceManager.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Resource/Src/Decoders/ImageDecoder.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/Resource/Src/Decoders/StbImageDecoder.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Resource/Src/Decoders/ModelDecoder.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/Resource/Src/Decoders/CgltfModelDecoder.cpp"
)

set(_mjq_scene_headers
    "${CMAKE_CURRENT_SOURCE_DIR}/Scene/Include/MJQ/Scene/Scene.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/Scene/Include/MJQ/Scene/SceneComponents.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/Scene/Include/MJQ/Scene/SceneError.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/Scene/Include/MJQ/Scene/SceneTypes.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/Scene/Include/MJQ/Scene/SceneViews.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/Scene/Include/MJQ/Scene/SceneWorld.h"
)

set(_mjq_scene_sources
    "${CMAKE_CURRENT_SOURCE_DIR}/Scene/Src/SceneComponents.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Scene/Src/SceneDebugDraw.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Scene/Src/SceneError.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Scene/Src/SceneHierarchy.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Scene/Src/SceneInternal.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/Scene/Src/SceneMath.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Scene/Src/SceneWorld.cpp"
)

set(_mjq_renderer_headers
    "${CMAKE_CURRENT_SOURCE_DIR}/Renderer/Include/MJQ/Renderer/Material.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/Renderer/Include/MJQ/Renderer/Renderer.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/Renderer/Include/MJQ/Renderer/RendererError.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/Renderer/Include/MJQ/Renderer/RendererHandles.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/Renderer/Include/MJQ/Renderer/RendererTypes.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/Renderer/Include/MJQ/Renderer/RenderSceneView.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/Renderer/Include/MJQ/Renderer/RenderSystem.h"
)

set(_mjq_renderer_sources
    "${CMAKE_CURRENT_SOURCE_DIR}/Renderer/Src/ForwardPipeline.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Renderer/Src/GpuResourceCache.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Renderer/Src/RendererError.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Renderer/Src/RendererInternal.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/Renderer/Src/RenderGraph.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Renderer/Src/RenderGraph.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/Renderer/Src/RenderGraphTransientPool.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Renderer/Src/RenderGraphTransientPool.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/Renderer/Src/RenderSystem.cpp"
)

set(_mjq_runtime_headers
    "${CMAKE_CURRENT_SOURCE_DIR}/Runtime/Include/MJQ/Engine.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/Runtime/Include/MJQ/Runtime/Application.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/Runtime/Include/MJQ/Runtime/EngineContext.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/Runtime/Include/MJQ/Runtime/Runtime.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/Runtime/Include/MJQ/Runtime/RuntimeError.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/Runtime/Include/MJQ/Runtime/RuntimeTypes.h"
)

set(_mjq_runtime_sources
    "${CMAKE_CURRENT_SOURCE_DIR}/Runtime/Src/EngineContext.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Runtime/Src/Runtime.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Runtime/Src/RuntimeError.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Runtime/Src/RuntimeInternal.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/Runtime/Src/SceneFrameExtractor.cpp"
)

find_package(Threads REQUIRED)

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

    add_library(MJQPlatform OBJECT
        ${_mjq_platform_headers}
        ${_mjq_platform_sources}
    )
    set_target_properties(MJQPlatform PROPERTIES
        POSITION_INDEPENDENT_CODE ON
        CXX_EXTENSIONS OFF
        CXX_VISIBILITY_PRESET hidden
        VISIBILITY_INLINES_HIDDEN ON
    )
    target_compile_definitions(MJQPlatform PRIVATE MJQ_ENGINE_EXPORTS)
    target_compile_features(MJQPlatform PUBLIC cxx_std_20)
    target_include_directories(MJQPlatform
        PUBLIC
            "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Platform/Include>"
            "$<BUILD_INTERFACE:${_mjq_generated_include_dir}>"
            "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>"
    )
    target_include_directories(MJQPlatform SYSTEM PRIVATE
        "$<TARGET_PROPERTY:glfw,INTERFACE_INCLUDE_DIRECTORIES>"
    )
    target_link_libraries(MJQPlatform
        PUBLIC
            MJQCore
        PRIVATE
            "$<BUILD_INTERFACE:MJQBuildOptions>"
            $<$<BOOL:${WIN32}>:$<BUILD_INTERFACE:MJQPlatformOptions>>
    )

    add_library(MJQRHI OBJECT
        ${_mjq_rhi_headers}
        ${_mjq_rhi_sources}
    )
    set_target_properties(MJQRHI PROPERTIES
        POSITION_INDEPENDENT_CODE ON
        CXX_EXTENSIONS OFF
        CXX_VISIBILITY_PRESET hidden
        VISIBILITY_INLINES_HIDDEN ON
    )
    target_compile_definitions(MJQRHI PRIVATE MJQ_ENGINE_EXPORTS)
    target_compile_features(MJQRHI PUBLIC cxx_std_20)
    target_include_directories(MJQRHI
        PUBLIC
            "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/RHI/Include>"
            "$<BUILD_INTERFACE:${_mjq_generated_include_dir}>"
            "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>"
    )
    target_include_directories(MJQRHI PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/RHI/Src"
        "${CMAKE_CURRENT_SOURCE_DIR}/RHI/Src/OpenGL"
    )
    target_include_directories(MJQRHI SYSTEM PRIVATE
        "$<TARGET_PROPERTY:glad,INTERFACE_INCLUDE_DIRECTORIES>"
    )
    target_link_libraries(MJQRHI
        PUBLIC
            MJQCore
        PRIVATE
            "$<BUILD_INTERFACE:MJQBuildOptions>"
            $<$<BOOL:${WIN32}>:$<BUILD_INTERFACE:MJQPlatformOptions>>
    )

    add_library(MJQDebug OBJECT
        ${_mjq_debug_headers}
        ${_mjq_debug_sources}
    )
    set_target_properties(MJQDebug PROPERTIES
        POSITION_INDEPENDENT_CODE ON
        CXX_EXTENSIONS OFF
        CXX_VISIBILITY_PRESET hidden
        VISIBILITY_INLINES_HIDDEN ON
    )
    target_compile_definitions(MJQDebug PRIVATE MJQ_ENGINE_EXPORTS)
    target_compile_features(MJQDebug PUBLIC cxx_std_20)
    target_include_directories(MJQDebug
        PUBLIC
            "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Debug/Include>"
            "$<BUILD_INTERFACE:${_mjq_generated_include_dir}>"
            "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>"
    )
    target_include_directories(MJQDebug PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/Debug/Src"
    )
    target_link_libraries(MJQDebug
        PUBLIC
            MJQCore
        PRIVATE
            "$<BUILD_INTERFACE:MJQBuildOptions>"
    )

    add_library(MJQResource OBJECT
        ${_mjq_resource_headers}
        ${_mjq_resource_sources}
    )
    set_target_properties(MJQResource PROPERTIES
        POSITION_INDEPENDENT_CODE ON
        CXX_EXTENSIONS OFF
        CXX_VISIBILITY_PRESET hidden
        VISIBILITY_INLINES_HIDDEN ON
    )
    target_compile_definitions(MJQResource PRIVATE MJQ_ENGINE_EXPORTS)
    target_compile_features(MJQResource PUBLIC cxx_std_20)
    target_include_directories(MJQResource
        PUBLIC
            "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Resource/Include>"
            "$<BUILD_INTERFACE:${_mjq_generated_include_dir}>"
            "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>"
    )
    target_include_directories(MJQResource PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/Resource/Src"
        "${CMAKE_CURRENT_SOURCE_DIR}/Resource/Src/Decoders"
    )
    target_include_directories(MJQResource SYSTEM PRIVATE
        "$<TARGET_PROPERTY:stb_image,INTERFACE_INCLUDE_DIRECTORIES>"
        "$<TARGET_PROPERTY:cgltf,INTERFACE_INCLUDE_DIRECTORIES>"
    )
    target_link_libraries(MJQResource
        PUBLIC
            MJQCore
        PRIVATE
            MJQPlatform
            "$<BUILD_INTERFACE:MJQBuildOptions>"
    )

    add_library(MJQScene OBJECT
        ${_mjq_scene_headers}
        ${_mjq_scene_sources}
    )
    set_target_properties(MJQScene PROPERTIES
        POSITION_INDEPENDENT_CODE ON
        CXX_EXTENSIONS OFF
        CXX_VISIBILITY_PRESET hidden
        VISIBILITY_INLINES_HIDDEN ON
    )
    target_compile_definitions(MJQScene PRIVATE MJQ_ENGINE_EXPORTS)
    target_compile_features(MJQScene PUBLIC cxx_std_20)
    target_include_directories(MJQScene
        PUBLIC
            "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Scene/Include>"
            "$<BUILD_INTERFACE:${_mjq_generated_include_dir}>"
            "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>"
    )
    target_include_directories(MJQScene PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/Scene/Src"
    )
    target_link_libraries(MJQScene
        PUBLIC
            MJQCore
            MJQResource
            MJQDebug
        PRIVATE
            "$<BUILD_INTERFACE:MJQBuildOptions>"
    )

    add_library(MJQRenderer OBJECT
        ${_mjq_renderer_headers}
        ${_mjq_renderer_sources}
    )
    set_target_properties(MJQRenderer PROPERTIES
        POSITION_INDEPENDENT_CODE ON
        CXX_EXTENSIONS OFF
        CXX_VISIBILITY_PRESET hidden
        VISIBILITY_INLINES_HIDDEN ON
    )
    target_compile_definitions(MJQRenderer PRIVATE MJQ_ENGINE_EXPORTS)
    target_compile_features(MJQRenderer PUBLIC cxx_std_20)
    target_include_directories(MJQRenderer
        PUBLIC
            "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Renderer/Include>"
            "$<BUILD_INTERFACE:${_mjq_generated_include_dir}>"
            "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>"
    )
    target_include_directories(MJQRenderer PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/Renderer/Src"
    )
    target_link_libraries(MJQRenderer
        PUBLIC
            MJQCore
            MJQRHI
            MJQResource
            MJQDebug
        PRIVATE
            "$<BUILD_INTERFACE:MJQBuildOptions>"
    )

    add_library(MJQRuntime OBJECT
        ${_mjq_runtime_headers}
        ${_mjq_runtime_sources}
    )
    set_target_properties(MJQRuntime PROPERTIES
        POSITION_INDEPENDENT_CODE ON
        CXX_EXTENSIONS OFF
        CXX_VISIBILITY_PRESET hidden
        VISIBILITY_INLINES_HIDDEN ON
    )
    target_compile_definitions(MJQRuntime PRIVATE MJQ_ENGINE_EXPORTS)
    target_compile_features(MJQRuntime PUBLIC cxx_std_20)
    target_include_directories(MJQRuntime
        PUBLIC
            "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Runtime/Include>"
            "$<BUILD_INTERFACE:${_mjq_generated_include_dir}>"
            "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>"
    )
    target_include_directories(MJQRuntime PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/Runtime/Src"
    )
    target_link_libraries(MJQRuntime
        PUBLIC
            MJQCore
            MJQPlatform
            MJQRHI
            MJQDebug
            MJQResource
            MJQScene
            MJQRenderer
        PRIVATE
            "$<BUILD_INTERFACE:MJQBuildOptions>"
    )

    add_library(MJQEngine SHARED
        $<TARGET_OBJECTS:glfw>
        $<TARGET_OBJECTS:glad>
        $<TARGET_OBJECTS:MJQRHI>
        $<TARGET_OBJECTS:MJQDebug>
        $<TARGET_OBJECTS:MJQResource>
        $<TARGET_OBJECTS:MJQScene>
        $<TARGET_OBJECTS:MJQRenderer>
        $<TARGET_OBJECTS:MJQRuntime>
    )
    set_target_properties(MJQEngine PROPERTIES
        EXPORT_NAME Engine
        DEFINE_SYMBOL MJQ_ENGINE_EXPORTS
        CXX_EXTENSIONS OFF
        CXX_VISIBILITY_PRESET hidden
        VISIBILITY_INLINES_HIDDEN ON
    )
    target_compile_features(MJQEngine PUBLIC cxx_std_20)
    target_compile_options(MJQEngine PUBLIC $<$<AND:$<COMPILE_LANGUAGE:CXX>,$<CXX_COMPILER_ID:MSVC>>:/Zc:preprocessor>)
    target_include_directories(MJQEngine
        PUBLIC
            "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Core/Include>"
            "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Platform/Include>"
            "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/RHI/Include>"
            "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Debug/Include>"
            "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Resource/Include>"
            "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Scene/Include>"
            "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Renderer/Include>"
            "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Runtime/Include>"
            "$<BUILD_INTERFACE:${_mjq_generated_include_dir}>"
            "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>"
    )
    target_link_libraries(MJQEngine
        PRIVATE
            "$<BUILD_INTERFACE:MJQCore>"
            "$<BUILD_INTERFACE:MJQPlatform>"
            "$<BUILD_INTERFACE:MJQRHI>"
            "$<BUILD_INTERFACE:MJQDebug>"
            "$<BUILD_INTERFACE:MJQResource>"
            "$<BUILD_INTERFACE:MJQScene>"
            "$<BUILD_INTERFACE:MJQRenderer>"
            "$<BUILD_INTERFACE:MJQRuntime>"
            "$<BUILD_INTERFACE:MJQBuildOptions>"
            Threads::Threads
            $<$<BOOL:${WIN32}>:user32;gdi32;shell32;opengl32>
    )

    generate_export_header(MJQEngine
        BASE_NAME MJQ_ENGINE
        EXPORT_MACRO_NAME MJQ_ENGINE_API
        EXPORT_FILE_NAME "${_mjq_export_header}"
        STATIC_DEFINE MJQENGINE_STATIC_DEFINE
    )

    add_library(MJQ::Core ALIAS MJQCore)
    add_library(MJQ::Platform ALIAS MJQPlatform)
    add_library(MJQ::RHI ALIAS MJQRHI)
    add_library(MJQ::Debug ALIAS MJQDebug)
    add_library(MJQ::Resource ALIAS MJQResource)
    add_library(MJQ::Scene ALIAS MJQScene)
    add_library(MJQ::Renderer ALIAS MJQRenderer)
    add_library(MJQ::Runtime ALIAS MJQRuntime)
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
    target_compile_options(MJQCore PUBLIC $<$<AND:$<COMPILE_LANGUAGE:CXX>,$<CXX_COMPILER_ID:MSVC>>:/Zc:preprocessor>)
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

    add_library(MJQPlatform STATIC
        ${_mjq_platform_headers}
        ${_mjq_platform_sources}
        $<TARGET_OBJECTS:glfw>
    )
    set_target_properties(MJQPlatform PROPERTIES
        EXPORT_NAME Platform
        CXX_EXTENSIONS OFF
    )
    target_compile_features(MJQPlatform PUBLIC cxx_std_20)
    target_include_directories(MJQPlatform
        PUBLIC
            "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Platform/Include>"
            "$<BUILD_INTERFACE:${_mjq_generated_include_dir}>"
            "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>"
    )
    target_include_directories(MJQPlatform SYSTEM PRIVATE
        "$<TARGET_PROPERTY:glfw,INTERFACE_INCLUDE_DIRECTORIES>"
    )
    target_link_libraries(MJQPlatform
        PUBLIC
            MJQCore
        PRIVATE
            "$<BUILD_INTERFACE:MJQBuildOptions>"
            $<$<BOOL:${WIN32}>:$<BUILD_INTERFACE:MJQPlatformOptions>>
            Threads::Threads
            $<$<BOOL:${WIN32}>:user32;gdi32;shell32>
    )

    add_library(MJQRHI STATIC
        ${_mjq_rhi_headers}
        ${_mjq_rhi_sources}
        $<TARGET_OBJECTS:glad>
    )
    set_target_properties(MJQRHI PROPERTIES
        EXPORT_NAME RHI
        CXX_EXTENSIONS OFF
    )
    target_compile_features(MJQRHI PUBLIC cxx_std_20)
    target_include_directories(MJQRHI
        PUBLIC
            "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/RHI/Include>"
            "$<BUILD_INTERFACE:${_mjq_generated_include_dir}>"
            "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>"
    )
    target_include_directories(MJQRHI PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/RHI/Src"
        "${CMAKE_CURRENT_SOURCE_DIR}/RHI/Src/OpenGL"
    )
    target_include_directories(MJQRHI SYSTEM PRIVATE
        "$<TARGET_PROPERTY:glad,INTERFACE_INCLUDE_DIRECTORIES>"
    )
    target_link_libraries(MJQRHI
        PUBLIC
            MJQCore
        PRIVATE
            "$<BUILD_INTERFACE:MJQBuildOptions>"
            $<$<BOOL:${WIN32}>:$<BUILD_INTERFACE:MJQPlatformOptions>>
            $<$<BOOL:${WIN32}>:opengl32;gdi32;user32>
    )

    add_library(MJQDebug STATIC
        ${_mjq_debug_headers}
        ${_mjq_debug_sources}
    )
    set_target_properties(MJQDebug PROPERTIES
        EXPORT_NAME Debug
        CXX_EXTENSIONS OFF
    )
    target_compile_features(MJQDebug PUBLIC cxx_std_20)
    target_include_directories(MJQDebug
        PUBLIC
            "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Debug/Include>"
            "$<BUILD_INTERFACE:${_mjq_generated_include_dir}>"
            "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>"
    )
    target_include_directories(MJQDebug PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/Debug/Src"
    )
    target_link_libraries(MJQDebug
        PUBLIC
            MJQCore
        PRIVATE
            "$<BUILD_INTERFACE:MJQBuildOptions>"
    )

    add_library(MJQResource STATIC
        ${_mjq_resource_headers}
        ${_mjq_resource_sources}
    )
    set_target_properties(MJQResource PROPERTIES
        EXPORT_NAME Resource
        CXX_EXTENSIONS OFF
    )
    target_compile_features(MJQResource PUBLIC cxx_std_20)
    target_include_directories(MJQResource
        PUBLIC
            "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Resource/Include>"
            "$<BUILD_INTERFACE:${_mjq_generated_include_dir}>"
            "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>"
    )
    target_include_directories(MJQResource PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/Resource/Src"
        "${CMAKE_CURRENT_SOURCE_DIR}/Resource/Src/Decoders"
    )
    target_include_directories(MJQResource SYSTEM PRIVATE
        "$<TARGET_PROPERTY:stb_image,INTERFACE_INCLUDE_DIRECTORIES>"
        "$<TARGET_PROPERTY:cgltf,INTERFACE_INCLUDE_DIRECTORIES>"
    )
    target_link_libraries(MJQResource
        PUBLIC
            MJQCore
        PRIVATE
            MJQPlatform
            "$<BUILD_INTERFACE:MJQBuildOptions>"
    )

    add_library(MJQScene STATIC
        ${_mjq_scene_headers}
        ${_mjq_scene_sources}
    )
    set_target_properties(MJQScene PROPERTIES
        EXPORT_NAME Scene
        CXX_EXTENSIONS OFF
    )
    target_compile_features(MJQScene PUBLIC cxx_std_20)
    target_include_directories(MJQScene
        PUBLIC
            "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Scene/Include>"
            "$<BUILD_INTERFACE:${_mjq_generated_include_dir}>"
            "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>"
    )
    target_include_directories(MJQScene PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/Scene/Src"
    )
    target_link_libraries(MJQScene
        PUBLIC
            MJQCore
            MJQResource
            MJQDebug
        PRIVATE
            "$<BUILD_INTERFACE:MJQBuildOptions>"
    )

    add_library(MJQRenderer STATIC
        ${_mjq_renderer_headers}
        ${_mjq_renderer_sources}
    )
    set_target_properties(MJQRenderer PROPERTIES
        EXPORT_NAME Renderer
        CXX_EXTENSIONS OFF
    )
    target_compile_features(MJQRenderer PUBLIC cxx_std_20)
    target_include_directories(MJQRenderer
        PUBLIC
            "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Renderer/Include>"
            "$<BUILD_INTERFACE:${_mjq_generated_include_dir}>"
            "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>"
    )
    target_include_directories(MJQRenderer PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/Renderer/Src"
    )
    target_link_libraries(MJQRenderer
        PUBLIC
            MJQCore
            MJQRHI
            MJQResource
            MJQDebug
        PRIVATE
            "$<BUILD_INTERFACE:MJQBuildOptions>"
    )

    add_library(MJQRuntime STATIC
        ${_mjq_runtime_headers}
        ${_mjq_runtime_sources}
    )
    set_target_properties(MJQRuntime PROPERTIES
        EXPORT_NAME Runtime
        CXX_EXTENSIONS OFF
    )
    target_compile_features(MJQRuntime PUBLIC cxx_std_20)
    target_include_directories(MJQRuntime
        PUBLIC
            "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Runtime/Include>"
            "$<BUILD_INTERFACE:${_mjq_generated_include_dir}>"
            "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>"
    )
    target_include_directories(MJQRuntime PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/Runtime/Src"
    )
    target_link_libraries(MJQRuntime
        PUBLIC
            MJQCore
            MJQPlatform
            MJQRHI
            MJQDebug
            MJQResource
            MJQScene
            MJQRenderer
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
    target_link_libraries(MJQEngine INTERFACE MJQCore MJQPlatform MJQRHI MJQDebug MJQResource MJQScene MJQRenderer MJQRuntime)

    add_library(MJQ::Core ALIAS MJQCore)
    add_library(MJQ::Platform ALIAS MJQPlatform)
    add_library(MJQ::RHI ALIAS MJQRHI)
    add_library(MJQ::Debug ALIAS MJQDebug)
    add_library(MJQ::Resource ALIAS MJQResource)
    add_library(MJQ::Scene ALIAS MJQScene)
    add_library(MJQ::Renderer ALIAS MJQRenderer)
    add_library(MJQ::Runtime ALIAS MJQRuntime)
    add_library(MJQ::Engine ALIAS MJQEngine)
endif()
