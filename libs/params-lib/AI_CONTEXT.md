# PRL — контекст для продолжения разработки с ИИ

Снимок решений на 2026-12-29. Прочитай этот документ и актуальные исходники перед продолжением работы. Это контекст, а не указание автоматически реализовать все перечисленные планы. Последнее явное решение пользователя имеет приоритет. Отвечай по-русски.

## Цель и стиль
Разрабатываем библиотеку PRL на C для RTOS OSE: параметры, массивы, константы в общей памяти. Менеджер загружает бинарные образы и публикует контексты; клиенты работают с ними. Нужен простой, надежный, предсказуемый код без искусственных абстракций и оберток ради симметрии. Объясняй компромиссы, не меняй рекомендации без новых аргументов. Внешние функции с префиксом prl_, локальные static без него. Имена переменных содержательные: status, header, context, result, new_context, nread; допустимы fd, crc, addr, desc, i. Не использовать s, h, ctx, r, out вместо понятных имен. Комментарии на русском, нейтральные, Doxygen для публичного API, без пересказа очевидного. Заголовки самодостаточны; .c включает собственный .h первым, не дублирует уже явно включенные им заголовки. Предпочитать guard clauses, не навязывать goto или единственный return.

## Репозиторий и состояние
Публичная рабочая копия: ex123ya-stack/PublicShare, main, libs/params-lib/. Реальный проект может отличаться; не считать публичную копию полным OSE-проектом. Перед правками читать актуальные файлы и SHA. Последние известные коммиты: 630e232edf0ef22752e5d68d7fd95a027d87bdbb (объединение менеджера и схемы); 940f798c65b8f1438129452538f5fd15a0be1939 (ExternalProject); d42e6e6c08078113c756a0c4a96d930c50ab130b (CMake библиотеки); 3fa2eafec898162db4ba01cebd8d6a7a09c6f9c9 (README); 8fcbc9a33dd969684f2c87da09ca7079084a2bc7 (макросы доступа).
В копии есть менеджер параметров, утилиты, внутренние структуры, формат образа, CMake, пример superbuild, заголовки схемы. Полноценный клиент, менеджеры массивов/констант, генератор образов и CRC-патчер еще не представлены. Последние макросы доступа не проверены с настоящим клиентским заголовком. Ранее схема проверялась GCC C11 с вручную сформированным def и заглушками, менеджер — с OSE-заглушками; полного CMake/OSE теста не было. Не выдавать это за проверку целевой системы.

## Архитектура и имена
Три независимые подсистемы, собственные форматы и API. prl_mgr_init_params, prl_mgr_init_arrays, prl_mgr_init_consts. manager_params.c, manager_arrays.c, manager_constants.c, manager_utils.c/.h, manager.h в src. Фактические имена в публичной копии имеют префикс params-lib-. Не нужен manager.c без самостоятельной логики. params_internal.c/.h и аналоги — общие внутренние операции/представления для менеджера и клиента.
Одна статическая библиотека .a: обычный линкер извлекает нужные объектные файлы; не использовать whole-archive без причины. Менеджер и клиент не должны искусственно зависеть друг от друга.
Последнее решение по именованию: высокоуровневые заголовки prl-schema-*, несмотря на длину; schema отражает проектную схему, не только типизацию. Макросы сохраняют PRL_PARAM_* и PRL_TYPE_OF. Низкоуровневые пока params-lib-*, возможное будущее переименование в prl-* требует отдельного согласования.
Целевая структура (еще НЕ перенесена в Git):
    params-lib/ (в будущем prl/)
      interface/ — низкоуровневые публичные заголовки
      src/ — реализация, внутренние image-заголовки и manager.h
      schema/
        interface/
          prl-schema.h
          prl-schema-common.h
          prl-schema-params.h
          prl-schema-params-types.h
          prl-schema-params-ids.h
          prl-schema-params-access.h
          аналогичные arrays и consts
        image-gen/
        prl.cmake
        CMakeLists.txt
      CMakeLists.txt
В публичной копии пока include/ с prl.h, prl-params.h, prl-params-types.h, prl-params-ids.h, prl-params-access.h, prl.cmake в корне библиотеки. Не переименовывать без запроса. Агрегаторы по подсистемам и один общий prl-schema.h; не нужны отдельные общие агрегаторы types/ids/access. PRL_TYPE_OF можно вынести в prl-schema-common.h. Ключи глобально уникальны. Предпочтение PRL_PARAM_COUNT, но в Git пока PRL_PARAMS_COUNT.

## Схема X-macro
Каждый участвующий рабочий модуль содержит один prl.def, не отдельный CMake и не отдельный macro.h. Записи:
    PRL_PARAM(key, type, flags, default_value)
    PRL_ARRAY(key, type, count, flags, default_value)
    PRL_CONST(key, type, flags, value)
CMake формирует один prl-schema.def без include guard: задает неопределенные PRL_PARAM/ARRAY/CONST как пустые макросы, включает абсолютные пути модульных prl.def в заданном порядке, в конце undef всех трех. Порядок определяет ID; все потребители и генератор используют одну схему. Желателен отдельный хеш совместимости схемы, CRC его не заменяет.
Условные зависимости в prl.def: PRL_PARAMS_INCLUDE_TYPES и PRL_PARAMS_INCLUDE_DEPS (аналоги для других подсистем). Сначала проход подключения типов с пустыми записями, затем typedef-проход:
    #define PRL_PARAM(key, type, flags, default_value) typedef type PRL_TYPE_OF_##key;
    #include "prl-schema.def"
    #define PRL_TYPE_OF(key) PRL_TYPE_OF_##key
ID через enum и PRL_PARAM_ID(key). Обычные заголовки защищены guard, def — нет.
Пользовательские флаги можно объединить в проектном prl-flags.h с PRL_FLAG_* при одинаковой семантике; низкоуровневые типы флагов подсистем независимы. C17 enum ограничен представимостью в int; C23 позволяет фиксированный underlying type. Для 16-битных масок обычный enum допустим.

## Типобезопасный доступ
Используем C11 _Generic без default для проверки точного совместимого типа указателя до приведения к байтовому буферу. GET принимает изменяемый T*, SET — T* и const T*. sizeof(PRL_TYPE_OF(key)) передается в низкоуровневый API. Управляющее выражение _Generic не вычисляется; выбранное выражение вычисляется один раз. Явное приведение может обойти проверку, typedef не создает новый несовместимый тип. Возможна проверка предельного размера параметра на этапе компиляции.
Пример:
    #define PRL_PARAM_GET(key, value) \
        prl_param_get(PRL_PARAM_ID(key), \
            (uint8_t *)_Generic((value), PRL_TYPE_OF(key) *: (value)), \
            sizeof(PRL_TYPE_OF(key)))
    #define PRL_PARAM_SET(key, value) \
        prl_param_set(PRL_PARAM_ID(key), \
            (const uint8_t *)_Generic((value), \
                PRL_TYPE_OF(key) *: (value), \
                const PRL_TYPE_OF(key) *: (value)), \
            sizeof(PRL_TYPE_OF(key)))
Низкоуровневые сигнатуры из обсуждения (сверять с настоящим заголовком params-lib-param.h):
    prl_param_init(PROCESS dispatcher_id)
    prl_param_get(id, uint8_t *dst, size)
    prl_param_set(id, const uint8_t *src, size)
    prl_param_get_ex(id, uint8_t *dst, size, PRL_PARAM_INFO_T *info)
    prl_param_set_ex(id, const uint8_t *src, size, user_flags_mask, user_flags_value)
    prl_param_read(id, uint8_t *dst, capacity, PRL_PARAM_SIZE_T *size)
    prl_param_read_with_info(id, uint8_t *dst, capacity, PRL_PARAM_INFO_T *info)
    prl_param_get_info(id, info)
    prl_param_get_size(id, size)
    prl_param_get_updated_at(id, updated_at)
    prl_param_get_flags(id, flags)
    prl_param_set_flags(id, mask, value)
    prl_param_enable_flags(id, flags)
    prl_param_disable_flags(id, flags)
    prl_param_next(iter, mask, value)
    prl_param_next_any(iter, mask)
Возвращаемый тип PARAMS_LIB_RETCODE. Простые get/set и enable/disable — static inline над расширенными функциями.
Высокоуровневые макросы нужны для GET, SET, GET_EX, SET_EX, GET_INFO, GET_SIZE, GET_UPDATED_AT, GET_FLAGS, SET_FLAGS, ENABLE_FLAGS, DISABLE_FLAGS. READ/READ_WITH_INFO не нужны: телеметрия и универсальные потребители используют числовые ID, байтовый буфер, capacity и фактический размер. INIT/NEXT/NEXT_ANY также только низкоуровневые. В Git два READ-макроса еще есть; удалить при следующем согласованном изменении. В Git SET_EX последний аргумент макроса называется flags, хотя семантически это значение под маской.

## Defaults — последнее решение
default_value остается в prl.def, используется генератором. Отдельный публичный prl-schema-params-defaults.h пока НЕ делать. Если исходное значение нужно прикладному модулю, вынести в его локальный consts.h и использовать в prl.def и коде. Простые значения можно оставлять прямо в def. При реальной потребности в универсальном PRL_PARAM_DEFAULT(key) добавить отдельный заголовок позже. Плюсы такого заголовка: единый интерфейс, типизация, восстановление. Минусы: зависимости всех модулей, возможное дублирование объектов, различия массивов и скаляров, лишний публичный API. C23 constexpr поддерживает скаляры, структуры, массивы; массив нельзя инициализировать другим массивом как выражением. Для статического образа массива удобен макрос со списком инициализации, например #define TABLE_DEFAULT {1U, 2U, 3U, 4U}. Проверять поддержку C23 целевым компилятором. При передаче списков через промежуточные макросы учитывать раскрытие запятых.

## Менеджер и бинарные образы
Каждый загрузчик самостоятельно проверяет свой формат, CRC, выделяет память, загружает дескрипторы и данные, публикует готовый контекст. Не делать универсальный loader, общий header или state machine без реальной общности. Два прохода (CRC и загрузка) ради простоты и низкого RAM; предполагается неизменность файла между проходами.
Текущий формат параметров: header magic uint32_t, desc_count uint16_t, data_align uint16_t, desc_offset/data_offset/data_size uint32_t; размер 20 байт. Magic 0xDEF1412U. Дескриптор образа: offset uint32_t, size и flags uint16_t, размер 8 байт. CRC последние 4 байта файла, не поле заголовка. PRL_IMAGE_CRC_SIZE 4U. Проверять CRC всего файла от начала до EOF по residue CRC32_GOOD. CRC32_INIT, ose_crc32 и CRC32_GOOD сверить с OSE SDK, не предполагать стандартную полиномиальную схему/порядок байт/final XOR. Размер файла брать fstat; не добавлять total_size в header без необходимости. Размеры секций проверять без переполнения, исключая CRC trailer. Проверять magic, ненулевые count/data_size, data_align степень двойки <=4096, границы секций и отсутствие пересечения; допускаются gaps и произвольный порядок секций. Проверять размер и offset каждого дескриптора. ABI статические проверки размеров; endian и выравнивание согласовать с target.
Runtime: PRL_PARAM_ID_T/SIZE_T/FLAGS_T uint16_t, TIME_T uint32_t; PRL_PARAM_INFO_T содержит size, flags, updated_at. PRL_PARAM_DESC_T содержит offset и вложенный info (не расплющивать ради мнимой экономии). PRL_PARAMS_CONTEXT_T содержит data, descs, desc_count. updated_at при загрузке 0. desc_count заполняется при выделении из header, не счетчик прогресса. Имя окружения PRL_PARAMS_CTX_ENV_NAME = "PRL_PARAMS_CONTEXT".
load_context: fstat в off_t, проверить диапазон перед size_t, проверить минимум header+CRC, load_header, verify_crc, alloc_context, load_descs, load_data. При ошибке освобождает частичный контекст; выходные аргументы только при успехе. Не делать load_sections ради двух вызовов. alloc_context принимает header, вычисляет размеры и выравнивания, проверяет overflow; allocator гарантирует 4096 alignment, compile-time asserts для runtime типов, не дублировать гарантию лишними проверками. load_data читает сразу в shared memory. load_descs конвертирует образ в runtime и проверяет offset/size. Не проверять лишние свойства, если формат их не требует.
init владеет жизненным циклом: проверка published, NULL path, open, load_context, close, publish set_envp(0,...), free при ошибке публикации, published=true при успехе. Однопоточная стартовая инициализация, не thread-safe. Обсуждалось: ошибку close после успешного read-only load логировать и продолжать публикацию, чтобы ненулевой статус не означал уже опубликованный контекст; в Git пока close error прерывает и освобождает. При ошибке загрузки можно объединять статус close через OR. Семантику OSE close и set_envp проверять по SDK. Не ретраить close(EINTR) вслепую.

## manager_utils
Внутренние операции над системными ресурсами, не владельцы контекста. PRL_MGR_STATUS_T uint32_t, ноль success, ошибки непересекающиеся биты. Возвращать статус из всех fallible utils, bool только для предикатов, align_up возвращает size_t. Реальный проект может группировать ошибки грубее, Git пока granular. Не вводить struct для fd. open(&fd,path,flags,mode), close, seek(fd,off_t,whence), read(fd,buffer,size,&nread), read_exact, file_size(fd,off_t*), alloc_shared, free_shared, set_envp, align_up, verify_crc. read обрабатывает EINTR, ограничивает запрос SSIZE_MAX, EOF success с nread=0; read_exact повторяет и считает преждевременный EOF ошибкой. verify_crc делает seek(0), читает буфер 256 байт, обновляет CRC фактическим nread, сравнивает residue; позиция EOF, последующие операции сами seek. Вызывать из load_context после проверки header, до allocation. set_envp wrapper только менеджеру, клиентский get_envp не требует искусственной симметрии. В Git mmap/munmap с PRL_MGR_SHARED_MMAP_FLAGS — адаптация, проверить реальный OSE allocator и его free API.

## CMake и сборка
В реальном проекте исходники project/src/libs/params-lib, рабочие модули project/src/components/<mod>, общие заголовки project/src/include, общий addon project/cmake только задает переменные путей. project/libs — автоматически формируемый выход: архивы и плоский include/, НЕ исходники. Все модули и библиотеки независимые ExternalProject. Модули уже подключают libs/include, не навязывать новые INTERFACE targets и include paths. Один архив PRL, промежуточные файлы в build/libs/prl, образы отдельно в системных файлах.
Корневую lroa_add_lib(lib_dir) сохранить с минимальными изменениями: cmake_parse_arguments(PARSE_ARGV 1 LIB "" "" "DEPENDS;CMAKE_ARGS"), ExternalProject_Add с SOURCE_DIR, BINARY_DIR, LIST_SEPARATOR "|", CMAKE_ARGS toolchain и Release плюс LIB_CMAKE_ARGS, BUILD_ALWAYS 1, DEPENDS LIB_DEPENDS, INSTALL_COMMAND "", LOG_CONFIGURE/LOG_BUILD. Исходный LOG_RESULT 1 сохранен по просьбе, проверить поддержку CMake (не стандартная известная опция). Список модулей — пути, не имена. Передача через string(REPLACE ";" "|" prl_modules "${MODULES}") и "-DPRL_MODULES:STRING=${prl_modules}", LIST_SEPARATOR восстановит semicolon в дочернем проекте. PRL_PROJECT_ROOT, PRL_OUTPUT_DIR передаются аналогично. Не нужно повторно объявлять PRL_MODULES CACHE. add_subdirectory наследует обычные переменные. DEPENDS обеспечивает порядок, не линковку.
CMake библиотеки всегда публикует low-level headers и строит библиотеку, если соответствующие исходники/опции доступны. Если PRL_MODULES пуст, warning и отключение schema/image generation, удаление устаревших известных schema outputs. Предпочтение простому if(NOT PRL_MODULES), в Git пока длинное условие. Если есть модули — prl_generate_schema, публикация high-level headers, генератор. Целевая организация add_subdirectory(schema) вместо смешивания уровней, еще не реализована. В Git PRL_BUILD_MANAGER ON по умолчанию, пример OFF, поскольку нет SDK; OFF сейчас не создает архив клиента (его нет). file(GLOB CONFIGURE_DEPENDS) для поиска модульных prl.def и заголовков, file(GENERATE) для schema. Проверять удаление устаревших файлов и повторную публикацию после удаления output dir: BUILD_ALWAYS не гарантирует повторную конфигурацию.
Генератор образов: target compiler формирует .o с агрегатом в выделенной секции, objcopy извлекает секцию, скрипт дописывает CRC, сохраняет образ в нужный путь. Не нужен исполняемый генератор/main/linker script, если секция содержит самодостаточные данные без relocations. Проверять ABI, endian, alignment, relocations, CRC. Генератор внутри schema/image-gen, отдельный target/step, не отдельный ExternalProject. Форматные image.h внутренние в src, доступны генератору приватно, не публиковать как клиентский API.

## Как продолжать
1. Сначала прочитать актуальные файлы Git, сверить этот снимок с кодом и новым запросом.
2. Не выполнять весь backlog автоматически. Менять только согласованное.
3. При запросе залить в Git использовать PublicShare/main, если пользователь не указал иное; проверять актуальный SHA и результат записи, сообщать commit/link. Не заявлять о сборке или тестах, которых не было.
4. Ближайшие обсужденные, но не выполненные изменения: убрать два READ-макроса, согласовать физический перенос schema и имена prl-schema-*, упростить условие CMake, реализовать генератор и остальные подсистемы по мере запросов. Defaults header пока не делать.
5. Обновлять этот контекст после существенных решений по просьбе пользователя.
