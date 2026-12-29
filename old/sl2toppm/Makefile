include ../../image.mk
OBJS=sl2toppm.o readsl2.o
CFLAGS += -I../../libzxnimage -I../../libretroimage

all: libretroimage libzxnimage sl2toppm

sl2toppm : $(OBJS) libretroimage libzxnimage
	$(CC) -o $@ $(OBJS) ../../libzxnimage/libzxnimage.a ../../libretroimage/libretroimage.a -lm $(NETPBM_LIBS)

sl2toppm.o : sl2toppm.c sl2toppm.h
readsl2.o : readsl2.c sl2toppm.h

sl2toppm.h : ../../libzxnimage/zxntools.h
	touch $@

libretroimage:
	$(MAKE) -C ../../libretroimage libretroimage.a

libzxnimage: libretroimage
	$(MAKE) -C ../../libzxnimage libzxnimage.a

.PHONY : all clean distclean libretroimage libzxnimage

clean :
	$(RM) $(OBJS)  *~

distclean : clean
	$(RM) sl2toppm

install: all
	$(CP) sl2toppm $(PREFIX)/bin/
