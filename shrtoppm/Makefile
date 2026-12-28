ifneq ($(IMAGE_MK),1)
include ../image.mk
endif

OBJS := shrtoppm.o

all: libzxnimage shrtoppm

shrtoppm: $(OBJS) libzxnimage
	$(CC) -o $@ $(OBJS) ../libzxnimage/libzxnimage.a -lm

shrtoppm.o: shrtoppm.c ../libzxnimage/conv.h
	$(CC) $(CFLAGS) -I../libzxnimage -c -o $@ $<

libzxnimage:
	$(MAKE) -C ../libzxnimage libzxnimage.a

.PHONY : all clean distclean libzxnimage

clean :
	$(RM) $(OBJS) *~

distclean : clean
	$(RM) shrtoppm
