ifneq ($(IMAGE_MK),1)
include ../image.mk
endif

OBJS := ppmtorad.o

all: libretroimage libzxnimage ppmtorad

ppmtorad: $(OBJS) libretroimage libzxnimage
	$(CC) -o $@ $(OBJS) ../libzxnimage/libzxnimage.a ../libretroimage/libretroimage.a -lm

ppmtorad.o: ppmtorad.c ../libzxnimage/conv.h
	$(CC) $(CFLAGS) -I../libzxnimage -I../libretroimage -c -o $@ $<

libretroimage:
	$(MAKE) -C ../libretroimage libretroimage.a

libzxnimage: libretroimage
	$(MAKE) -C ../libzxnimage libzxnimage.a

.PHONY : all clean distclean libretroimage libzxnimage

clean :
	$(RM) $(OBJS) *~

distclean : clean
	$(RM) ppmtorad
