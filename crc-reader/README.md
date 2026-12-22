# crc-reader

Независимая C17-библиотека последовательного чтения обычных неизменяемых POSIX-файлов с накоплением CRC32. Не зависит от PRL.

```cmake
# Для OSE перед add_subdirectory: set(CRC_READER_OSE ON)
add_subdirectory(crc-reader)
target_link_libraries(my_target PRIVATE crc-reader)
```

По умолчанию используется zlib; для OSE требуется SDK с ose_spi/checksum.h. Все функции возвращают CRC_READER_STATUS_T. CRC_READER_OK означает успех. read читает ровно запрошенный размер, read_raw исключает байты из CRC, skip читает и отбрасывает байты с CRC, finish дочитывает остаток и возвращает CRC через указатель. Сравнение с эталоном выполняет вызывающий код. После успешного open обязательно вызвать close, даже при ошибке. Позиционирования нет. Максимальный размер файла UINT32_MAX.

Тесты на Linux: из каталога prl-loader выполнить make test (включает независимый тест ридера).
