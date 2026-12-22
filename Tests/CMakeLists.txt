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
