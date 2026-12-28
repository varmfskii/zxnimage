CC ?= gcc
PYTHON ?= python3
CFLAGS ?= -O2 -Wall -Wextra -std=c99
CPPFLAGS += -I. -I../include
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

test: libretroimage.a tests/test_retroimage.c
	@mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) -o build/test_retroimage tests/test_retroimage.c libretroimage.a $(LDLIBS)
	./build/test_retroimage

clean:
	rm -rf build libretroimage.a libretroimage.so

distclean: clean

.PHONY: all test clean distclean
