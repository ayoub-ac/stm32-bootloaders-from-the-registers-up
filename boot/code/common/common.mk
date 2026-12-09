# common.mk - included by every example Makefile.
#   TARGET  := flashtest     name of the program
#   SRCS    := main.c        its own sources
#   LIBS    := clock uart    drivers from code/lib (optional)
#   KIND    := boot          link into the bootloader's 16 KB
#   KIND    := app           link for slot A and slot B and wrap each
#   VERSION := 2             in an image with this version (apps only)
# Without KIND the program owns the whole flash (stm32g431.ld).
CODE    := $(abspath $(dir $(lastword $(MAKEFILE_LIST)))..)
TP      := $(CODE)/../third_party
BUILD   := build
PYTHON  ?= python3

CC      := arm-none-eabi-gcc
OBJCOPY := arm-none-eabi-objcopy
SIZE    := arm-none-eabi-size

ARCH    := -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard
INC     := -I. -I$(CODE)/lib -I$(CODE)/common \
           -I$(TP)/cmsis-device-g4/Include \
           -I$(TP)/CMSIS_5/CMSIS/Core/Include
CFLAGS  := $(ARCH) -std=c11 -O2 -g -Wall -Wextra -Werror \
           -ffreestanding -fno-common -ffunction-sections \
           -fdata-sections -DSTM32G431xx $(INC) $(DEFS)
LDFLAGS := -nostdlib -L$(CODE)/common -Wl,--gc-sections \
           -Wl,--no-warn-rwx-segments

ALL_SRCS := $(SRCS) $(CODE)/common/startup.c \
            $(CODE)/common/libc_min.c $(LIBS:%=$(CODE)/lib/%.c)
DEPS    := $(wildcard *.h $(CODE)/lib/*.h $(CODE)/common/*.h) \
           $(CODE)/common/sections.ld Makefile

IMG     := $(BUILD)/$(TARGET)-v$(VERSION)
ifeq ($(KIND),app)
all: $(IMG)-a.img $(IMG)-b.img
else
all: $(BUILD)/$(TARGET).elf
endif

ifeq ($(KIND),boot)
LDSCRIPT := $(BUILD)/boot.ld
else
LDSCRIPT := $(CODE)/common/stm32g431.ld
endif

# Linker scripts from layout.h: the C preprocessor fills in the map.
$(BUILD)/boot.ld: $(CODE)/common/boot.ld.in $(CODE)/lib/layout.h
	@mkdir -p $(BUILD)
	$(CC) -E -P -x c -I$(CODE)/lib $< -o $@
$(BUILD)/app-%.ld: $(CODE)/common/app.ld.in $(CODE)/lib/layout.h
	@mkdir -p $(BUILD)
	$(CC) -E -P -x c -DSLOT_$* -I$(CODE)/lib $< -o $@

$(BUILD)/$(TARGET).elf: $(ALL_SRCS) $(DEPS) $(LDSCRIPT)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(ALL_SRCS) $(LDFLAGS) -T$(LDSCRIPT) \
	    -Wl,-Map=$(BUILD)/$(TARGET).map -lgcc -o $@
	$(SIZE) $@

# An application: one ELF per slot, then header + binary = image.
$(BUILD)/$(TARGET)-%.elf: $(ALL_SRCS) $(DEPS) $(BUILD)/app-%.ld
	$(CC) $(CFLAGS) $(ALL_SRCS) $(LDFLAGS) -T$(BUILD)/app-$*.ld \
	    -Wl,-Map=$(BUILD)/$(TARGET)-$*.map -lgcc -o $@
$(IMG)-%.img: $(BUILD)/$(TARGET)-%.elf $(CODE)/../tools/mkimage.py
	$(OBJCOPY) -O binary $< $(BUILD)/$(TARGET)-$*.bin
	$(PYTHON) $(CODE)/../tools/mkimage.py \
	    $(BUILD)/$(TARGET)-$*.bin $* $(VERSION) $@

# Program the board over its ST-LINK with OpenOCD.
flash: $(BUILD)/$(TARGET).elf
	openocd -f board/st_nucleo_g4.cfg \
	    -c "program $< verify reset exit"

clean:
	rm -rf $(BUILD)

.SECONDARY:
.PHONY: all flash clean
