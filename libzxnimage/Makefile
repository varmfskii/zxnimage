CC ?= gcc
PYTHON ?= python3
PREFIX ?= /usr/local
CFLAGS ?= -O2 -Wall -Wextra
override CFLAGS += -std=c99
include ../netpbm.mk
CPPFLAGS += $(NETPBM_CFLAGS) -I. -I../include -I../libretroimage -Isrc
LDLIBS = -lm

SRC := $(sort $(wildcard src/*.c))
OBJ = $(SRC:src/%.c=build/%.o)
PIC_OBJ = $(SRC:src/%.c=build/pic/%.o)

all: libretroimage libzxnimage.a libzxnimage.so

libretroimage:
	$(MAKE) -C ../libretroimage libretroimage.a libretroimage.so

build/%.o: src/%.c zxnimage.h conv.h src/zxn_internal.h src/conv_internal.h ../libretroimage/src/retro_internal.h
	@mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

build/pic/%.o: src/%.c zxnimage.h conv.h src/zxn_internal.h src/conv_internal.h ../libretroimage/src/retro_internal.h
	@mkdir -p build/pic
	$(CC) $(CPPFLAGS) $(CFLAGS) -fPIC -c -o $@ $<

libzxnimage.a: $(OBJ)
	$(AR) cr $@ $^

libzxnimage.so: $(PIC_OBJ) | libretroimage
	$(CC) -shared -o $@ $(PIC_OBJ) -L../libretroimage -lretroimage \
		-Wl,-rpath,'$$ORIGIN:$$ORIGIN/../libretroimage' $(LDLIBS)

test: libretroimage libzxnimage.a tests/test_libzxnimage.c tests/test_palette_io.c tests/test_legacy_api.c
	@mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) -o build/test_libzxnimage tests/test_libzxnimage.c libzxnimage.a ../libretroimage/libretroimage.a $(LDLIBS)
	./build/test_libzxnimage
	$(CC) $(CPPFLAGS) $(CFLAGS) -o build/test_palette_io tests/test_palette_io.c libzxnimage.a ../libretroimage/libretroimage.a $(LDLIBS)
	./build/test_palette_io
	$(CC) $(CPPFLAGS) $(CFLAGS) -o build/test_legacy_api tests/test_legacy_api.c libzxnimage.a ../libretroimage/libretroimage.a $(LDLIBS)
	./build/test_legacy_api

parity: libretroimage libzxnimage.a
	$(PYTHON) tests/compare_python.py

install: all
	$(MAKE) -C ../libretroimage install
	mkdir -p $(PREFIX)/include $(PREFIX)/lib
	cp zxnimage.h zxntools.h conv.h $(PREFIX)/include/
	cp libzxnimage.a libzxnimage.so $(PREFIX)/lib/

clean:
	rm -rf build libzxnimage.a libzxnimage.so

distclean: clean

.PHONY: all test parity install clean distclean libretroimage
