# ThirdParty/StbImage/CMakeLists.txt
# Header-only stb_image v2.34 decoder. Implementation is compiled only in Source/Resource/Src/Decoders.

add_library(stb_image INTERFACE)

target_include_directories(stb_image SYSTEM INTERFACE
    "${CMAKE_CURRENT_SOURCE_DIR}"
)
