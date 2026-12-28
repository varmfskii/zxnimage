ifneq ($(IMAGE_MK),1)
include ../image.mk
endif

OBJS := ppmtosl2.o

all: libzxnimage ppmtosl2

ppmtosl2: $(OBJS) libzxnimage
	$(CC) -o $@ $(OBJS) ../libzxnimage/libzxnimage.a -lm

ppmtosl2.o: ppmtosl2.c ../libzxnimage/conv.h
	$(CC) $(CFLAGS) -I../libzxnimage -c -o $@ $<

libzxnimage:
	$(MAKE) -C ../libzxnimage libzxnimage.a

.PHONY : all clean distclean libzxnimage

clean :
	$(RM) $(OBJS) *~

distclean : clean
	$(RM) ppmtosl2
