cmake_minimum_required(VERSION 3.27)

project(MJQConsumerTest LANGUAGES CXX)

if(NOT TARGET MJQ::Engine)
    find_package(MJQEngine REQUIRED)
endif()

add_executable(MJQConsumerTest
    Main.cpp
)

set_target_properties(MJQConsumerTest PROPERTIES
    CXX_EXTENSIONS OFF
)

target_link_libraries(MJQConsumerTest
    PRIVATE
        MJQ::Engine
)

target_compile_definitions(MJQConsumerTest
    PRIVATE
        "MJQ_CONSUMER_ASSET_ROOT=\"${MJQEngine_DATA_DIR}\""
)

get_target_property(_mjq_engine_type MJQ::Engine TYPE)
if(WIN32 AND _mjq_engine_type STREQUAL "SHARED_LIBRARY")
    add_custom_command(
        TARGET MJQConsumerTest POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy -t $<TARGET_FILE_DIR:MJQConsumerTest> $<TARGET_RUNTIME_DLLS:MJQConsumerTest>
        COMMAND_EXPAND_LISTS
    )
endif()

