ifneq ($(TOOLS_MK),1)
TOOLS_MK=1
include $(dir $(lastword $(MAKEFILE_LIST)))netpbm.mk
ifeq ($(OS),Windows_NT)
RM=del
CP=copy
else
RM=rm -f
CP=cp
endif
CC=gcc
CFLAGS += -Wall
ifeq ($(DEBUG),1)
CFLAGS += -O0 -g -DDEBUG
else
CFLAGS += -O2
endif
export RM CP CC
endif
IMAGE_MK=1
ifeq ($(OS),Windows_NT)
CFLAGS += -I$(CURDIR)/include -L$(CURDIR)/lib
endif
CFLAGS += $(NETPBM_CFLAGS)
export IMAGE_MK CFLAGS NETPBM_CFLAGS NETPBM_LIBS
