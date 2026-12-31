CC ?= gcc
AR ?= ar
PREFIX ?= /usr/local
INCLUDEDIR ?= $(PREFIX)/include
LIBDIR ?= $(PREFIX)/lib
ifeq ($(DEBUG),1)
CFLAGS ?= -O0 -g -DDEBUG -Wall -Wextra
else
CFLAGS ?= -O2 -Wall -Wextra
endif
override CFLAGS += -std=gnu99
include ../netpbm.mk
CPPFLAGS += $(NETPBM_CPPFLAGS) -I.
LDLIBS = -lm $(NETPBM_LIBS)

ifneq ($(OS),Windows_NT)
UNAME_S := $(shell uname -s)
endif
ifeq ($(OS),Windows_NT)
SHLIB_EXT := dll
BUILD_SHARED ?= 0
else ifeq ($(UNAME_S),Darwin)
SHLIB_EXT := dylib
BUILD_SHARED ?= 1
else
SHLIB_EXT := so
BUILD_SHARED ?= 1
endif
SHLIB_MAJOR := 3
SHLIB_VERSION := 3.0.0
SHLIB := libretroimage.$(SHLIB_EXT)
ifeq ($(UNAME_S),Darwin)
SHLIB_SONAME := $(SHLIB)
SHLIB_FILE := $(SHLIB)
SHLIB_LINK := $(SHLIB)
else
SHLIB_SONAME := libretroimage.so.$(SHLIB_MAJOR)
SHLIB_FILE := libretroimage.so.$(SHLIB_VERSION)
SHLIB_LINK := $(SHLIB_SONAME)
endif

SRC := $(sort $(wildcard src/*.c))
OBJ = $(SRC:src/%.c=build/%.o)
PIC_OBJ = $(SRC:src/%.c=build/pic/%.o)

ifeq ($(BUILD_SHARED),1)
all: libretroimage.a $(SHLIB)
else
all: libretroimage.a
endif

build/%.o: src/%.c retroimage.h src/retro_internal.h src/legacy_pam.h
	@mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

build/pic/%.o: src/%.c retroimage.h src/retro_internal.h src/legacy_pam.h
	@mkdir -p build/pic
	$(CC) $(CPPFLAGS) $(CFLAGS) -fPIC -c -o $@ $<

libretroimage.a: $(OBJ)
	$(AR) cr $@ $^

ifeq ($(BUILD_SHARED),1)
libretroimage.a: | $(SHLIB)
endif

ifeq ($(UNAME_S),Darwin)
$(SHLIB): $(PIC_OBJ)
	$(CC) -dynamiclib $(LDFLAGS) -install_name @rpath/$(SHLIB) -o $(SHLIB_FILE) $^ $(LDLIBS)
else
$(SHLIB): $(PIC_OBJ)
	$(CC) -shared $(LDFLAGS) -Wl,-soname,$(SHLIB_SONAME) -o $(SHLIB_FILE) $^ $(LDLIBS)
	ln -sf $(SHLIB_FILE) $(SHLIB_LINK)
	ln -sf $(SHLIB_LINK) $(SHLIB)
endif

test: libretroimage.a tests/test_libretroimage.c
	@mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) -o build/test_libretroimage tests/test_libretroimage.c libretroimage.a $(LDLIBS)
	$(TEST_RUNNER) ./build/test_libretroimage

install: all
	mkdir -p $(DESTDIR)$(INCLUDEDIR) $(DESTDIR)$(LIBDIR)
	cp retroimage.h $(DESTDIR)$(INCLUDEDIR)/
	@if [ "$(NETPBM_USING)" = "0" ]; then cp ../include/pam.h $(DESTDIR)$(INCLUDEDIR)/; fi
	cp libretroimage.a $(DESTDIR)$(LIBDIR)/
	@if [ -f $(SHLIB_FILE) ]; then cp $(SHLIB_FILE) $(DESTDIR)$(LIBDIR)/; fi
	@if [ -f $(SHLIB_FILE) ] && [ "$(SHLIB_LINK)" != "$(SHLIB_FILE)" ]; then ln -sf $(SHLIB_FILE) $(DESTDIR)$(LIBDIR)/$(SHLIB_LINK); fi
	@if [ -f $(SHLIB_FILE) ] && [ "$(SHLIB)" != "$(SHLIB_LINK)" ]; then ln -sf $(SHLIB_LINK) $(DESTDIR)$(LIBDIR)/$(SHLIB); fi

clean:
	rm -rf build libretroimage.a libretroimage.$(SHLIB_EXT) libretroimage.so libretroimage.so.* libretroimage.dylib

distclean: clean

.PHONY: all test install clean distclean
