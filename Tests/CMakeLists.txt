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

