# CEdev v13 native builds only. Use the top-level Makefile as the entry point.
ifeq ($(shell command -v cedev-config),)
$(error Install CEdev v13.0 and add CEdev/bin to PATH; see docs/BUILD.md or the ZIP's INSTALL.txt)
endif
CEDEV_TOOLCHAIN := $(shell cedev-config --prefix)
CE_MAKEFILE := $(shell cedev-config --makefile)
ifeq ($(wildcard $(CEDEV_TOOLCHAIN)/meta/ld.alm),)
$(error Expected CEdev v13.0 (fasmg linker) in $(CEDEV_TOOLCHAIN); check PATH)
endif

# The host file name is independent of the eight-byte TI variable name.
VERSION := $(file <VERSION)
NAME = SOULFALL
TARGET8XP = SOULFALLCE.8xp
FPS ?= 30
DESCRIPTION = "SoulFallCE $(VERSION)"
COMMENT = SoulFallCE $(VERSION) - The Tide Bell
ICON = icon.png
ARCHIVED = NO
COMPRESSED = YES
COMPRESSED_MODE = zx0
OBJDIR = obj
BINDIR = bin
ifeq ($(MAKECMDGOALS),debug)
COMPRESSED = NO
OBJDIR = obj/debug
BINDIR = bin/debug
endif

# Per-unit -Oz is smaller here than LTO. Keep the arithmetic helpers in RAM.
# The v13 tail-call transform spills and reloads the GraphX wrapper
# arguments. Ordinary calls are smaller and faster on this target.
CFLAGS = -std=c11 -Oz -fno-optimize-sibling-calls -Wall -Wextra -Wshadow -Wconversion -Wdouble-promotion \
         -Wstrict-prototypes -Wmissing-prototypes -Wformat=2 -Wundef -Werror
override CFLAGS += -DSF_FPS=$(FPS) -DSF_VERSION=\"$(VERSION)\" -MP -fstack-usage
LTO = NO
# The optional final bitcode pass has no dependency file.
LTOFLAGS = $(filter-out -MP,$(CFLAGS))
PREFER_OS_CRT = NO
PREFER_OS_LIBC = YES
HAS_LIBCXX = NO
HAS_PRINTF = NO
LIBLOAD_LIBS := $(addprefix $(CEDEV_TOOLCHAIN)/lib/libload/,fileioc.lib graphx.lib keypadc.lib)

.DELETE_ON_ERROR:
DEPS = Makefile VERSION $(CC) $(OBJDIR)/.config
include $(CE_MAKEFILE)

# The SDK discovers libraries with a wildcard and treats the icon as optional.
# Require our actual inputs, even for an incremental build.
$(ICONSRC): $(ICON) $(CONVIMG)
$(BINDIR)/$(TARGETBIN): $(FASMG) $(LIBLOAD_LIBS) $(LINKER_SCRIPT) $(CEDEV_TOOLCHAIN)/meta/ld.alm
$(BINDIR)/$(TARGET8XP): $(CONVBIN)

.PHONY: FORCE
# CEdev includes only existing .d files. A .src or .bc without its header
# list is not safe to reuse, even if the C file itself hasn't changed.
WITH_DEPS := $(addsuffix .%,$(basename $(DEPFILES)))
$(filter-out $(WITH_DEPS),$(LINK_CSOURCES)): FORCE

# The linker emits these alongside the .bin, without separate SDK rules.
SIDE_OUTPUTS := $(BINDIR)/$(TARGETMAP) $(if $(filter debug,$(MAKECMDGOALS)),$(BINDIR)/$(NAME).debug)
ifneq ($(filter-out $(wildcard $(SIDE_OUTPUTS)),$(SIDE_OUTPUTS)),)
$(BINDIR)/$(TARGETBIN): FORCE
endif

# Make tracks file dates, not flag changes or removed translation units.
CONFIG = $(CC) $(EZCFLAGS) $(LTO) $(LTOFLAGS) $(CSOURCES) \
         $(filter-out $(FASMG_V),$(FASMGFLAGS)) $(CONVBINFLAGS)
$(OBJDIR)/.config: FORCE
	$(Q)mkdir -p $(@D)
	$(Q)printf '%s\n' $(call QUOTE_ARG,$(CONFIG)) > $@.new
	$(Q)if cmp -s $@.new $@; then rm $@.new; else mv $@.new $@; fi
