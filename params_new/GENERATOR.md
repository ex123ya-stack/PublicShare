# Генератор PRL

Из каталога params_new на Linux с Python 3.9+, GNU Make 4.3+, GCC, binutils и zlib

```sh
make -f generator.mk check
```

Команда проверяет парсер и загружает результат через менеджер с имитацией OSE. Для отдельного запуска генератора без компиляции

```sh
python3 tools/generate.py --input example/system.prl --output build/gen
```

Результат в build/gen — prl-generated.h, prl-image.c и prl.d. Сборка Make добавляет image.o и params-little.bin или params-big.bin в зависимости от порядка байтов. Для другой платформы задайте CC, CFLAGS, OBJCOPY и ENDIAN явно и используйте чистый каталог сборки. ENDIAN задаёт способ записи CRC. Представление данных формирует компилятор.

## Директивы

- IMPORT("file.prl") обходит регистрации в точке импорта в глубину. Повторный путь учитывается один раз. Циклы запрещены.
- INCLUDE("file.h") подключает локальный заголовок. Все пути разрешаются от текущего файла PRL.
- DEPENDS("limits.prl") делает доступными начальные значения REG_CONST через PRL_CONST_DEFAULT(KEY) в исходнике образа. Ключи зависимого файла не получают ID до явного IMPORT. Значения доступны во всём исходнике образа.
- REG_PARAM(KEY, type, flags, initializer) создаёт параметр. Для массивного типа используйте typedef в заголовке.
- REG_CONST(KEY, type, value) требует тип размером 4 байта.
- REG_ARRAY(KEY, element_type, count, initializer) описывает массив.

В каждой группе ID начинаются с нуля в порядке обхода. Изменение состава или порядка регистраций может сдвинуть ID. Пересобирайте все потребители совместно. Для доступа используйте PRL_PARAM_ID(GAIN) и PRL_TYPE_OF(GAIN).

Секция .prl_params соответствует заголовку из include/params-lib-param-image.h. Секции .prl_arrays и .prl_consts содержат только исходные значения без заголовков. Образы этих подсистем ещё не определены.

Используйте доверенные исходники C17. Парсер передаёт выражения компилятору. Указатели и адресные инициализаторы недопустимы, автоматической проверки релокаций пока нет. Для проверки перед извлечением используйте readelf -r build/gen/image.o.

## CMake

Пример генерации для Makefiles с CMake 3.20+. Зависимости от заголовков отслеживает компилятор.

```cmake
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(gen "${CMAKE_CURRENT_BINARY_DIR}/gen")
set(script "${CMAKE_CURRENT_SOURCE_DIR}/tools/generate.py")
set(root "${CMAKE_CURRENT_SOURCE_DIR}/example/system.prl")
add_custom_command(
    OUTPUT "${gen}/prl-generated.h" "${gen}/prl-image.c"
    COMMAND "${Python3_EXECUTABLE}" "${script}" --input "${root}" --output "${gen}"
    DEPENDS "${script}" "${root}"
    DEPFILE "${gen}/prl.d"
    VERBATIM)
add_library(prl_image OBJECT "${gen}/prl-image.c")
target_include_directories(prl_image PRIVATE include)
```
