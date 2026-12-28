ifneq ($(IMAGE_MK),1)
include ../image.mk
endif

OBJS := ppmtoscr.o

all: libzxnimage ppmtoscr

ppmtoscr: $(OBJS) libzxnimage
	$(CC) -o $@ $(OBJS) ../libzxnimage/libzxnimage.a -lm

ppmtoscr.o: ppmtoscr.c ../libzxnimage/conv.h
	$(CC) $(CFLAGS) -I../libzxnimage -c -o $@ $<

libzxnimage:
	$(MAKE) -C ../libzxnimage libzxnimage.a

.PHONY : all clean distclean libzxnimage

clean :
	$(RM) $(OBJS) *~

distclean : clean
	$(RM) ppmtoscr
