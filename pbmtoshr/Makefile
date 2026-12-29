ifneq ($(IMAGE_MK),1)
include ../image.mk
endif
OBJS=pbmtoshr.o bmtoshr.o
CFLAGS += -I../libzxnimage -I../libretroimage

all: libretroimage libzxnimage pbmtoshr

pbmtoshr : $(OBJS) libretroimage libzxnimage
	$(CC) $(LDFLAGS) -o $@ $(OBJS) ../libzxnimage/libzxnimage.a ../libretroimage/libretroimage.a -lm $(NETPBM_LIBS)

pbmtoshr.o : pbmtoshr.c pbmtoshr.h
bmtoshr.o : bmtoshr.c pbmtoshr.h

pbmtoshr.h : ../libzxnimage/zxntools.h
	touch $@

libretroimage:
	$(MAKE) -C ../libretroimage libretroimage.a

libzxnimage: libretroimage
	$(MAKE) -C ../libzxnimage libzxnimage.a

.PHONY : all clean distclean libretroimage libzxnimage

clean :
	$(RM) $(OBJS)  *~

distclean : clean
	$(RM) pbmtoshr

install: all
	$(CP) pbmtoshr $(PREFIX)/bin
