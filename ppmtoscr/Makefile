ifneq ($(IMAGE_MK),1)
include ../image.mk
endif

OBJS := ppmtoscr.o

all: libretroimage libzxnimage ppmtoscr

ppmtoscr: $(OBJS) libretroimage libzxnimage
	$(CC) $(LDFLAGS) -o $@ $(OBJS) $(TOOL_LIBS) -lm $(NETPBM_LIBS)

ppmtoscr.o: ppmtoscr.c ../libzxnimage/conv.h
	$(CC) $(CFLAGS) -I../libzxnimage -I../libretroimage -c -o $@ $<

libretroimage:
	$(MAKE) -C ../libretroimage libretroimage.a

libzxnimage: libretroimage
	$(MAKE) -C ../libzxnimage libzxnimage.a

.PHONY : all clean distclean libretroimage libzxnimage

clean :
	$(RM) $(OBJS) *~

distclean : clean
	$(RM) ppmtoscr
