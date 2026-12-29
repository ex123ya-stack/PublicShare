cmake_minimum_required(VERSION 3.16)
project(prl-superbuild-example LANGUAGES C)

include(ExternalProject)

# Пример расширения общей функции корневого CMake.
# DEPENDS — цели других ExternalProject, CMAKE_ARGS — аргументы дочернего CMake.
function(lroa_add_lib lib_dir)
    cmake_parse_arguments(PARSE_ARGV 1 LIB "" "" "DEPENDS;CMAKE_ARGS")

    if(LIB_UNPARSED_ARGUMENTS OR LIB_KEYWORDS_MISSING_VALUES)
        message(FATAL_ERROR "Invalid library arguments: ${ARGN}")
    endif()

    get_filename_component(lib_src "${lib_dir}" ABSOLUTE
                           BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
    if(NOT EXISTS "${lib_src}/CMakeLists.txt")
        message(FATAL_ERROR "Library CMakeLists.txt not found: ${lib_src}")
    endif()

    get_filename_component(lib_name "${lib_src}" NAME)
    set(lib_binary "${CMAKE_BINARY_DIR}/libs/${lib_name}")

    set(common_args "-DCMAKE_BUILD_TYPE=Release")
    if(CMAKE_TOOLCHAIN_FILE)
        list(APPEND common_args "-DCMAKE_TOOLCHAIN_FILE:FILEPATH=${CMAKE_TOOLCHAIN_FILE}")
    endif()

    ExternalProject_Add(${lib_name}
        SOURCE_DIR      "${lib_src}"
        BINARY_DIR      "${lib_binary}"
        LIST_SEPARATOR  "|"
        CMAKE_ARGS
            ${common_args}
            ${LIB_CMAKE_ARGS}
        DEPENDS         ${LIB_DEPENDS}
        BUILD_ALWAYS    1
        INSTALL_COMMAND ""
        LOG_CONFIGURE   1
        LOG_BUILD       1
    )
endfunction()

# В рабочем проекте используется уже существующий список путей.
set(MODULES
    modules/module-a
    modules/module-b
    modules/module-without-prl
)

# Преобразуем разделитель списка для передачи через ExternalProject.
string(REPLACE ";" "|" prl_modules "${MODULES}")

# У библиотеки-примера нет зависимостей от настоящего OSE SDK.
# В рабочей системе здесь регистрируется настоящая crc-lib.
lroa_add_lib(example-dependency)

# Выходной путь в примере переопределён, чтобы не менять дерево исходников.
# В рабочем проекте его можно оставить полностью под управлением params-lib.
set(prl_output "${CMAKE_BINARY_DIR}/published")

lroa_add_lib(../../libs/params-lib
    DEPENDS example-dependency
    CMAKE_ARGS
        "-DPRL_PROJECT_ROOT:PATH=${CMAKE_CURRENT_SOURCE_DIR}"
        "-DPRL_MODULES:STRING=${prl_modules}"
        "-DPRL_OUTPUT_DIR:PATH=${prl_output}"
        "-DPRL_BUILD_MANAGER:BOOL=OFF"
)

# Потребитель получает схему после завершения ExternalProject params-lib.
add_executable(schema-check schema-check.c)
add_dependencies(schema-check params-lib)
target_include_directories(schema-check PRIVATE "${prl_output}/include")
target_compile_features(schema-check PRIVATE c_std_11)

enable_testing()
add_test(NAME prl-schema COMMAND schema-check)
