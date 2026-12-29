# Пример корневого CMakeLists.txt

Здесь показано, как передавать зависимости и произвольные параметры
дочернего CMake через универсальную функцию lroa_add_lib, не смешивая
их в ARGN.

```sh
cmake -S examples/prl-superbuild -B build/prl-example
cmake --build build/prl-example
ctest --test-dir build/prl-example --output-on-failure
```

Проект-пример не требует OSE SDK: отключена компиляция менеджера,
но используется настоящий механизм публикации заголовков и генерации схемы.
Проверяются ID, typedef, подключение локальных типов и начальных значений,
порядок модулей и очистка entry-макросов.

## Что перенести в рабочий корневой CMake

В существующей lroa_add_lib:

```cmake
cmake_parse_arguments(PARSE_ARGV 1 LIB "" "" "DEPENDS;CMAKE_ARGS")
```

В ExternalProject_Add:

```cmake
LIST_SEPARATOR "|"
CMAKE_ARGS
    # существующие общие аргументы
    ${LIB_CMAKE_ARGS}
DEPENDS ${LIB_DEPENDS}
```

Для существующего списка MODULES (пути относительно корня проекта):

```cmake
string(REPLACE ";" "|" prl_modules "${MODULES}")

lroa_add_lib(src/libs/crc-lib)

lroa_add_lib(src/libs/params-lib
    DEPENDS crc-lib
    CMAKE_ARGS
        "-DPRL_PROJECT_ROOT:PATH=${CMAKE_CURRENT_SOURCE_DIR}"
        "-DPRL_MODULES:STRING=${prl_modules}"
)
```

При другом имени списка используйте свою переменную. Существующую
настройку toolchain и пути сборки оставьте без изменений.
DEPENDS задаёт порядок сборки, а не линковку. У каждого потребителя
заголовков PRL должна быть зависимость от завершения внешнего проекта
params-lib. Все старые вызовы с позиционными зависимостями нужно
перевести на DEPENDS.

Выходные пути схемы, публичных заголовков и архива определяет
CMakeLists.txt библиотеки; корень не генерирует и не копирует схему.
`PRL_OUTPUT_DIR` передаётся только в демонстрационном проекте, чтобы
его результаты оказались в build, а не в исходниках.
