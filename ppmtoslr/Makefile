ifneq ($(IMAGE_MK),1)
include ../image.mk
endif

OBJS := ppmtoslr.o

all: libzxnimage ppmtoslr

ppmtoslr: $(OBJS) libzxnimage
	$(CC) -o $@ $(OBJS) ../libzxnimage/libzxnimage.a -lm

ppmtoslr.o: ppmtoslr.c ../libzxnimage/conv.h
	$(CC) $(CFLAGS) -I../libzxnimage -c -o $@ $<

libzxnimage:
	$(MAKE) -C ../libzxnimage libzxnimage.a

.PHONY : all clean distclean libzxnimage

clean :
	$(RM) $(OBJS) *~

distclean : clean
	$(RM) ppmtoslr
