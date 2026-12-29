ifneq ($(IMAGE_MK),1)
include ../image.mk
endif
OBJS=paltoppm.o
CFLAGS += -I../libzxnimage -I../libretroimage

all: libretroimage libzxnimage paltoppm

paltoppm : $(OBJS) libretroimage libzxnimage
	$(CC) $(LDFLAGS) -o $@ $(OBJS) ../libzxnimage/libzxnimage.a ../libretroimage/libretroimage.a -lm $(NETPBM_LIBS)

paltoppm.o : paltoppm.c paltoppm.h

paltoppm.h : ../libzxnimage/zxntools.h
	touch $@

libretroimage:
	$(MAKE) -C ../libretroimage libretroimage.a

libzxnimage: libretroimage
	$(MAKE) -C ../libzxnimage libzxnimage.a

.PHONY : all clean distclean libretroimage libzxnimage

clean :
	$(RM) $(OBJS)  *~

distclean : clean
	$(RM) paltoppm

install: all
	$(CP) paltoppm $(PREFIX)/bin/
