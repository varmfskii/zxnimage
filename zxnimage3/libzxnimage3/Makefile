ifneq ($(IMAGE_MK),1)
include ../image.mk
endif

OBJS=deallocate.o log.o fit.o palette.o attrs.o dither.o pack.o io.o ppm.o

export OBJS

TGTS=libzxnimage3.a libzxnimage3.so
all : $(TGTS)

libzxnimage3.a : $(OBJS:%.o=%.c) zxn_priv.h zxnimage3.h
	mkdir -p static
	$(MAKE) -f static.mk

libzxnimage3.so : $(OBJS:%.o=%.c) zxn_priv.h zxnimage3.h
	mkdir -p dynamic
	$(MAKE) -f dynamic.mk

install: all
	mkdir -p $(PREFIX)/include/ $(PREFIX)/lib/
	$(CP) zxnimage3.h $(PREFIX)/include/
	$(CP) $(TGTS) $(PREFIX)/lib/

.PHONY : clean distclean all

clean :
	$(RM) $(OBJS:%=static/%) $(OBJS:%=dynamic/%) *~

distclean : clean
	$(RM) $(TGTS)

