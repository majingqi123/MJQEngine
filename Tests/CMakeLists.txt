list(APPEND CMAKE_MODULE_PATH "${PROJECT_SOURCE_DIR}/ThirdParty/Catch2/extras")
include(Catch)

add_executable(MJQSmokeTests
    SmokeTests.cpp
)

set_target_properties(MJQSmokeTests PROPERTIES
    CXX_EXTENSIONS OFF
)

if(MJQ_BUILD_SHARED)
    target_compile_definitions(MJQSmokeTests PRIVATE MJQ_TEST_EXPECT_SHARED=1)
else()
    target_compile_definitions(MJQSmokeTests PRIVATE MJQ_TEST_EXPECT_SHARED=0)
endif()

target_link_libraries(MJQSmokeTests
    PRIVATE
        MJQ::Engine
        Catch2::Catch2WithMain
        "$<BUILD_INTERFACE:MJQBuildOptions>"
)

catch_discover_tests(MJQSmokeTests)

add_executable(MJQCoreTests
    Core/AssertFormatLogTests.cpp
    Core/MathTests.cpp
    Core/MemoryTests.cpp
    Core/TypesErrorHandleTests.cpp
)

set_target_properties(MJQCoreTests PROPERTIES
    CXX_EXTENSIONS OFF
)

target_link_libraries(MJQCoreTests
    PRIVATE
        MJQ::Engine
        Catch2::Catch2WithMain
        "$<BUILD_INTERFACE:MJQBuildOptions>"
)

catch_discover_tests(MJQCoreTests)

add_executable(MJQPlatformTests
    Platform/FileSystemTests.cpp
    Platform/InputTests.cpp
    Platform/TimeTests.cpp
    Platform/WindowTests.cpp
)

set_target_properties(MJQPlatformTests PROPERTIES
    CXX_EXTENSIONS OFF
)

target_link_libraries(MJQPlatformTests
    PRIVATE
        MJQ::Engine
        Catch2::Catch2WithMain
        "$<BUILD_INTERFACE:MJQBuildOptions>"
        $<$<BOOL:${WIN32}>:$<BUILD_INTERFACE:MJQPlatformOptions>>
)

catch_discover_tests(MJQPlatformTests)

add_executable(MJQRHITests
    RHI/RhiCPUUnitTests.cpp
    RHI/RhiOpenGLTests.cpp
)

set_target_properties(MJQRHITests PROPERTIES
    CXX_EXTENSIONS OFF
)

target_link_libraries(MJQRHITests
    PRIVATE
        MJQ::Engine
        Catch2::Catch2WithMain
        "$<BUILD_INTERFACE:MJQBuildOptions>"
        $<$<BOOL:${WIN32}>:$<BUILD_INTERFACE:MJQPlatformOptions>>
)

catch_discover_tests(MJQRHITests)

add_executable(MJQDebugTests
    Debug/DebugLifecycleAndOutputTests.cpp
    Debug/DebugStatsTests.cpp
    Debug/DebugDrawTests.cpp
)

set_target_properties(MJQDebugTests PROPERTIES
    CXX_EXTENSIONS OFF
)

target_link_libraries(MJQDebugTests
    PRIVATE
        MJQ::Engine
        Catch2::Catch2WithMain
        "$<BUILD_INTERFACE:MJQBuildOptions>"
)

catch_discover_tests(MJQDebugTests)

add_executable(MJQResourceTests
    Resource/ResourceLifecycleTests.cpp
    Resource/ResourcePathAndBlobTests.cpp
    Resource/ResourceImageTests.cpp
    Resource/ResourceModelTests.cpp
)

set_target_properties(MJQResourceTests PROPERTIES
    CXX_EXTENSIONS OFF
)

target_include_directories(MJQResourceTests
    PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/Resource"
)

file(TO_CMAKE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/Resource/Fixtures" _mjq_resource_fixture_dir)
target_compile_definitions(MJQResourceTests
    PRIVATE
        "MJQ_RESOURCE_TEST_FIXTURE_DIR=\"${_mjq_resource_fixture_dir}\""
)

target_link_libraries(MJQResourceTests
    PRIVATE
        MJQ::Engine
        Catch2::Catch2WithMain
        "$<BUILD_INTERFACE:MJQBuildOptions>"
)

catch_discover_tests(MJQResourceTests)

add_executable(MJQSceneTests
    Scene/SceneLifecycleAndConfigTests.cpp
    Scene/SceneEntityTests.cpp
    Scene/SceneHierarchyTests.cpp
    Scene/SceneComponentTests.cpp
    Scene/SceneMathAndInstantiateTests.cpp
    Scene/SceneDebugDrawTests.cpp
)

set_target_properties(MJQSceneTests PROPERTIES
    CXX_EXTENSIONS OFF
)

target_include_directories(MJQSceneTests
    PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/Scene"
        "${PROJECT_SOURCE_DIR}/Source/Scene/Src"
)

if(MJQ_BUILD_SHARED)
    target_sources(MJQSceneTests
        PRIVATE
            "${PROJECT_SOURCE_DIR}/Source/Scene/Src/SceneMath.cpp"
    )
endif()

target_link_libraries(MJQSceneTests
    PRIVATE
        MJQ::Engine
        Catch2::Catch2WithMain
        "$<BUILD_INTERFACE:MJQBuildOptions>"
)

catch_discover_tests(MJQSceneTests)

add_executable(MJQRendererTests
    Renderer/RenderGraphCpuTests.cpp
    Renderer/RendererCpuTests.cpp
    Renderer/RendererGpuTests.cpp
)

set_target_properties(MJQRendererTests PROPERTIES
    CXX_EXTENSIONS OFF
)

target_include_directories(MJQRendererTests
    PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/Renderer"
        "${PROJECT_SOURCE_DIR}/Source/Renderer/Src"
)

if(MJQ_BUILD_SHARED)
    target_sources(MJQRendererTests
        PRIVATE
            "${PROJECT_SOURCE_DIR}/Source/Renderer/Src/RenderGraph.cpp"
            "${PROJECT_SOURCE_DIR}/Source/Renderer/Src/RenderGraphTransientPool.cpp"
    )
endif()

file(TO_CMAKE_PATH "${PROJECT_SOURCE_DIR}" _mjq_renderer_repo_root)
target_compile_definitions(MJQRendererTests
    PRIVATE
        "MJQ_RENDERER_TEST_REPO_ROOT=\"${_mjq_renderer_repo_root}\""
)

target_link_libraries(MJQRendererTests
    PRIVATE
        MJQ::Engine
        Catch2::Catch2WithMain
        "$<BUILD_INTERFACE:MJQBuildOptions>"
        $<$<BOOL:${WIN32}>:$<BUILD_INTERFACE:MJQPlatformOptions>>
)

catch_discover_tests(MJQRendererTests)

add_executable(MJQRuntimeTests
    Runtime/RuntimeCpuTests.cpp
    Runtime/RuntimeLifecycleTests.cpp
)

set_target_properties(MJQRuntimeTests PROPERTIES
    CXX_EXTENSIONS OFF
)

target_include_directories(MJQRuntimeTests
    PRIVATE
        "${PROJECT_SOURCE_DIR}/Source/Runtime/Src"
)

if(MJQ_BUILD_SHARED)
    target_sources(MJQRuntimeTests
        PRIVATE
            "${PROJECT_SOURCE_DIR}/Source/Runtime/Src/SceneFrameExtractor.cpp"
    )
    target_compile_definitions(MJQRuntimeTests
        PRIVATE
            MJQ_RUNTIME_TEST_SHARED=1
    )
endif()

file(TO_CMAKE_PATH "${PROJECT_SOURCE_DIR}" _mjq_runtime_repo_root)
target_compile_definitions(MJQRuntimeTests
    PRIVATE
        "MJQ_RUNTIME_REPO_ROOT=\"${_mjq_runtime_repo_root}\""
)

target_link_libraries(MJQRuntimeTests
    PRIVATE
        MJQ::Engine
        Catch2::Catch2WithMain
        "$<BUILD_INTERFACE:MJQBuildOptions>"
        $<$<BOOL:${WIN32}>:$<BUILD_INTERFACE:MJQPlatformOptions>>
)

catch_discover_tests(MJQRuntimeTests)
