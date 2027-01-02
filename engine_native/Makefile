# Run in devkitPro MSYS from this directory. No recompiler or XBE required.
ROOT ?= ../..
HAL := $(ROOT)/xboxrecomp-wiiu/wiiu-hal
WUT := $(DEVKITPRO)/wut
OUT ?= $(ROOT)/build-native
CC := $(DEVKITPPC)/bin/powerpc-eabi-gcc
CFLAGS := -std=gnu11 -O3 -ffp-contract=off -mcpu=750 -mtune=750 -meabi -mhard-float -ffunction-sections -fdata-sections -Wall -Wextra -Wno-unused-parameter -DESPRESSO -D__WIIU__ -I. -Icore -I../src -I$(HAL)/include -I$(HAL)/src -I$(WUT)/include
SOURCES := $(wildcard assets/*.c render/*.c physics_ai/*.c core/*.c input/*.c) ../src/td_h264.c ../src/td_assets.c $(addprefix $(HAL)/src/,audio_ax.c gx2_material.c gx2_wiiu.c texture_bytes.c input_wiiu.c)
HEADERS := $(wildcard physics_ai/*.h core/*.h render/*.h assets/*.inc $(HAL)/include/hal/*.h) $(HAL)/src/xr_matrix_shaders.h ../src/native/graphics/culling_ps.c
IMAGES := $(OUT)/takedown_native $(OUT)/takedown_native_lan
.PHONY: all elf
.SECONDARY:
all: $(addsuffix .wuhb,$(IMAGES))
elf: $(addsuffix .elf,$(IMAGES))
$(OUT)/takedown_native_lan.elf: CFLAGS += -DNATIVE_LAN
$(OUT)/%.elf: $(SOURCES) $(HEADERS) Makefile
	mkdir -p $(OUT)
	$(CC) $(CFLAGS) -specs=$(WUT)/share/wut.specs $(SOURCES) -L$(WUT)/lib -lwut -lm -Wl,--wrap=WHBGfxGetTVColourBuffer,--wrap=WHBGfxGetTVDepthBuffer,--wrap=WHBGfxFinishRenderTV,--wrap=GX2GetSystemTVScanMode,--wrap=GX2WaitTimeStamp,-Map,$@.map -o $@
$(OUT)/%.rpx: $(OUT)/%.elf
	elf2rpl $< $@
$(OUT)/%.wuhb: $(OUT)/%.rpx
	wuhbtool $< $@ --name="Takedown Native" --short-name="Takedown Native" --author="WeeWooU"
