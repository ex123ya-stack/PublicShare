# Linux, GCC/Clang, GNU ld, zlib, Python 3. На борту см. README.
CC ?= cc
PYTHON ?= python3
CPPFLAGS += -D_POSIX_C_SOURCE=200809L -Isrc -Iinclude -Itests/fixture
CFLAGS += -std=c17 -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Werror -g
LOADER = src/params-lib-manager.c src/params-lib-manager-param.c
WRAP = -Wl,--wrap=read -Wl,--wrap=close -Wl,--wrap=open -Wl,--wrap=fstat

.PHONY: test sanitize clean
test:
	mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LOADER) tests/test_loader.c $(WRAP) -lz -o build/test-loader
	$(PYTHON) tests/run.py build/test-loader

sanitize: CFLAGS += -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer -no-pie
sanitize: test

clean:
	rm -f build/test-loader
