#---------------------------------------------------------------------------------
# FNS Album - Makefile (devkitA64 / libnx / SDL2 / Mongoose / libcurl)
#---------------------------------------------------------------------------------
.SUFFIXES:

ifeq ($(strip $(DEVKITPRO)),)
$(error "Por favor, defina DEVKITPRO no seu ambiente. Ex: export DEVKITPRO=/opt/devkitpro")
endif

TOPDIR ?= $(CURDIR)
include $(DEVKITPRO)/libnx/switch_rules

#---------------------------------------------------------------------------------
# Metadados do Homebrew (.nro / .nacp)
#---------------------------------------------------------------------------------
TARGET      := FNSAlbum
APP_TITLE   := FNS Album
APP_AUTHOR  := feliphexp (FNS)
APP_VERSION := 1.0.0
APP_ICON    := icon.jpg

BUILD       := build
SOURCES     := source
DATA        := data
INCLUDES    := include

#---------------------------------------------------------------------------------
# Flags de Compilacao
#---------------------------------------------------------------------------------
ARCH        := -march=armv8-a+crc+crypto -mtune=cortex-a57 -mtp=soft -fPIE

MG_FLAGS    := -DMG_ARCH=MG_ARCH_UNIX \
               -DMG_ENABLE_POLL=0 \
               -DMG_ENABLE_IPV6=0 \
               -DMG_ENABLE_POSIX_FS=1 \
               -DMG_IO_SIZE=16384

CFLAGS      := -g -Wall -O2 -ffunction-sections $(ARCH) $(DEFINES) $(MG_FLAGS)
CFLAGS      += $(INCLUDE) -D__SWITCH__

CXXFLAGS    := $(CFLAGS) -std=gnu++17 -fno-rtti -fno-exceptions
ASFLAGS     := -g $(ARCH)
LDFLAGS     := -specs=$(DEVKITPRO)/libnx/switch.specs -g $(ARCH) -Wl,-Map,$(notdir $*.map)

#---------------------------------------------------------------------------------
# Bibliotecas (portlibs/switch)
#---------------------------------------------------------------------------------
LIBS        := $(shell $(PREFIX)pkg-config --libs SDL2_ttf sdl2 libcurl) -lmbedtls -lmbedx509 -lmbedcrypto -lnx -lm
LIBDIRS     := $(PORTLIBS) $(LIBNX)

#---------------------------------------------------------------------------------
# Regras internas de build
#---------------------------------------------------------------------------------
ifneq ($(BUILD),$(notdir $(CURDIR)))

export OUTPUT   := $(CURDIR)/$(TARGET)
export TOPDIR   := $(CURDIR)
export VPATH    := $(foreach dir,$(SOURCES),$(CURDIR)/$(dir)) \
                   $(foreach dir,$(DATA),$(CURDIR)/$(dir))

export DEPSDIR  := $(CURDIR)/$(BUILD)

CFILES          := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.c)))
CPPFILES        := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.cpp)))
SFILES          := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.s)))
BINFILES        := $(foreach dir,$(DATA),$(notdir $(wildcard $(dir)/*.*)))

ifeq ($(strip $(CPPFILES)),)
	export LD := $(CC)
else
	export LD := $(CXX)
endif

export OFILES_BIN := $(addsuffix .o,$(BINFILES))
export OFILES_SRC := $(CPPFILES:.cpp=.o) $(CFILES:.c=.o) $(SFILES:.s=.o)
export OFILES     := $(OFILES_BIN) $(OFILES_SRC)
export HFILES_BIN := $(addsuffix .h,$(subst .,_,$(BINFILES)))

export INCLUDE    := $(foreach dir,$(INCLUDES),-I$(CURDIR)/$(dir)) \
                     $(foreach dir,$(LIBDIRS),-I$(dir)/include) \
                     -I$(CURDIR)/$(BUILD) \
                     $(shell $(PREFIX)pkg-config --cflags SDL2_ttf sdl2 libcurl)

export LIBPATHS   := $(foreach dir,$(LIBDIRS),-L$(dir)/lib)

export OUTPUT_NRO := $(OUTPUT).nro
export OUTPUT_NACP:= $(OUTPUT).nacp
export NROFLAGS   := --icon=$(CURDIR)/$(APP_ICON) --nacp=$(OUTPUT).nacp

.PHONY: $(BUILD) clean all

all: $(BUILD)

$(BUILD):
	@[ -d $@ ] || mkdir -p $@
	@$(MAKE) --no-print-directory -C $(BUILD) -f $(CURDIR)/Makefile

clean:
	@echo Limpando build...
	@rm -fr $(BUILD) $(TARGET).nro $(TARGET).nacp $(TARGET).elf

else

.PHONY: all

DEPENDS := $(OFILES:.o=.d)

all: $(OUTPUT).nro

$(OUTPUT).nro: $(OUTPUT).elf $(OUTPUT).nacp

$(OUTPUT).elf: $(OFILES)

$(OFILES_SRC): $(HFILES_BIN)

-include $(DEPENDS)

endif
