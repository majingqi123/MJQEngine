cmake_minimum_required(VERSION 3.27)

project(SkyboxTemplate LANGUAGES CXX)

# When opened directly inside an unpacked SDK (<sdk>/templates/SkyboxTemplate),
# fall back to the enclosing SDK root if neither MJQEngine_DIR nor CMAKE_PREFIX_PATH is set.
get_filename_component(_mjq_bundled_sdk_root "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
if(NOT MJQEngine_DIR AND NOT CMAKE_PREFIX_PATH
   AND EXISTS "${_mjq_bundled_sdk_root}/lib/cmake/MJQEngine/MJQEngineConfig.cmake")
    list(APPEND CMAKE_PREFIX_PATH "${_mjq_bundled_sdk_root}")
endif()

find_package(MJQEngine REQUIRED)

add_executable(SkyboxTemplate
    Main.cpp
    UserApp.h
    UserApp.cpp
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
