add_executable(MJQMinimalApp
    MinimalApp/Main.cpp
)

set_target_properties(MJQMinimalApp PROPERTIES
    CXX_EXTENSIONS OFF
)

target_link_libraries(MJQMinimalApp
    PRIVATE
        MJQ::Engine
        "$<BUILD_INTERFACE:MJQBuildOptions>"
)

add_executable(MJQSkyboxApp
    SkyboxApp/Main.cpp
)

set_target_properties(MJQSkyboxApp PROPERTIES
    CXX_EXTENSIONS OFF
)

file(TO_CMAKE_PATH "${PROJECT_SOURCE_DIR}" _mjq_skybox_repo_root)
target_compile_definitions(MJQSkyboxApp
    PRIVATE
        "MJQ_SKYBOX_REPO_ROOT=\"${_mjq_skybox_repo_root}\""
)

target_link_libraries(MJQSkyboxApp
    PRIVATE
        MJQ::Engine
        "$<BUILD_INTERFACE:MJQBuildOptions>"
)


