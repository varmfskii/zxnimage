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
ifneq ($(OS),Windows_NT)
UNAME_S ?= $(shell uname -s)
endif
ifeq ($(OS),Windows_NT)
BUILD_SHARED ?= 0
else ifeq ($(UNAME_S),Darwin)
BUILD_SHARED ?= 1
else
BUILD_SHARED ?= 1
endif
ifeq ($(UNAME_S),Linux)
ifeq ($(BUILD_SHARED),1)
TOOL_LIBS ?= -L../libzxnimage -lzxnimage -L../libretroimage -lretroimage \
	-Wl,-rpath,'$$$$ORIGIN/../libzxnimage:$$$$ORIGIN/../libretroimage:$$$$ORIGIN/../lib'
else
TOOL_LIBS ?= ../libzxnimage/libzxnimage.a ../libretroimage/libretroimage.a
endif
else
TOOL_LIBS ?= ../libzxnimage/libzxnimage.a ../libretroimage/libretroimage.a
endif
export RM CP CC AR EXE IMAGE_MK CFLAGS LDFLAGS BUILD_SHARED TOOL_LIBS
endif
