ifneq ($(IMAGE_MK),1)
include ../image.mk
endif
OBJS=paltoasm.o writeasm.o
CFLAGS += -I../libzxnimage -I../libretroimage

all: libretroimage libzxnimage paltoasm

paltoasm : $(OBJS) libretroimage libzxnimage
	$(CC) $(LDFLAGS) -o $@ $(OBJS) ../libzxnimage/libzxnimage.a ../libretroimage/libretroimage.a -lm $(NETPBM_LIBS)

paltoasm.o : paltoasm.c paltoasm.h
writeasm.o : writeasm.c paltoasm.h

paltoasm.h : ../libzxnimage/zxntools.h
	touch $@

libretroimage:
	$(MAKE) -C ../libretroimage libretroimage.a

libzxnimage: libretroimage
	$(MAKE) -C ../libzxnimage libzxnimage.a

.PHONY : all clean distclean libretroimage libzxnimage

clean :
	$(RM) $(OBJS)  *~

distclean : clean
	$(RM) paltoasm

install: all
	$(CP) paltoasm $(PREFIX)/bin/
