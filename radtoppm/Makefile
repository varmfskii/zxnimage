ifneq ($(IMAGE_MK),1)
include ../image.mk
endif

OBJS := radtoppm.o

all: libzxnimage radtoppm

radtoppm: $(OBJS) libzxnimage
	$(CC) -o $@ $(OBJS) ../libzxnimage/libzxnimage.a -lm

radtoppm.o: radtoppm.c ../libzxnimage/conv.h
	$(CC) $(CFLAGS) -I../libzxnimage -c -o $@ $<

libzxnimage:
	$(MAKE) -C ../libzxnimage libzxnimage.a

.PHONY : all clean distclean libzxnimage

clean :
	$(RM) $(OBJS) *~

distclean : clean
	$(RM) radtoppm
