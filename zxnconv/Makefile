ifneq ($(IMAGE_MK),1)
include ../image.mk
endif

OBJS=zxnconv.o cli.o encode.o decode.o run.o palette_io.o

all: libzxnimage zxnconv

zxnconv : $(OBJS) libzxnimage
	$(CC) -o $@ $(OBJS) ../libzxnimage/libzxnimage.a -lm

%.o: %.c zxnconv.h palette_io.h
	$(CC) $(CFLAGS) -I. -I../libzxnimage -c -o $@ $<

libzxnimage:
	$(MAKE) -C ../libzxnimage libzxnimage.a

test: tests/test_palette_io.c palette_io.c palette_io.h libzxnimage
	@mkdir -p build
	$(CC) $(CFLAGS) -I. -I../libzxnimage -o build/test_palette_io tests/test_palette_io.c palette_io.c ../libzxnimage/libzxnimage.a -lm
	./build/test_palette_io

.PHONY : all clean distclean libzxnimage test

clean :
	$(RM) $(OBJS) *~

distclean : clean
	$(RM) zxnconv
	$(RM) -r build
