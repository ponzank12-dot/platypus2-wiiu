TOPDIR ?= $(CURDIR)
DEVKITPRO ?= /opt/devkitpro
WUT_ROOT ?= $(DEVKITPRO)/wut
include $(WUT_ROOT)/share/wut_rules

TARGET   := Platypus2
APP_NAME := Platypus 2 Wii U
APP_SHORTNAME := Platypus2
APP_AUTHOR := Homebrew Port

ARCH     := -mcpu=750 -meabi -mhard-float
INCLUDE  := -I$(CURDIR)/src -I$(DEVKITPRO)/portlibs/wiiu/include -I$(DEVKITPRO)/portlibs/wiiu/include/SDL2 -I$(DEVKITPRO)/portlibs/ppc/include -I$(WUT_ROOT)/include
LIBPATHS := -L$(DEVKITPRO)/portlibs/wiiu/lib -L$(DEVKITPRO)/portlibs/ppc/lib -L$(WUT_ROOT)/lib
CXXFLAGS := -g -O2 -Wall -Wno-unused-variable -ffunction-sections $(ARCH) $(MACHDEP) -D__WIIU__ -D__WUT__ -std=c++17 -fno-rtti -fno-exceptions $(INCLUDE)
LDFLAGS  := -specs=$(WUT_ROOT)/share/wut.specs -g $(ARCH) -Wl,--gc-sections -Wl,--defsym=sigaction=0
LIBS     := $(shell $(DEVKITPRO)/portlibs/wiiu/bin/powerpc-eabi-pkg-config --libs SDL2_mixer SDL2_image SDL2_ttf sdl2) -lwut -lm

CXX      := $(DEVKITPRO)/devkitPPC/bin/powerpc-eabi-g++
ELF2RPL  := $(DEVKITPRO)/tools/bin/elf2rpl
WUHBTOOL := $(DEVKITPRO)/tools/bin/wuhbtool

all: $(TARGET).wuhb

build/main.o: src/main.cpp src/level_loader.hpp src/font5x7.hpp src/lang_th.hpp src/clay_font.hpp
	@mkdir -p build
	$(CXX) $(CXXFLAGS) -c src/main.cpp -o build/main.o

$(TARGET).elf: build/main.o
	$(CXX) $(LDFLAGS) build/main.o $(LIBPATHS) $(LIBS) -o $(TARGET).elf

$(TARGET).rpx: $(TARGET).elf
	$(ELF2RPL) $(TARGET).elf $(TARGET).rpx

$(TARGET).wuhb: $(TARGET).rpx assets/icon.png assets/tv.png assets/drc.png
	$(WUHBTOOL) $(TARGET).rpx $(TARGET).wuhb --name="$(APP_NAME)" --short-name="$(APP_SHORTNAME)" --author="$(APP_AUTHOR)" --icon=assets/icon.png --tv-image=assets/tv.png --drc-image=assets/drc.png

clean:
	rm -rf build $(TARGET).elf $(TARGET).rpx $(TARGET).wuhb
