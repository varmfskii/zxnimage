# Netpbm compiler and linker flags.
# Use netpbm-config when it is available. Otherwise look for pam.h in the
# common system include directories, then in the repository include directory,
# and link with -lnetpbm.
NETPBM_DIR := $(dir $(abspath $(lastword $(MAKEFILE_LIST))))
NETPBM_CONFIG ?= netpbm-config
NETPBM_CFLAGS := $(strip $(shell $(NETPBM_CONFIG) --cflags 2>/dev/null))
NETPBM_LIBS := $(strip $(shell $(NETPBM_CONFIG) --libs 2>/dev/null))

ifeq ($(NETPBM_CFLAGS),)
  ifneq ($(wildcard /usr/include/netpbm/pam.h),)
    NETPBM_CFLAGS := -I/usr/include/netpbm
  else ifneq ($(wildcard /usr/local/include/netpbm/pam.h),)
    NETPBM_CFLAGS := -I/usr/local/include/netpbm
  else ifneq ($(wildcard /usr/local/include/pam.h),)
    NETPBM_CFLAGS := -I/usr/local/include
  else ifneq ($(wildcard $(NETPBM_DIR)include/pam.h),)
    NETPBM_CFLAGS := -I$(NETPBM_DIR)include
  endif
endif

ifeq ($(NETPBM_LIBS),)
  NETPBM_LIBS := -lnetpbm
endif
