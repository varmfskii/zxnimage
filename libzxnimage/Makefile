CC ?= gcc
PYTHON ?= python3
CFLAGS ?= -O2 -Wall -Wextra -std=c99
CPPFLAGS += -I. -Isrc
LDLIBS = -lm

SRC = src/color.c src/image.c src/metric.c src/palette.c src/banks.c \
      src/attrs.c src/dither_legacy.c src/dither_engine.c src/pack.c \
      src/conv_cli.c src/conv_encode.c src/conv_decode.c src/conv_run.c \
      src/conv_palette_io.c
OBJ = $(SRC:src/%.c=build/%.o)
PIC_OBJ = $(SRC:src/%.c=build/pic/%.o)

all: libzxnimage.a libzxnimage.so

build/%.o: src/%.c zxnimage.h conv.h src/zxn_internal.h
	@mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

build/pic/%.o: src/%.c zxnimage.h conv.h src/zxn_internal.h
	@mkdir -p build/pic
	$(CC) $(CPPFLAGS) $(CFLAGS) -fPIC -c -o $@ $<

libzxnimage.a: $(OBJ)
	$(AR) cr $@ $^

libzxnimage.so: $(PIC_OBJ)
	$(CC) -shared -o $@ $^ $(LDLIBS)

test: libzxnimage.a tests/test_zxnimage.c tests/test_palette_io.c
	@mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) -o build/test_zxnimage tests/test_zxnimage.c libzxnimage.a $(LDLIBS)
	./build/test_zxnimage
	$(CC) $(CPPFLAGS) $(CFLAGS) -o build/test_palette_io tests/test_palette_io.c libzxnimage.a $(LDLIBS)
	./build/test_palette_io

parity: libzxnimage.a
	$(PYTHON) tests/compare_python.py

clean:
	rm -rf build libzxnimage.a libzxnimage.so

.PHONY: all test parity clean
