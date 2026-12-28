ifneq ($(IMAGE_MK),1)
include ../image.mk
endif

OBJS := mctoppm.o

all: libzxnimage mctoppm

mctoppm: $(OBJS) libzxnimage
	$(CC) -o $@ $(OBJS) ../libzxnimage/libzxnimage.a -lm

mctoppm.o: mctoppm.c ../libzxnimage/conv.h
	$(CC) $(CFLAGS) -I../libzxnimage -c -o $@ $<

libzxnimage:
	$(MAKE) -C ../libzxnimage libzxnimage.a

.PHONY : all clean distclean libzxnimage

clean :
	$(RM) $(OBJS) *~

distclean : clean
	$(RM) mctoppm
