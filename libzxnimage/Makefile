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
CPPFLAGS += $(NETPBM_CPPFLAGS) -I. -I../libretroimage -Isrc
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
SHLIB := libzxnimage.$(SHLIB_EXT)

SRC := $(sort $(wildcard src/*.c))
OBJ = $(SRC:src/%.c=build/%.o)
PIC_OBJ = $(SRC:src/%.c=build/pic/%.o)

ifeq ($(BUILD_SHARED),1)
all: libretroimage libzxnimage.a $(SHLIB)
else
all: libretroimage libzxnimage.a
endif

libretroimage:
	$(MAKE) -C ../libretroimage libretroimage.a

build/%.o: src/%.c zxnimage.h conv.h src/zxn_internal.h src/conv_internal.h ../libretroimage/src/retro_internal.h
	@mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

build/pic/%.o: src/%.c zxnimage.h conv.h src/zxn_internal.h src/conv_internal.h ../libretroimage/src/retro_internal.h
	@mkdir -p build/pic
	$(CC) $(CPPFLAGS) $(CFLAGS) -fPIC -c -o $@ $<

libzxnimage.a: $(OBJ)
	$(AR) cr $@ $^

ifeq ($(UNAME_S),Darwin)
$(SHLIB): $(PIC_OBJ) libretroimage
	$(CC) -dynamiclib $(LDFLAGS) -install_name @rpath/$(SHLIB) -o $@ $(PIC_OBJ) -L../libretroimage -lretroimage \
		-Wl,-rpath,@loader_path/../libretroimage -Wl,-rpath,@loader_path $(LDLIBS)
else
$(SHLIB): $(PIC_OBJ) libretroimage
	$(CC) -shared $(LDFLAGS) -o $@ $(PIC_OBJ) -L../libretroimage -lretroimage \
		-Wl,-rpath,'$$ORIGIN:$$ORIGIN/../libretroimage' $(LDLIBS)
endif

test: libretroimage libzxnimage.a tests/test_libzxnimage.c tests/test_palette_io.c tests/test_legacy_api.c
	@mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) -o build/test_libzxnimage tests/test_libzxnimage.c libzxnimage.a ../libretroimage/libretroimage.a $(LDLIBS)
	$(TEST_RUNNER) ./build/test_libzxnimage
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) -o build/test_palette_io tests/test_palette_io.c libzxnimage.a ../libretroimage/libretroimage.a $(LDLIBS)
	$(TEST_RUNNER) ./build/test_palette_io
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) -o build/test_legacy_api tests/test_legacy_api.c libzxnimage.a ../libretroimage/libretroimage.a $(LDLIBS)
	$(TEST_RUNNER) ./build/test_legacy_api

install: all
	mkdir -p $(DESTDIR)$(INCLUDEDIR) $(DESTDIR)$(LIBDIR)
	cp zxnimage.h zxntools.h conv.h $(DESTDIR)$(INCLUDEDIR)/
	@if [ "$(NETPBM_USING)" = "0" ]; then cp ../include/*.h $(DESTDIR)$(INCLUDEDIR)/; fi
	cp libzxnimage.a $(DESTDIR)$(LIBDIR)/
	@if [ -f $(SHLIB) ]; then cp $(SHLIB) $(DESTDIR)$(LIBDIR)/; fi

clean:
	rm -rf build libzxnimage.a libzxnimage.$(SHLIB_EXT) libzxnimage.so libzxnimage.dylib

distclean: clean

.PHONY: all test install clean distclean libretroimage
