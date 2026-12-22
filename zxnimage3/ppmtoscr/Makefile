ifneq ($(IMAGE_MK),1)
include ../image.mk
endif
OBJS=ppmtoscr.o cli.o process.o

all: libzxnimage3 ppmtoscr

ppmtoscr : $(OBJS)
	$(CC) -o $@ $^ $(LOPTS) -lnetpbm

ppmtoscr.o : ppmtoscr.c

.PHONY : clean distclean libzxnimage3

clean :
	$(RM) $(OBJS)  *~

distclean : clean
	$(RM) ppmtoscr

libzxnimage3 :
	$(MAKE) -C ../libzxnimage3

install: all
	$(CP) ppmtoscr $(PREFIX)/bin/
