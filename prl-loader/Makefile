# Linux, GCC/Clang, GNU ld, zlib, Python 3. На борту см. README.
CC ?= cc
PYTHON ?= python3
CPPFLAGS += -D_POSIX_C_SOURCE=200809L -Isrc -I../crc-reader/include
CFLAGS += -std=c17 -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Werror -g
READER = ../crc-reader/src/crc-reader.c
LOADER = $(READER) src/params-lib-manager.c src/params-lib-manager-param.c
WRAP = -Wl,--wrap=read -Wl,--wrap=close
HOST = -Iinclude -Itests/fixture
OSE_MODEL = -DCRC_READER_OSE -Itests/fixture

.PHONY: test sanitize clean
test:
	mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) $(READER) ../crc-reader/tests/test_reader.c -lz -o build/test-reader
	./build/test-reader
	$(CC) $(CPPFLAGS) $(CFLAGS) $(OSE_MODEL) $(READER) ../crc-reader/tests/test_reader.c -lz -o build/test-reader-ose
	./build/test-reader-ose
	$(CC) $(CPPFLAGS) $(CFLAGS) $(HOST) $(LOADER) tests/test_loader.c $(WRAP) -lz -o build/test-loader
	$(PYTHON) tests/run.py build/test-loader
	$(CC) $(CPPFLAGS) $(CFLAGS) $(HOST) -DCRC_READER_OSE $(LOADER) tests/test_loader.c $(WRAP) -lz -o build/test-loader-ose
	$(PYTHON) tests/run.py build/test-loader-ose
	$(CC) $(CPPFLAGS) $(CFLAGS) -c port/ose-memory.c -o build/ose-memory.o

sanitize: CFLAGS += -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer -no-pie
sanitize: test

clean:
	rm -f build/test-loader build/test-reader build/test-loader-ose build/test-reader-ose build/ose-memory.o
