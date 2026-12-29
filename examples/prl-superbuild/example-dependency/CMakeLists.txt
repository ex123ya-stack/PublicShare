cmake_minimum_required(VERSION 3.16)
project(example-dependency NONE)

# Только демонстрация зависимости между ExternalProject.
add_custom_target(example-dependency ALL
    COMMAND "${CMAKE_COMMAND}" -E echo "Example dependency ready"
)
