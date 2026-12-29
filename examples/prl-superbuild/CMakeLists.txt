cmake_minimum_required(VERSION 3.16)
project(prl-superbuild-example LANGUAGES C)

include(ExternalProject)

# В примере используем toolchain корневой конфигурации, если он задан.
set(LROA_TOOLCHAIN_FILE "${CMAKE_TOOLCHAIN_FILE}")

# Пример расширения общей функции корневого CMake.
# DEPENDS — цели других ExternalProject, CMAKE_ARGS — аргументы дочернего CMake.
function(lroa_add_lib lib_dir)
    cmake_parse_arguments(PARSE_ARGV 1 LIB "" "" "DEPENDS;CMAKE_ARGS")

    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/${lib_dir}/CMakeLists.txt")
        get_filename_component(lib_name ${lib_dir} NAME)
        set(lib_src "${CMAKE_CURRENT_SOURCE_DIR}/${lib_dir}")
        set(lib_binary "${CMAKE_BINARY_DIR}/libs/${lib_name}")

        message(STATUS "Adding library: ${lib_dir} (build dir: ${lib_binary})")

        ExternalProject_Add(${lib_name}
            SOURCE_DIR ${lib_src}
            BINARY_DIR ${lib_binary}
            LIST_SEPARATOR "|"
            CMAKE_ARGS
                -DCMAKE_TOOLCHAIN_FILE=${LROA_TOOLCHAIN_FILE}
                -DCMAKE_BUILD_TYPE=Release
                ${LIB_CMAKE_ARGS}
            BUILD_ALWAYS 1
            DEPENDS ${LIB_DEPENDS}
            INSTALL_COMMAND ""
            LOG_CONFIGURE 1
            LOG_BUILD 1
            LOG_RESULT 1
        )
    else()
        message(WARNING "Skipped library '${lib_dir}': no CMakeLists.txt found")
    endif()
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
