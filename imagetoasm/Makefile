ifneq ($(IMAGE_MK),1)
include ../image.mk
endif
OBJS=imagetoasm.o writeasm.o writepgm.o writeraw.o
CFLAGS += -std=gnu99 -I../libzxnimage -I../libretroimage

all: libretroimage libzxnimage imagetoasm

imagetoasm : $(OBJS) libretroimage libzxnimage
	$(CC) $(LDFLAGS) -o $@ $(OBJS) ../libzxnimage/libzxnimage.a ../libretroimage/libretroimage.a -lm $(NETPBM_LIBS)

imagetoasm.o : imagetoasm.c imagetoasm.h
writeasm.o : writeasm.c imagetoasm.h
writepgm.o : writepgm.c imagetoasm.h
writeraw.o : writeraw.c imagetoasm.h

imagetoasm.h : ../libzxnimage/zxntools.h
	touch $@

libretroimage:
	$(MAKE) -C ../libretroimage libretroimage.a

libzxnimage: libretroimage
	$(MAKE) -C ../libzxnimage libzxnimage.a

.PHONY : all clean distclean libretroimage libzxnimage

clean :
	$(RM) $(OBJS) *~

distclean : clean
	$(RM) imagetoasm

install: all
	$(CP) imagetoasm $(PREFIX)/bin/
