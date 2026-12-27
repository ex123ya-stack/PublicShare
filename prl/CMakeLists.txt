cmake_minimum_required(VERSION 3.16)

# Header-only typed interface over params-lib.
# The parent project must define a CMake target named params-lib.
add_library(prl-interface INTERFACE)

target_include_directories(prl-interface INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(prl-interface INTERFACE
    params-lib
)
