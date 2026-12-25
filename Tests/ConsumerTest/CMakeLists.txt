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

set(_mjq_consumer_prefix "")
if(CMAKE_PREFIX_PATH)
    list(GET CMAKE_PREFIX_PATH 0 _mjq_consumer_prefix)
endif()
file(TO_CMAKE_PATH "${_mjq_consumer_prefix}/share/MJQEngine" _mjq_consumer_asset_root)
target_compile_definitions(MJQConsumerTest
    PRIVATE
        "MJQ_CONSUMER_ASSET_ROOT=\"${_mjq_consumer_asset_root}\""
)

