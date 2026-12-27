cmake_minimum_required(VERSION 3.27)

project(SkyboxTemplate LANGUAGES CXX)

find_package(MJQEngine REQUIRED)

add_executable(SkyboxTemplate
    Main.cpp
)

set_target_properties(SkyboxTemplate PROPERTIES
    CXX_EXTENSIONS OFF
)

target_link_libraries(SkyboxTemplate
    PRIVATE
        MJQ::Engine
)

add_custom_command(
    TARGET SkyboxTemplate POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${MJQEngine_SHADERS_DIR}"
        "$<TARGET_FILE_DIR:SkyboxTemplate>/Shaders"
)

get_target_property(_mjq_engine_type MJQ::Engine TYPE)
if(WIN32 AND _mjq_engine_type STREQUAL "SHARED_LIBRARY")
    add_custom_command(
        TARGET SkyboxTemplate POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy -t $<TARGET_FILE_DIR:SkyboxTemplate> $<TARGET_RUNTIME_DLLS:SkyboxTemplate>
        COMMAND_EXPAND_LISTS
    )
endif()
