include ../../image.mk
OBJS=slrtoppm.o readslr.o
CFLAGS += -I../../libzxnimage -I../../libretroimage

all: libretroimage libzxnimage slrtoppm

slrtoppm : $(OBJS) libretroimage libzxnimage
	$(CC) -o $@ $(OBJS) ../../libzxnimage/libzxnimage.a ../../libretroimage/libretroimage.a -lm $(NETPBM_LIBS)

slrtoppm.o : slrtoppm.c slrtoppm.h
readslr.o : readslr.c slrtoppm.h

slrtoppm.h : ../../libzxnimage/zxntools.h
	touch $@

libretroimage:
	$(MAKE) -C ../../libretroimage libretroimage.a

libzxnimage: libretroimage
	$(MAKE) -C ../../libzxnimage libzxnimage.a

.PHONY : all clean distclean libretroimage libzxnimage

clean :
	$(RM) $(OBJS)  *~

distclean : clean
	$(RM) slrtoppm

install: all
	$(CP) slrtoppm $(PREFIX)/bin/
