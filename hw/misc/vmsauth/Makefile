# SPDX-License-Identifier: BSD-2-Clause
#
# Copyright (c) 2025 Ventana Micro Systems Inc.
#

# Select Make Options:
MAKEFLAGS += -r --no-print-directory

# Use native target if not specified
TARGET ?= native

# Build for DEBUG (y) / RELEASE (n) (default)
VMSAUTH_DEBUG ?= n

VERSION := $(shell git rev-parse --short HEAD)
DATE    := $(shell date +%Y-%m-%d)

# Readlink -f requires GNU readlink
ifeq ($(shell uname -s), Darwin)
  READLINK ?= greadlink
else
  READLINK ?= readlink
endif

# Find out source, build, and install directories
src_dir = $(CURDIR)

ifdef O
  build_dir = $(shell $(READLINK) -f $(O))
else
  build_dir = $(CURDIR)/build
endif
ifeq ($(build_dir), $(CURDIR))
  $(error Build directory is same as source directory.)
endif

install_root_dir_default = $(CURDIR)/install
ifdef I
  install_root_dir = $(shell $(READLINK) -f $(I))
else
  install_root_dir = $(install_root_dir_default)
endif
ifeq ($(install_root_dir), $(CURDIR))
  $(error Install root directory is same as source directory.)
endif
ifeq ($(install_root_dir), $(build_dir))
  $(error Install root directory is same as build directory.)
endif

docs_dir = $(build_dir)/docs
install_docs_dir = $(install_root_dir)/docs

# Check if verbosity is ON for build process
CMD_PREFIX_DEFAULT := @
ifeq ($(V), 1)
	CMD_PREFIX :=
else
	CMD_PREFIX := $(CMD_PREFIX_DEFAULT)
endif

# Setup path of directories
export target_subdir = $(TARGET)
export target_dir = $(src_dir)/target/$(target_subdir)
export include_dir = $(src_dir)/inc
export submodule_dir = $(src_dir)/lib/ext/mbedtls
export lib_dir = $(src_dir)/lib
export lib_include_dir = $(src_dir)/lib/inc
export test_dir = $(src_dir)/test

# Find library version
VMSAUTH_VERSION_GIT = $(shell if [ -d $(src_dir)/.git ]; then \
			git describe --long --match 'v*' --dirty; fi)

# Setup compilation commands
ifeq ($(LLVM), 1)
CC		=	clang
AR		=	llvm-ar
LD		=	ld.lld
OBJCOPY		=	llvm-objcopy
AS 		= 	clang
else
ifdef CROSS_COMPILE
CC		=	$(CROSS_COMPILE)gcc
AR		=	$(CROSS_COMPILE)ar
LD		=	$(CROSS_COMPILE)ld
AS		=	$(CROSS_COMPILE)as
OBJCOPY		=	$(CROSS_COMPILE)objcopy
else
CC		?=	gcc
AR		?=	ar
LD		?=	ld
AS		?=	as
OBJCOPY		?=	objcopy
endif
endif

CPP		=	$(CC) -E

# Setup list of objects.mk files
lib-object-mks  = $(shell if [ -d $(lib_dir)/ ]; then find $(lib_dir) -iname "objects.mk" | sort -r; fi)
env-object-mks  = $(shell if [ -d $(target_dir)/ ]; then find $(target_dir) -iname "objects.mk" | sort -r; fi)
test-object-mks = $(shell if [ -d $(test_dir)/ ]; then find $(test_dir) -iname "objects.mk" | sort -r; fi)

# Include target config.mk
include $(target_dir)/config.mk

# Include all object.mk files
include $(lib-object-mks)
include $(env-object-mks)
include $(test-object-mks)

# Setup list of objects and elfs
mbedtls-lib-objs-path-y = $(foreach obj, $(mbedtls-lib-objs-y), $(build_dir)/lib/$(obj))
vmsauth-lib-objs-path-y = $(foreach obj, $(vmsauth-lib-objs-y), $(build_dir)/lib/$(obj))
env-objs-path-y  = $(foreach obj, $(env-objs-y), $(build_dir)/target/native/$(obj))
test-objs-path-y = $(foreach elf, $(test-elfs-y), $(foreach obj, $($(elf)-objs-y), $(build_dir)/$(obj)))
test-elfs-path-y = $(foreach elf, $(test-elfs-y), $(build_dir)/test/$(elf).elf)

ver-obj-path = $(build_dir)/verdata.o

# Setup list of deps files for objects
deps-y  = $(mbedtls-lib-objs-path-y:.o=.dep)
deps-y += $(vmsauth-lib-objs-path-y:.o=.dep)

ifeq ($(TARGET), native)
ifeq ($(VMSAUTH_TESTS), y)
deps-y += $(env-objs-path-y:.o=.dep)
deps-y += $(test-objs-path-y:.o=.dep)
endif
endif

# Setup compilation commands flags
ifeq ($(VMSAUTH_DEBUG), y)
GENFLAGS	 =	-g -O0 -DVMSAUTH_DEBUG
else
GENFLAGS	 =	-O2 -DVMSAUTH_RELEASE
endif

ifneq ($(VMSAUTH_VERSION_GIT), )
GENFLAGS	+=	-DVMSAUTH_VERSION_GIT="\"$(VMSAUTH_VERSION_GIT)\""
endif

GENFLAGS	+=	-Wall -Werror
GENFLAGS	+=	-I$(include_dir) -I$(lib_include_dir)
GENFLAGS	+=	-I$(submodule_dir)/include
GENFLAGS	+=	-I$(submodule_dir)/library
GENFLAGS	+=	$(target-genflags-y)

CFLAGS		 =	$(GENFLAGS)
CFLAGS		+=	$(target-cflags-y)
CFLAGS		+=	-fno-asynchronous-unwind-tables -fno-unwind-tables
ifneq ($(VMSAUTH_DEBUG), y)
CFLAGS		+=	-fno-common -fdata-sections -ffunction-sections
endif

CPPFLAGS	+=	$(GENFLAGS)
CPPFLAGS	+=	$(target-cppflags-y)

ARFLAGS		 =	rcs

ifneq ($(VMSAUTH_DEBUG), y)
ELFFLAGS	+=	-Wl,--gc-sections
endif

ELFFLAGS	+=	-static
ELFFLAGS	+=	$(target-ldflags-y)

ELFFLAGS	+=	-L$(build_dir) -lvmsauth

LDFLAGS		+=	-Xlinker -Map=$(1).map

# Setup functions for compilation
define dynamic_flags
-I$(shell dirname $(2)) -D__OBJNAME__=$(subst -,_,$(shell basename $(1) .o))
endef

copy_file = $(CMD_PREFIX)mkdir -p `dirname $(1)`; \
	    echo " COPY      $(subst $(build_dir)/, , $(1))"; \
	    cp -f $(2) $(1)

inst_file = $(CMD_PREFIX)mkdir -p `dirname $(1)`; \
	    echo " INSTALL   $(subst $(install_root_dir)/, , $(1))"; \
	    cp -f $(2) $(1)

inst_list = $(CMD_PREFIX)if [ ! -z "$(4)" ]; then \
	    mkdir -p $(1)"/"$(3); \
	    for rel_file in $(4) ; do \
	    dest_file=$(1)"/"$(3)"/"`echo $$rel_file`; \
	    dest_dir=`dirname $$dest_file`; \
	    src_file=$(2)"/"`echo $$rel_file`; \
	    echo " INSTALL   "$(3)"/"`echo $$rel_file`; \
	    mkdir -p $$dest_dir; \
	    cp -f $$src_file $$dest_file; \
	    done \
	    fi

inst_docs = $(CMD_PREFIX)mkdir -p $(1); \
	    if [  -d $(2) ]; then \
	    echo " INSTALL   docs"; \
	    cp -rf $(2) $(1); \
	    if [ -f $(3) ]; then \
	    cp $(3) $(1)/vmsauth_refmanual.pdf; \
	    fi \
	    fi

inst_dir = $(CMD_PREFIX)mkdir -p $(1); \
	   echo " INSTALL   $(subst $(install_root_dir)/, , $(1))"; \
	   rm -rf $(1); \
	   cp -rf $(2) $(1)

compile_cc_dep = $(CMD_PREFIX)mkdir -p `dirname $(1)`; \
		 echo " CC-DEP    $(subst $(build_dir)/, , $(1))"; \
		   printf %s `dirname $(1)`/  > $(1) && \
		 $(CC) $(CFLAGS) $(call dynamic_flags, $(1), $(2)) \
		   -MM $(2) >> $(1) || rm -f $(1)

compile_cc = $(CMD_PREFIX)mkdir -p `dirname $(1)`; \
	     echo " CC        $(subst $(build_dir)/, , $(1))"; \
	     $(CC) $(CFLAGS) $(call dynamic_flags, $(1), $(2)) -c $(2) -o $(1)

compile_ar = $(CMD_PREFIX)mkdir -p `dirname $(1)`; \
	     echo " AR        $(subst $(build_dir)/, , $(1))"; \
	     $(AR) $(ARFLAGS) $(1) $(2)

combine_ar = $(CMD_PREFIX)mkdir -p `dirname $(1)`; \
	     echo " AR        $(subst $(build_dir)/, , $(1))"; \
	     $(CC) -r -o $(1) -Wl,--whole-archive $(2) $(3)

compile_elf = $(CMD_PREFIX)mkdir -p `dirname $(1)`; \
	      echo " ELF        $(subst $(build_dir)/, , $(1))"; \
	      $(CC) $(CFLAGS) $(2) $(3) $(4) $(ELFFLAGS) $(LDFLAGS) -o $(1)

compile_ver = $(CMD_PREFIX)mkdir -p `dirname $(1)`; \
	      printf 'const char meta[] = "version=%s-%s";\n' "$(VERSION)" "$(DATE)" \
	    | $(CC) $(CFLAGS) -x c - -c -o $(1)

lib-y = $(build_dir)/libmbedcrypto.a $(build_dir)/libvmsauth.a
ifeq ($(TARGET), native)
blobs-$(VMSAUTH_TESTS) += $(test-elfs-path-y)
endif

# Use the define keyword to get a multi-line message.
# GNU make appends ".  Stop.", so tweak the ending of our message accordingly.

define submodule_not_found_message
Submodule mbedtls not found.
Run `git submodule update --init` to fetch the submodule contents.
This is a fatal error
endef

# Default rule "make" should always be first rule
.PHONY: lib
lib: submodule_presence_check $(lib-y)

.PHONY: all
all: lib $(blobs-y)

.PHONY: tests
tests: all

.PHONY: submodule_presence_check
submodule_presence_check: printdetails
ifeq (, $(wildcard $(submodule_dir)/LICENSE))
	$(error $(submodule_not_found_message))
endif

.PHONY: printdetails
printdetails:
	$(info ------------------ VMSAUTH BUILD INFO --------------------)
	$(info TARGET:  ($(TARGET)))
	$(info CC:      ($(CC)))
	$(info CPP:     ($(CPP)))
	$(info AS:      ($(AS)))
	$(info AR:      ($(AR)))
	$(info LD:      ($(LD)))
	$(info CFLAGS:  ($(CFLAGS)))
	$(info LDFLAGS: ($(ELFFLAGS)))
	$(info ----------------------------------------------------------)

# Preserve all intermediate files
.SECONDARY:

$(build_dir)/%.elf: $(build_dir)/%.o $(test-objs-path-y) $(build_dir)/libvmsauth.a
	$(call compile_elf,$@, $<, $(foreach obj, $($(*F)-objs-y), $(build_dir)/$(obj)), $($(*F)-cflags-y))

$(build_dir)/libmbedcrypto.a: $(mbedtls-lib-objs-path-y)
	$(call combine_ar, $@, $^)

$(build_dir)/libvmsauth.a: $(vmsauth-lib-objs-path-y) $(env-objs-path-y) $(ver-obj-path)
	$(call combine_ar, $@, $^, $(build_dir)/libmbedcrypto.a)

$(build_dir)/%.dep: $(src_dir)/%.c
	$(call compile_cc_dep, $@, $<)

$(build_dir)/%.o: $(src_dir)/%.c
	$(call compile_cc, $@, $<)

$(ver-obj-path):
	$(call compile_ver,$@)

# Dependency files should only be included after default rules
# They should not be included for any "xxxconfig" or "xxxclean" rule
all-deps-1 = $(if $(findstring config, $(MAKECMDGOALS)), , $(deps-y))
all-deps-2 = $(if $(findstring clean, $(MAKECMDGOALS)), , $(all-deps-1))
-include $(all-deps-2)

# Rule for "make install_reference_<xyz>"
.PHONY: install_reference_%
install_reference_%:
	$(call inst_file, $(install_root_dir)/reference/$(subst install_reference_, , $@)/include/vmsauth_types.h, $(src_dir)/include/vmsauth_types.h)
	$(call inst_list, $(install_root_dir), $(src_dir)/lib, reference/$(subst install_reference_, , $@), $($(subst install_reference_, ,$@)-sources-y))

# Rule for "make install"
.PHONY: install
install: $(build_dir)/libvmsauth.a $(src_dir)/COPYING.BSD $(foreach ref, $(lib-references-y), install_reference_$(ref))
	$(call inst_dir, $(install_root_dir)/include, $(include_dir))
	$(call inst_file, $(install_root_dir)/lib/$(target_subdir)/libvmsauth.a, $(build_dir)/libvmsauth.a)
	$(call inst_file, $(install_root_dir)/COPYING.BSD, $(src_dir)/COPYING.BSD)
	$(call inst_docs, $(install_docs_dir), $(build_dir)/docs/html, $(build_dir)/docs/latex/refman.pdf)

# Rule for "make clean"
.PHONY: clean
clean:
	$(CMD_PREFIX)mkdir -p $(build_dir)
	$(if $(V), @echo " RM        $(build_dir)/*.o")
	$(CMD_PREFIX)find $(build_dir) -type f -name "*.o" -exec rm -rf {} +
	$(if $(V), @echo " RM        $(build_dir)/*.a")
	$(CMD_PREFIX)find $(build_dir) -type f -name "*.a" -exec rm -rf {} +
	$(if $(V), @echo " RM        $(build_dir)/*.elf")
	$(CMD_PREFIX)find $(build_dir) -type f -name "*.elf" -exec rm -rf {} +

# Rule for "make distclean"
.PHONY: distclean
distclean: clean
	$(CMD_PREFIX)mkdir -p $(build_dir)
	$(if $(V), @echo " RM        $(build_dir)/*.dep")
	$(CMD_PREFIX)find $(build_dir) -type f -name "*.dep" -exec rm -rf {} +
ifeq ($(build_dir),$(CURDIR)/build)
	$(if $(V), @echo " RM        $(build_dir)")
	$(CMD_PREFIX)rm -rf $(build_dir)
endif
ifeq ($(install_root_dir),$(install_root_dir_default))
	$(if $(V), @echo " RM        $(install_root_dir_default)")
	$(CMD_PREFIX)rm -rf $(install_root_dir_default)
endif

.PHONY: docs
docs:
	$(CMD_PREFIX)mkdir -p $(docs_dir)
	$(CMD_PREFIX)cat docs/Doxyfile | sed -e "s#@@SRC_DIR@@#.#" -e "s#@@BUILD_DIR@@#$(build_dir)#" > $(docs_dir)/Doxyfile
	$(CMD_PREFIX)doxygen $(docs_dir)/Doxyfile
	$(CMD_PREFIX)make -C $(docs_dir)/latex

# Rule for make cleandocs
.PHONY: cleandocs
cleandocs:
	$(CMD_PREFIX)rm -rf $(build_dir)/docs

.PHONY: FORCE
FORCE:
