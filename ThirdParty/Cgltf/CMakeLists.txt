# ThirdParty/Cgltf/CMakeLists.txt
# Header-only cgltf v1.15 glTF 2.0 parser. Implementation is compiled only in Source/Resource/Src/Decoders.

add_library(cgltf INTERFACE)

target_include_directories(cgltf SYSTEM INTERFACE
    "${CMAKE_CURRENT_SOURCE_DIR}"
)
