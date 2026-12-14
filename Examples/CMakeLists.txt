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

