# Netpbm backend selection.
# USE_NETPBM=auto (default): use system netpbm if it is found, else use the
#                           built-in PBM/PGM/PPM/PAM header reader.
# USE_NETPBM=1:             require system netpbm.
# USE_NETPBM=0:             use the built-in reader.
USE_NETPBM ?= auto
NETPBM_DIR := $(dir $(abspath $(lastword $(MAKEFILE_LIST))))
NETPBM_CONFIG ?= netpbm-config

ifeq ($(USE_NETPBM),0)
  NETPBM_USING := 0
else
  NETPBM_FOUND :=
  NETPBM_CFLAGS :=
  NETPBM_LIBS :=

  ifneq ($(shell command -v $(NETPBM_CONFIG) 2>/dev/null),)
    NETPBM_CFLAGS := $(strip $(shell $(NETPBM_CONFIG) --cflags 2>/dev/null))
    NETPBM_LIBS := $(strip $(shell $(NETPBM_CONFIG) --libs 2>/dev/null))
    ifneq ($(NETPBM_LIBS),)
      NETPBM_FOUND := 1
    endif
  endif

  ifeq ($(NETPBM_FOUND),)
    ifneq ($(shell pkg-config --exists libnetpbm 2>/dev/null && echo 1),)
      NETPBM_CFLAGS := $(strip $(shell pkg-config --cflags libnetpbm 2>/dev/null))
      NETPBM_LIBS := $(strip $(shell pkg-config --libs libnetpbm 2>/dev/null))
      NETPBM_FOUND := 1
    endif
  endif

  ifeq ($(NETPBM_FOUND),)
    ifneq ($(wildcard /usr/include/netpbm/pam.h),)
      NETPBM_CFLAGS := -I/usr/include/netpbm
      NETPBM_LIBS := -lnetpbm
      NETPBM_FOUND := 1
    else ifneq ($(wildcard /usr/local/include/netpbm/pam.h),)
      NETPBM_CFLAGS := -I/usr/local/include/netpbm
      NETPBM_LIBS := -lnetpbm
      NETPBM_FOUND := 1
    else ifneq ($(wildcard /usr/local/include/pam.h),)
      NETPBM_CFLAGS := -I/usr/local/include
      NETPBM_LIBS := -lnetpbm
      NETPBM_FOUND := 1
    else ifneq ($(wildcard /opt/homebrew/include/netpbm/pam.h),)
      NETPBM_CFLAGS := -I/opt/homebrew/include/netpbm
      NETPBM_LIBS := -L/opt/homebrew/lib -lnetpbm
      NETPBM_FOUND := 1
    else ifneq ($(wildcard /opt/homebrew/include/pam.h),)
      NETPBM_CFLAGS := -I/opt/homebrew/include
      NETPBM_LIBS := -L/opt/homebrew/lib -lnetpbm
      NETPBM_FOUND := 1
    endif
  endif

  ifeq ($(NETPBM_FOUND),1)
    NETPBM_USING := 1
  else ifeq ($(USE_NETPBM),auto)
    NETPBM_USING := 0
  else
    $(error USE_NETPBM=$(USE_NETPBM) needs installed netpbm headers and library)
  endif
endif

ifeq ($(NETPBM_USING),1)
  ifeq ($(NETPBM_LIBS),)
    NETPBM_LIBS := -lnetpbm
  endif
  NETPBM_CPPFLAGS := $(NETPBM_CFLAGS) -DUSE_NETPBM=1
else
  NETPBM_CPPFLAGS := -I$(NETPBM_DIR)include
  NETPBM_LIBS :=
endif

export IMAGE_MK NETPBM_USING NETPBM_CPPFLAGS NETPBM_LIBS
