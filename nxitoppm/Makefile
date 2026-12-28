ifneq ($(IMAGE_MK),1)
include ../image.mk
endif

OBJS := nxitoppm.o

all: libzxnimage nxitoppm

nxitoppm: $(OBJS) libzxnimage
	$(CC) -o $@ $(OBJS) ../libzxnimage/libzxnimage.a -lm

nxitoppm.o: nxitoppm.c ../libzxnimage/conv.h
	$(CC) $(CFLAGS) -I../libzxnimage -c -o $@ $<

libzxnimage:
	$(MAKE) -C ../libzxnimage libzxnimage.a

.PHONY : all clean distclean libzxnimage

clean :
	$(RM) $(OBJS) *~

distclean : clean
	$(RM) nxitoppm
