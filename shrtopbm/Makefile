ifneq ($(IMAGE_MK),1)
include ../image.mk
endif
OBJS=shrtopbm.o shrtobm.o
CFLAGS += -I../libzxnimage -I../libretroimage

all: libretroimage libzxnimage shrtopbm

shrtopbm : $(OBJS) libretroimage libzxnimage
	$(CC) $(LDFLAGS) -o $@ $(OBJS) ../libzxnimage/libzxnimage.a ../libretroimage/libretroimage.a -lm $(NETPBM_LIBS)

shrtopbm.o : shrtopbm.c shrtopbm.h
shrtobm.o : shrtobm.c shrtopbm.h

shrtopbm.h : ../libzxnimage/zxntools.h
	touch $@

libretroimage:
	$(MAKE) -C ../libretroimage libretroimage.a

libzxnimage: libretroimage
	$(MAKE) -C ../libzxnimage libzxnimage.a

.PHONY : all clean distclean libretroimage libzxnimage

clean :
	$(RM) $(OBJS)  *~

distclean : clean
	$(RM) shrtopbm

install: all
	$(CP) shrtopbm $(PREFIX)/bin/
