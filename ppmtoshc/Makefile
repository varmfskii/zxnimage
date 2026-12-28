ifneq ($(IMAGE_MK),1)
include ../image.mk
endif

OBJS := ppmtoshc.o

all: libzxnimage ppmtoshc

ppmtoshc: $(OBJS) libzxnimage
	$(CC) -o $@ $(OBJS) ../libzxnimage/libzxnimage.a -lm

ppmtoshc.o: ppmtoshc.c ../libzxnimage/conv.h
	$(CC) $(CFLAGS) -I../libzxnimage -c -o $@ $<

libzxnimage:
	$(MAKE) -C ../libzxnimage libzxnimage.a

.PHONY : all clean distclean libzxnimage

clean :
	$(RM) $(OBJS) *~

distclean : clean
	$(RM) ppmtoshc
