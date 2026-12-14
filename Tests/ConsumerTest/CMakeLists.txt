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

