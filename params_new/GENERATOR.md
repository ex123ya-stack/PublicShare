# Генератор параметров PRL

Из каталога params_new выполните `make -f generator.mk check`. Нужны Python 3.9+, GNU Make 4.3+, GCC или Clang, GNU binutils и zlib для модели OSE. Цель check запускается на хосте. Сборка не меняет демонстрационный params.bin в корне.

Для генерации только исходников выполните

```sh
python3 tools/generate.py --input example/system.prl --output build/gen/params
```

## Четыре директивы

```c
IMPORT("../common.prl")
INCLUDE("nav-types.h")
DEPENDS("../limits.h")

REG_PARAM(NAV_CONFIG, NAV_CONFIG_T, CRITICAL, {
    .timeout = NAV_TIMEOUT_MS,
    .limits = {-10, 20}
})
```

- IMPORT обходит .prl в точке вызова. Повторный путь учитывается один раз, цикл вызывает ошибку. Порядок обхода задаёт номера с нуля. После изменения состава пересоберите все модули.
- INCLUDE добавляет заголовок типов в prl-param-types.h.
- DEPENDS добавляет C-заголовок в prl-param-defaults.h. Здесь доступны типы и определения для начальных значений и флагов.
- REG_PARAM принимает ключ, тип, флаги, инициализатор. Для массивов используйте typedef. REG_ARRAY и REG_CONST вызывают ошибку.

Для генерации достаточно Python 3.9+ со стандартной библиотекой. Пути разрешаются от текущего файла. Ключи состоят из латинских букв, цифр и подчёркиваний, первая позиция не может быть цифрой.

Лексер обрабатывает UTF-8, триграфы C17, склейку физических строк, комментарии // и /* ... */, литералы и экранирование. Комментарий заменяется пробелом. Внутри литералов сохраняются исходные escape-последовательности. Вне литералов переносы заменяются пробелами, чтобы значения помещались в однострочные #define.

Запятые внутри (), [] и {} остаются частью аргумента. Это правило PRL позволяет записывать вложенные инициализаторы без внешних скобок. Макросы C в выражениях раскрываются при компиляции. Директивы #include, #define и #if внутри .prl не поддерживаются. Для объявления сложных типов используйте typedef в C-заголовке. Лексер не проверяет грамматику C и не вычисляет значения. Используйте доверенные исходники.

## Результат в build/gen/params

| Файл | Содержимое |
|---|---|
| prl-param-ids.h | PRL_PARAM_ID(key), PRL_PARAM_COUNT |
| prl-param-types.h | PRL_TYPE_OF(key) |
| prl-param-defaults.h | PRL_DEFAULT_OF(key), PRL_PARAM_FLAGS(key) |
| prl-param-image.c | Единая структура в .prl_params |
| prl.d | Зависимости от .prl, включая вложенные |

```c
#include "prl-param-ids.h"
#include "prl-param-defaults.h"
PRL_TYPE_OF(NAV_CONFIG) config = PRL_DEFAULT_OF(NAV_CONFIG);
```

Значение DEFAULT предназначено для инициализации. На старом prl-generated.h новый код не основан. Подключайте нужные заголовки отдельно.

Для другой платформы задайте CC, CFLAGS, READELF, OBJCOPY и ENDIAN через Make и используйте чистый каталог сборки. Цель all проверяет секции релокаций .rel.prl_params и .rela.prl_params, извлекает образ через objcopy и записывает CRC. Проверка релокаций не исключает все указательные типы. Для образа допустимы только данные без адресов. ENDIAN задаёт способ записи CRC, порядок байтов значений определяет компилятор.

## Пример CMake для этапа генерации (Makefiles, 3.20+)

```cmake
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(gen "${CMAKE_CURRENT_BINARY_DIR}/gen")
set(script "${CMAKE_CURRENT_SOURCE_DIR}/tools/generate.py")
set(root "${CMAKE_CURRENT_SOURCE_DIR}/example/system.prl")
set(outputs "${gen}/prl-param-ids.h" "${gen}/prl-param-types.h"
            "${gen}/prl-param-defaults.h" "${gen}/prl-param-image.c")
add_custom_command(OUTPUT ${outputs}
    COMMAND "${Python3_EXECUTABLE}" "${script}" --input "${root}"
            --output "${gen}"
    DEPENDS "${script}" "${root}"
    DEPFILE "${gen}/prl.d"
    VERBATIM)
add_custom_target(prl_generate DEPENDS ${outputs})
add_library(prl_headers INTERFACE)
add_dependencies(prl_headers prl_generate)
target_include_directories(prl_headers INTERFACE "${gen}")
add_library(prl_image OBJECT "${gen}/prl-param-image.c")
target_link_libraries(prl_image PRIVATE prl_headers)
target_include_directories(prl_image PRIVATE include)
```

Подключите prl_headers ко всем потребителям. Заголовки C отслеживает компилятор. Для получения бинарника нужны последующие этапы из generator.mk.
