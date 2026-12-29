include ../../image.mk
OBJS=ppmtoslr.o writeslr.o
CFLAGS += -I../../libzxnimage -I../../libretroimage

all: libretroimage libzxnimage ppmtoslr

ppmtoslr : $(OBJS) libretroimage libzxnimage
	$(CC) -o $@ $(OBJS) ../../libzxnimage/libzxnimage.a ../../libretroimage/libretroimage.a -lm $(NETPBM_LIBS)

ppmtoslr.o : ppmtoslr.c ppmtoslr.h
writeslr.o : writeslr.c ppmtoslr.h

ppmtoslr.h : ../../libzxnimage/zxntools.h
	touch $@

libretroimage:
	$(MAKE) -C ../../libretroimage libretroimage.a

libzxnimage: libretroimage
	$(MAKE) -C ../../libzxnimage libzxnimage.a

.PHONY : all clean distclean libretroimage libzxnimage

clean :
	$(RM) $(OBJS)  *~

distclean : clean
	$(RM) ppmtoslr

install: all
	$(CP) ppmtoslr $(PREFIX)/bin/
