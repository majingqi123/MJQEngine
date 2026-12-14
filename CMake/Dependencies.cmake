# CMake/Dependencies.cmake
# Centralized third-party dependency integration with static isolation and SYSTEM headers.

include_guard(GLOBAL)

function(mjq_add_third_party_dependencies)
    if(MJQ_BUILD_TESTS AND NOT TARGET Catch2::Catch2WithMain)
        block(SCOPE_FOR VARIABLES)
            set(BUILD_SHARED_LIBS OFF)
            set(CMAKE_COMPILE_WARNING_AS_ERROR OFF)
            set(CATCH_INSTALL_DOCS OFF CACHE BOOL "" FORCE)
            set(CATCH_INSTALL_EXTRAS OFF CACHE BOOL "" FORCE)
            set(CATCH_DEVELOPMENT_BUILD OFF CACHE BOOL "" FORCE)
            add_subdirectory("${PROJECT_SOURCE_DIR}/ThirdParty/Catch2" "${CMAKE_CURRENT_BINARY_DIR}/_third_party/Catch2" SYSTEM)
        endblock()
    endif()
endfunction()

