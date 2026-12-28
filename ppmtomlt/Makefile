ifneq ($(IMAGE_MK),1)
include ../image.mk
endif

OBJS := ppmtomlt.o

all: libzxnimage ppmtomlt

ppmtomlt: $(OBJS) libzxnimage
	$(CC) -o $@ $(OBJS) ../libzxnimage/libzxnimage.a -lm

ppmtomlt.o: ppmtomlt.c ../libzxnimage/conv.h
	$(CC) $(CFLAGS) -I../libzxnimage -c -o $@ $<

libzxnimage:
	$(MAKE) -C ../libzxnimage libzxnimage.a

.PHONY : all clean distclean libzxnimage

clean :
	$(RM) $(OBJS) *~

distclean : clean
	$(RM) ppmtomlt
