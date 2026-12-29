ifneq ($(IMAGE_MK),1)
include ../image.mk
endif

OBJS := mctoppm.o

all: libretroimage libzxnimage mctoppm

mctoppm: $(OBJS) libretroimage libzxnimage
	$(CC) $(LDFLAGS) -o $@ $(OBJS) ../libzxnimage/libzxnimage.a ../libretroimage/libretroimage.a -lm $(NETPBM_LIBS)

mctoppm.o: mctoppm.c ../libzxnimage/conv.h
	$(CC) $(CFLAGS) -I../libzxnimage -I../libretroimage -c -o $@ $<

libretroimage:
	$(MAKE) -C ../libretroimage libretroimage.a

libzxnimage: libretroimage
	$(MAKE) -C ../libzxnimage libzxnimage.a

.PHONY : all clean distclean libretroimage libzxnimage

clean :
	$(RM) $(OBJS) *~

distclean : clean
	$(RM) mctoppm
