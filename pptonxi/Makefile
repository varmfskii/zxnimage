ifneq ($(IMAGE_MK),1)
include ../image.mk
endif

OBJS := pptonxi.o

all: libzxnimage pptonxi

pptonxi: $(OBJS) libzxnimage
	$(CC) -o $@ $(OBJS) ../libzxnimage/libzxnimage.a -lm

pptonxi.o: pptonxi.c ../libzxnimage/conv.h
	$(CC) $(CFLAGS) -I../libzxnimage -c -o $@ $<

libzxnimage:
	$(MAKE) -C ../libzxnimage libzxnimage.a

.PHONY : all clean distclean libzxnimage

clean :
	$(RM) $(OBJS) *~

distclean : clean
	$(RM) pptonxi
