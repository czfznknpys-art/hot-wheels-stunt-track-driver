# Run make -C vita from source/
OUT ?= /tmp/stunt-vita
PREFIX := $(VITASDK)/bin/arm-vita-eabi-
CC_ARM := $(PREFIX)gcc
CFLAGS := -O2 -std=c11 -I../portable/engine -ffp-contract=off -Wall -Wextra -Werror -ffunction-sections -fdata-sections
ifeq ($(PROFILE),1)
CFLAGS += -DRACE_PROFILE
endif
ARMFLAGS := -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard
STUNT_ROOT := ..
include ../portable/sources.mk
CORE := $(addprefix ../,$(ENGINE))
OBJ := $(patsubst %.c,$(OUT)/objects/%.o,$(COMMON))
.PHONY: all host
all: $(OUT)/stunt.self
$(OUT)/objects/%.o: ../%.c
	@mkdir -p $(@D)
	$(CC_ARM) $(CFLAGS) $(ARMFLAGS) -MMD -c $< -o $@
# Keep the Vita entry point compact to leave room for module metadata.
$(OUT)/main.o: CFLAGS += -Os
$(OUT)/%.o: native/%.c
	@mkdir -p $(@D)
	$(CC_ARM) $(CFLAGS) $(ARMFLAGS) -MMD -c $< -o $@
$(OUT)/libstunt.a: $(OBJ)
	rm -f $@
	$(PREFIX)ar rcsD $@ $^
$(OUT)/stunt.elf: $(OUT)/main.o $(OUT)/libstunt.a
	$(CC_ARM) $(ARMFLAGS) -Wl,-q,-Map=$@.map $< -Wl,--whole-archive $(OUT)/libstunt.a -Wl,--no-whole-archive -lm -lSceTouch_stub -lScePower_stub -lSceCtrl_stub -lSceDisplay_stub -lSceAudio_stub -lSceSysmem_stub -lSceKernelThreadMgr_stub -o $@
	$(PREFIX)size $@
$(OUT)/stunt.self: $(OUT)/stunt.elf
	$(VITASDK)/bin/vita-elf-create $< $(OUT)/stunt.velf
	$(VITASDK)/bin/vita-make-fself $(OUT)/stunt.velf $@
host:
	@mkdir -p $(OUT)
	$(CC) $(CFLAGS) $(CORE) ../portable/engine/bridge.c native/check.c -lm -o $(OUT)/check
	$(OUT)/check "$(DATA)"
-include $(OBJ:.o=.d) $(OUT)/main.d

.PHONY: compare
compare: $(OUT)/stunt.elf
	$(CC) $(CFLAGS) -fPIC -shared $(CORE) -lm -o $(OUT)/host.so
	python3 arm_check.py $(OUT)/stunt.elf $(OUT)/host.so "$(DATA)"

.PHONY: stage
stage: $(OUT)/stunt.self
	mkdir -p $(OUT)/ux0/app/STNT00001/sce_sys
	cp $(OUT)/stunt.self $(OUT)/ux0/app/STNT00001/eboot.bin
	$(VITASDK)/bin/vita-mksfoex -s TITLE_ID=STNT00001 -s APP_VER=01.10 -s STITLE="Hot Wheels: Stunt Track Driver" "Hot Wheels: Stunt Track Driver" $(OUT)/ux0/app/STNT00001/sce_sys/param.sfo

.PHONY: package replay extended
package: stage
	python3 package.py $(OUT)/ux0/app/STNT00001 $(OUT)/STUNT.vpk
	python3 package.py --check $(OUT)/STUNT.vpk
	python3 tools/check_vpk.py $(OUT)/STUNT.vpk
TEST_SOURCE := tests/replay.c
.PHONY: results
results: TEST_SOURCE=tests/results.c
results: replay
extended: TEST_FLAGS=-DEXTENDED
extended: replay
replay: $(OUT)/libstunt.a
	$(CC_ARM) $(CFLAGS) $(ARMFLAGS) -DVITA_TEST $(TEST_FLAGS) -Inative -Wl,-q $(TEST_SOURCE) -Wl,--whole-archive $< -Wl,--no-whole-archive -lm -lSceTouch_stub -lScePower_stub -lSceCtrl_stub -lSceDisplay_stub -lSceAudio_stub -lSceSysmem_stub -lSceKernelThreadMgr_stub -o $(OUT)/replay.elf
	$(VITASDK)/bin/vita-elf-create $(OUT)/replay.elf $(OUT)/replay.velf
	$(VITASDK)/bin/vita-make-fself $(OUT)/replay.velf $(OUT)/replay.self
