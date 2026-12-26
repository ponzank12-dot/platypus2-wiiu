#---------------------------------------------------------------------------------
# Platypus 2 — Wii U Homebrew Port (devkitPPC + wut + SDL2)
#---------------------------------------------------------------------------------
ifeq ($(strip $(DEVKITPRO)),)$(error "Please set DEVKITPRO in your environment. export DEVKITPRO=<path to>/devkitpro")
endif

TOPDIR ?= $(CURDIR)
include $(DEVKITPRO)/wut/share/wut_rules

#---------------------------------------------------------------------------------
# Target & Metadata
#---------------------------------------------------------------------------------
TARGET        := Platypus2
BUILD         := build
SOURCES       := src
INCLUDES      := src
APP_NAME      := Platypus 2 Wii U
APP_AUTHOR    := Homebrew Port
APP_SHORTNAME := Platypus2

#---------------------------------------------------------------------------------
# Flags
#---------------------------------------------------------------------------------
ARCH     := -mcpu=750 -meabi -mhard-float
CFLAGS   := -g -O2 -Wall -Wno-unused-variable -ffunction-sections $(ARCH)$(MACHDEP) \
            -D__WIIU__ -D__WUT__
CXXFLAGS := $(CFLAGS) -std=c++17 -fno-rtti -fno-exceptions
ASFLAGS  := -g $(ARCH)
LDFLAGS   = -specs=$(WUT_ROOT)/share/wut.specs -g$(ARCH) -Wl,--gc-sections -Wl,--defsym=sigaction=0

PKG_LIBS := $(shell$(DEVKITPRO)/portlibs/wiiu/bin/powerpc-eabi-pkg-config --libs SDL2_mixer SDL2_image sdl2 2
