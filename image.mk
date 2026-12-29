ifneq ($(TOOLS_MK),1)
TOOLS_MK=1
include $(dir $(lastword $(MAKEFILE_LIST)))netpbm.mk
RM ?= rm -f
CP ?= cp
CC ?= gcc
AR ?= ar
EXE ?= $(if $(filter Windows_NT,$(OS)),.exe,)
CFLAGS += -std=gnu99 -Wall
CFLAGS += $(NETPBM_CPPFLAGS)
ifeq ($(DEBUG),1)
CFLAGS += -O0 -g -DDEBUG
else
CFLAGS += -O2
endif
export RM CP CC AR EXE IMAGE_MK CFLAGS LDFLAGS
endif
