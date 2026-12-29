cmake_minimum_required(VERSION 3.16)
project(params-lib LANGUAGES C)

option(PRL_BUILD_MANAGER "Build the OSE manager" ON)

# PRL_MODULES и PRL_PROJECT_ROOT могут поступать из родительского CMake или через -D.
if(DEFINED PRL_PROJECT_ROOT)
    set(default_output_dir "${PRL_PROJECT_ROOT}/libs")
else()
    set(PRL_PROJECT_ROOT "${CMAKE_CURRENT_SOURCE_DIR}")
    set(default_output_dir "${CMAKE_CURRENT_BINARY_DIR}/published")
endif()

# Выходные пути определяет сама библиотека.
set(PRL_OUTPUT_DIR "${default_output_dir}" CACHE PATH "PRL output directory")
set(public_include_dir "${PRL_OUTPUT_DIR}/include")

file(MAKE_DIRECTORY "${public_include_dir}")

# Публикация открытых заголовков в общий include проекта.
file(GLOB public_headers LIST_DIRECTORIES false CONFIGURE_DEPENDS
     "${CMAKE_CURRENT_SOURCE_DIR}/include/params-lib*.h")
foreach(header IN LISTS public_headers)
    get_filename_component(header_name "${header}" NAME)
    configure_file("${header}" "${public_include_dir}/${header_name}" COPYONLY)
endforeach()

if(PRL_BUILD_MANAGER)
    add_library(params-lib STATIC
        src/params-lib-manager-params.c
        src/params-lib-manager-utils.c
    )
    target_include_directories(params-lib
        PUBLIC "${public_include_dir}"
        PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src"
    )
    target_compile_features(params-lib PUBLIC c_std_11)
    set_target_properties(params-lib PROPERTIES
        ARCHIVE_OUTPUT_DIRECTORY "${PRL_OUTPUT_DIR}"
    )

    if(DEFINED PRL_MGR_SHARED_MMAP_FLAGS)
        target_compile_definitions(params-lib PRIVATE
            "PRL_MGR_SHARED_MMAP_FLAGS=${PRL_MGR_SHARED_MMAP_FLAGS}")
    endif()
endif()

# Высокоуровневый интерфейс и генератор зависят от состава модулей.
file(GLOB schema_headers LIST_DIRECTORIES false CONFIGURE_DEPENDS
     "${CMAKE_CURRENT_SOURCE_DIR}/include/prl*.h")

if(NOT DEFINED PRL_MODULES OR "${PRL_MODULES}" STREQUAL "")
    message(WARNING
        "PRL_MODULES is not specified. Schema and image generation are disabled."
    )
    # Удаляем ранее опубликованные файлы схемы этой библиотеки.
    file(REMOVE "${public_include_dir}/prl-schema.def")
    foreach(header IN LISTS schema_headers)
        get_filename_component(header_name "${header}" NAME)
        file(REMOVE "${public_include_dir}/${header_name}")
    endforeach()
else()
    include("${CMAKE_CURRENT_LIST_DIR}/prl.cmake")
    prl_generate_schema("${public_include_dir}/prl-schema.def"
                        "${PRL_PROJECT_ROOT}"
                        ${PRL_MODULES})

    foreach(header IN LISTS schema_headers)
        get_filename_component(header_name "${header}" NAME)
        configure_file("${header}" "${public_include_dir}/${header_name}" COPYONLY)
    endforeach()

    # Генератор пока не реализован в репозитории.
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tools/image-gen/CMakeLists.txt")
        add_subdirectory(tools/image-gen)
    endif()
endif()
