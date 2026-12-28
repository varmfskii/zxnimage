ifneq ($(IMAGE_MK),1)
include ../image.mk
endif

OBJS := mltoppm.o

all: libzxnimage mltoppm

mltoppm: $(OBJS) libzxnimage
	$(CC) -o $@ $(OBJS) ../libzxnimage/libzxnimage.a -lm

mltoppm.o: mltoppm.c ../libzxnimage/conv.h
	$(CC) $(CFLAGS) -I../libzxnimage -c -o $@ $<

libzxnimage:
	$(MAKE) -C ../libzxnimage libzxnimage.a

.PHONY : all clean distclean libzxnimage

clean :
	$(RM) $(OBJS) *~

distclean : clean
	$(RM) mltoppm
