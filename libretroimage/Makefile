CC ?= gcc
PYTHON ?= python3
PREFIX ?= /usr/local
ifeq ($(DEBUG),1)
CFLAGS ?= -O0 -g -DDEBUG -Wall -Wextra
else
CFLAGS ?= -O2 -Wall -Wextra
endif
override CFLAGS += -std=c99
include ../netpbm.mk
CPPFLAGS += $(NETPBM_CFLAGS) -I. -I../include
LDLIBS = -lm

SRC := $(sort $(wildcard src/*.c))
OBJ = $(SRC:src/%.c=build/%.o)
PIC_OBJ = $(SRC:src/%.c=build/pic/%.o)

all: libretroimage.a libretroimage.so

build/%.o: src/%.c retroimage.h src/retro_internal.h src/legacy_pam.h
	@mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

build/pic/%.o: src/%.c retroimage.h src/retro_internal.h src/legacy_pam.h
	@mkdir -p build/pic
	$(CC) $(CPPFLAGS) $(CFLAGS) -fPIC -c -o $@ $<

libretroimage.a: $(OBJ)
	$(AR) cr $@ $^

libretroimage.so: $(PIC_OBJ)
	$(CC) -shared -o $@ $^ $(LDLIBS)

test: libretroimage.a tests/test_libretroimage.c
	@mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) -o build/test_libretroimage tests/test_libretroimage.c libretroimage.a $(LDLIBS)
	./build/test_libretroimage

install: all
	mkdir -p $(PREFIX)/include $(PREFIX)/lib
	cp retroimage.h $(PREFIX)/include/
	cp libretroimage.a libretroimage.so $(PREFIX)/lib/

clean:
	rm -rf build libretroimage.a libretroimage.so

distclean: clean

.PHONY: all test install clean distclean
