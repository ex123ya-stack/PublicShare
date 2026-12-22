# make -f generator.mk
OUT := $(abspath build/gen)
GEN := $(OUT)/prl-generated.h
SRC := $(OUT)/prl-image.c
PYTHON ?= python3
OBJCOPY ?= objcopy
ENDIAN ?= $(shell $(PYTHON) -c 'import sys; print(sys.byteorder)')
all: $(OUT)/params-$(ENDIAN).bin

$(GEN) $(SRC) &: tools/generate.py example/system.prl
	$(PYTHON) tools/generate.py --input example/system.prl --output $(OUT)

$(OUT)/image.o: $(SRC) $(GEN)
	$(CC) $(CFLAGS) -std=c17 -Iinclude -MMD -MF $(OUT)/image.d -c $(SRC) -o $@

$(OUT)/params-$(ENDIAN).bin: $(OUT)/image.o tools/patch_crc.py
	$(OBJCOPY) -O binary -j .prl_params $< $(OUT)/params.raw
	$(PYTHON) tools/patch_crc.py $(OUT)/params.raw $@ --endian $(ENDIAN)

-include $(OUT)/prl.d $(OUT)/image.d

.PHONY: check
check: all
	$(CC) -std=c17 -D_POSIX_C_SOURCE=200809L -Iinclude -Isrc -Itests/fixture -I$(OUT) -DPRL_PARAMS_PATH='"$(OUT)/params-$(ENDIAN).bin"' src/params-lib-manager*.c tests/test_generated.c -lz -o $(OUT)/test
	$(OUT)/test
	$(PYTHON) tests/test_generator.py
