cmake_minimum_required(VERSION 3.16)

# Project-level PRL schema and typed interface.
# The image generator consumes the same schema from this directory.
add_library(prl-interface INTERFACE)
target_include_directories(prl-interface INTERFACE ${CMAKE_CURRENT_SOURCE_DIR})

if(TARGET params-lib)
  target_link_libraries(prl-interface INTERFACE params-lib)
endif()
