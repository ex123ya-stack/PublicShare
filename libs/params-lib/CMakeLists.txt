cmake_minimum_required(VERSION 3.16)
project(params-lib LANGUAGES C)

include(GNUInstallDirs)

option(PRL_BUILD_MANAGER "Build the OSE manager" ON)
option(PRL_BUILD_IMAGES "Generate PRL binary images" OFF)
option(PRL_INSTALL_GENERATOR "Install PRL image generator" OFF)

set(PRL_INSTALL_INCLUDE_DIR "${CMAKE_INSTALL_INCLUDEDIR}/prl"
    CACHE STRING "PRL header installation directory")
set(PRL_INSTALL_GENERATOR_DIR "${CMAKE_INSTALL_DATADIR}/prl/generator"
    CACHE STRING "PRL generator installation directory")

# Текущая структура репозитория: публичные заголовки находятся в include/.
set(prl_include_dir "${CMAKE_CURRENT_SOURCE_DIR}/include")
set(PRL_GENERATED_INCLUDE_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated/include")

if(NOT DEFINED PRL_PROJECT_ROOT)
    set(PRL_PROJECT_ROOT "${CMAKE_CURRENT_SOURCE_DIR}")
endif()

if(PRL_BUILD_MANAGER)
    add_library(params-lib STATIC
        src/params-lib-manager-params.c
        src/params-lib-manager-utils.c
    )
    target_include_directories(params-lib PRIVATE
        "${prl_include_dir}"
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
    )
    target_compile_features(params-lib PRIVATE c_std_11)

    if(DEFINED PRL_MGR_SHARED_MMAP_FLAGS)
        target_compile_definitions(params-lib PRIVATE
            "PRL_MGR_SHARED_MMAP_FLAGS=${PRL_MGR_SHARED_MMAP_FLAGS}")
    endif()

    install(TARGETS params-lib
        ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    )
endif()

install(DIRECTORY "${prl_include_dir}/"
    DESTINATION "${PRL_INSTALL_INCLUDE_DIR}"
    FILES_MATCHING PATTERN "*.h"
)

if(PRL_MODULES)
    file(MAKE_DIRECTORY "${PRL_GENERATED_INCLUDE_DIR}")
    set(PRL_SCHEMA_FILE "${PRL_GENERATED_INCLUDE_DIR}/prl-schema.def")
    include("${CMAKE_CURRENT_LIST_DIR}/prl.cmake")
    prl_generate_schema("${PRL_SCHEMA_FILE}"
                        "${PRL_PROJECT_ROOT}"
                        ${PRL_MODULES})

    install(FILES "${PRL_SCHEMA_FILE}"
        DESTINATION "${PRL_INSTALL_INCLUDE_DIR}"
    )
elseif(PRL_BUILD_IMAGES)
    message(FATAL_ERROR "PRL_BUILD_IMAGES requires PRL_MODULES")
endif()

if(PRL_BUILD_IMAGES OR PRL_INSTALL_GENERATOR)
    # Генератор пока не реализован в репозитории.
    if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/generator/CMakeLists.txt")
        message(FATAL_ERROR "PRL generator is not available in this source tree")
    endif()
    add_subdirectory(generator)
endif()
