# make -f generator.mk
OUT ?= $(abspath build/gen/params)
GEN := $(OUT)/prl-param-ids.h $(OUT)/prl-param-types.h $(OUT)/prl-param-defaults.h
SRC := $(OUT)/prl-param-image.c
PYTHON ?= python3
OBJCOPY ?= objcopy
READELF ?= readelf
ENDIAN ?= $(shell $(PYTHON) -c 'import sys; print(sys.byteorder)')
all: $(OUT)/params-$(ENDIAN).bin

$(GEN) $(SRC) &: tools/generate.py example/system.prl
	$(PYTHON) tools/generate.py --cc "$(CC)" --input example/system.prl --output $(OUT)

$(OUT)/image.o: $(SRC) $(GEN)
	$(CC) $(CFLAGS) -std=c17 -Iinclude -Werror -MMD -MP -MF $(OUT)/image.d -c $(SRC) -o $@

$(OUT)/params-$(ENDIAN).bin: $(OUT)/image.o tools/patch_crc.py
	LC_ALL=C $(READELF) -rW $< > $(OUT)/relocs.txt
	@if grep -Eq '\.rela?\.prl_params' $(OUT)/relocs.txt; then echo "Relocations in .prl_params"; exit 1; fi
	$(OBJCOPY) -O binary -j .prl_params $< $(OUT)/params.raw
	$(PYTHON) tools/patch_crc.py $(OUT)/params.raw $@ --endian $(ENDIAN)

-include $(OUT)/prl.d $(OUT)/image.d

.PHONY: check
check: all
	$(CC) -std=c17 -D_POSIX_C_SOURCE=200809L -Iinclude -Isrc -Itests/fixture -I$(OUT) -DPRL_PARAMS_PATH='"$(OUT)/params-$(ENDIAN).bin"' src/params-lib-manager*.c tests/test_generated.c -lz -o $(OUT)/test
	$(OUT)/test
	$(PYTHON) tests/test_generator.py
