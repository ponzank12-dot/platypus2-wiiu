#---------------------------------------------------------------------------------
# Platypus 2 — Wii U Homebrew Port (devkitPPC + wut + SDL2)
#---------------------------------------------------------------------------------
ifeq ($(strip $(DEVKITPRO)),)
$(error "Please set DEVKITPRO in your environment. export DEVKITPRO=<path to>/devkitpro")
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
CFLAGS   := -g -O2 -Wall -Wno-unused-variable -ffunction-sections $(ARCH) $(MACHDEP) \
            -D__WIIU__ -D__WUT__
CXXFLAGS := $(CFLAGS) -std=c++17 -fno-rtti -fno-exceptions
ASFLAGS  := -g $(ARCH)
LDFLAGS   = -specs=$(WUT_ROOT)/share/wut.specs -g $(ARCH) -Wl,--gc-sections -Wl,--defsym=sigaction=0

PKG_LIBS := $(shell $(DEVKITPRO)/portlibs/wiiu/bin/powerpc-eabi-pkg-config --libs SDL2_mixer SDL2_image sdl2 2>/dev/null)
ifeq ($(strip $(PKG_LIBS)),)
LIBS     := -lSDL2_mixer -lSDL2_image -lSDL2 \
            -lvorbisidec -logg -lmpg123 -lopusfile -lopus -lflac -lmodplug \
            -lpng -ljpeg -lwebp -lz \
            -lwut -lm
else
LIBS     := $(PKG_LIBS) -lwut -lm
endif

#---------------------------------------------------------------------------------
# Build rules
#---------------------------------------------------------------------------------
ifneq ($(BUILD),$(notdir $(CURDIR)))

export OUTPUT   := $(CURDIR)/$(TARGET)
export TOPDIR   := $(CURDIR)
export VPATH    := $(foreach dir,$(SOURCES),$(CURDIR)/$(dir))
export DEPSDIR  := $(CURDIR)/$(BUILD)

CFILES      := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.c)))
CPPFILES    := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.cpp)))
export OFILES   := $(CPPFILES:.cpp=.o) $(CFILES:.c=.o)

export INCLUDE  := $(foreach dir,$(INCLUDES),-I$(CURDIR)/$(dir)) \
                   -I$(DEVKITPRO)/portlibs/wiiu/include \
                   -I$(DEVKITPRO)/portlibs/wiiu/include/SDL2 \
                   -I$(DEVKITPRO)/portlibs/ppc/include \
                   -I$(WUT_ROOT)/include \
                   -I$(CURDIR)/$(BUILD)

export LIBPATHS := -L$(DEVKITPRO)/portlibs/wiiu/lib \
                   -L$(DEVKITPRO)/portlibs/ppc/lib \
                   -L$(WUT_ROOT)/lib

.PHONY: $(BUILD) clean all

all: $(BUILD)

$(BUILD):
	@[ -d $@ ] || mkdir -p $@
	@$(MAKE) --no-print-directory -C $(BUILD) -f $(CURDIR)/Makefile

clean:
	@echo clean ...
	@rm -fr $(BUILD) $(TARGET).elf $(TARGET).rpx $(TARGET).wuhb

else

CFLAGS   += $(INCLUDE)
CXXFLAGS += $(INCLUDE)
DEPENDS  := $(OFILES:.o=.d)

$(OUTPUT).wuhb: $(OUTPUT).rpx
	@echo linking ... $(notdir $@)
	@$(WUHBTOOL) $< $@ --name="$(APP_NAME)" --short-name="$(APP_SHORTNAME)" --author="$(APP_AUTHOR)"

$(OUTPUT).rpx: $(OUTPUT).elf
	@echo converting ... $(notdir $@)
	@$(ELF2RPL) $< $@

$(OUTPUT).elf: $(OFILES)
	@echo linking ... $(notdir $@)
	@$(CXX) $(LDFLAGS) -Wl,-Map,$(notdir $*.map) $(OFILES) $(LIBPATHS) $(LIBS) -o $@

-include $(DEPENDS)

endif
