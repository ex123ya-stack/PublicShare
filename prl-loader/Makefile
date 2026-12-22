# Только для тестов на Linux. На борту используйте исходники из README.
CC ?= cc
PYTHON ?= python3
CPPFLAGS += -D_POSIX_C_SOURCE=200809L -Iinclude -Isrc -Itests/fixture
CFLAGS += -std=c17 -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Werror -g
SOURCES = src/params-lib-manager.c src/manager/params.c src/prl-reader.c src/prl-crc32.c
HEADERS = $(wildcard include/*.h src/*.h src/manager/*.h tests/fixture/*.h)
WRAP = -Wl,--wrap=read -Wl,--wrap=close

.PHONY: test sanitize clean
test: build/test-loader build/ose-memory.o
	$(PYTHON) tests/run.py build/test-loader

build/test-loader: $(SOURCES) tests/test_loader.c $(HEADERS)
	mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) $(SOURCES) tests/test_loader.c $(WRAP) -o $@

# Отдельная компиляция заглушек, в тестовый бинарник они не линкуются.
build/ose-memory.o: port/ose-memory.c src/prl-memory.h
	mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

sanitize:
	mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) -fsanitize=address,undefined -fno-sanitize-recover=all \
		-fno-omit-frame-pointer -no-pie $(SOURCES) tests/test_loader.c $(WRAP) -o build/test-san
	$(PYTHON) tests/run.py build/test-san

clean:
	rm -f build/test-loader build/test-san build/ose-memory.o
